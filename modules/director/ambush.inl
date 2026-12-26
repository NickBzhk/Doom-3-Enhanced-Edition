// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside namespace director after placement, door screening and observation.

constexpr int AMBUSH_WAIT = 8500;
constexpr int AMBUSH_COOLDOWN = 90000;
constexpr int AMBUSH_ATTACK_WINDOW = 4500;

struct AmbushLane
{
	exitPortal_t portal;
	idVec3 nearSide;
	idVec3 farSide;
	idVec3 across;
};

static bool BuildAmbushLane( idPlayer* player, const exitPortal_t& portal, AmbushLane& lane )
{
	lane.portal = portal;
	if( !DoorLanding( player, portal, lane.nearSide, &lane.farSide ) ||
		idMath::Fabs( lane.nearSide.z - lane.farSide.z ) > 18.0f ) return false;
	lane.across = lane.farSide - lane.nearSide;
	lane.across.z = 0.0f;
	return lane.across.Normalize() > 1.0f;
}

static bool AmbushRoute( const Placement& placement, const idVec3& from, const idVec3& to )
{
	return DoorWalk( placement.aas, from, to ) && RouteSegmentClear( placement, from, to );
}

static bool AmbushOccluded( const Placement& placement, const idDoor* door, const idVec3& point )
{
	const float height = placement.hull[1].z;
	const float width = Max( placement.hull[1].x, placement.hull[1].y );
	idVec3 toward = point - placement.eye;
	toward.z = 0.0f;
	toward.Normalize();
	const idVec3 shoulder( -toward.y * width, toward.x * width, 0.0f );
	const idVec3 torso = point + UP * ( height * 0.6f );
	const idVec3 samples[] = { point + UP * 4.0f, point + UP * height, torso, torso + shoulder, torso - shoulder };
	for( const idVec3& sample : samples )
	{
		trace_t trace;
		if( !gameLocal.clip.TracePoint( trace, placement.eye, sample, MASK_OPAQUE, placement.player ) ||
				trace.fraction <= 0.0f ) return false;
		if( IsWorldOrStaticFloor( trace.c.entityNum ) ) continue;
		const idEntity* blocker = gameLocal.entities[trace.c.entityNum];
		if( !blocker || blocker->GetType() != &idDoor::Type ||
				static_cast<const idDoor*>( blocker )->GetMoveMaster() != door ) return false;
	}
	return true;
}

static bool AmbushPlayer( idPlayer* player, int area )
{
	if( !player || !Safe( player, area ) || player->health < 55 || player->fl.notarget || BerserkLeft( player ) > 0 ) return false;
	if( RetryRelief( gameLocal.world->spawnArgs, player->GetPhysics()->GetOrigin() ) ) return false;
	const float supplies = Supplies( player );
	return supplies >= ThinReserve && Arsenal( player, supplies ) >= 0.25f;
}

constexpr const char* AMBUSH_TYPES[] = { "monster_demon_imp", "monster_zombie_fat", "monster_demon_pinky" };
constexpr float AMBUSH_OFFSETS[] = { 0.0f, 38.0f, -38.0f, 70.0f, -70.0f, 100.0f, -100.0f };

struct AmbushOpportunity
{
	idEntityPtr<idDoor> door;
	idVec3 center;
	idVec3 point;
	idVec3 scannedFrom;
	qhandle_t handle = 0;
	int area = -1;
	int index = -1;
	int at = -1;
	int firstAt = -1;
};

struct AmbushScout
{
	int area = -1;
	int portal = 0;
	int role = 0;
	int offset = 0;
	int visited = 0;
	AmbushLane lane;
	idEntityPtr<idDoor> door;
	AmbushOpportunity cache[ARRAY_COUNT( AMBUSH_TYPES )][4];
	ScoutStats stats;
};

static AmbushScout ambushScout;
static int nextScoutStep;
static int nextScoutReport;

static int AmbushRole( const char* type )
{
	for( int i = 0; i < ARRAY_COUNT( AMBUSH_TYPES ); ++i )
	{
		if( !idStr::Icmp( type, AMBUSH_TYPES[i] ) ) return i;
	}
	return -1;
}

static idVec3 AmbushHeading( idPlayer* player )
{
	idVec3 motion = player->GetPhysics()->GetLinearVelocity();
	motion.z = 0.0f;
	if( motion.Normalize() > 45.0f ) return motion;
	return idAngles( 0.0f, player->viewAngles.yaw, 0.0f ).ToForward();
}

static bool AmbushAhead( const idVec3& offset, const idVec3& heading )
{
	idVec3 horizontal = offset;
	horizontal.z = 0.0f;
	return horizontal * heading >= 0.4f * horizontal.Length();
}

static unsigned AmbushPortalDraw( const idDict& state, qhandle_t handle )
{
	// Reuse the chapter seed without consuming the plan's random sequence.
	return ChapterDraw( state.GetInt( "dir_seed" ), state.GetInt( CampaignKey ), handle );
}

static idDoor* AmbushBarrier( idPlayer* player, const AmbushLane& lane )
{
	trace_t barrier;
	if( !gameLocal.clip.TracePoint( barrier, lane.nearSide + UP * 40.0f, lane.farSide + UP * 40.0f,
			CONTENTS_SOLID, player ) || barrier.fraction <= 0.0f ) return NULL;
	idEntity* blocker = gameLocal.entities[barrier.c.entityNum];
	if( !blocker || blocker->GetType() != &idDoor::Type ) return NULL;
	idMover_Binary* master = static_cast<idDoor*>( blocker )->GetMoveMaster();
	if( !master || master->GetType() != &idDoor::Type ) return NULL;
	idDoor* door = static_cast<idDoor*>( master );
	return door->DirectorDoorPortal( true ) == lane.portal.portalHandle ? door : NULL;
}

static Rejection CheckAmbushPoint( const Placement& placement, const AmbushLane& lane, idDoor* door,
	const idVec3& expected, bool probe, idVec3& point )
{
	if( !OnFloor( placement, expected, probe ? 24.0f : 4.0f, probe ? 36.0f : 8.0f, point ) ||
			( !probe && ( point - expected ).LengthSqr() > Square( 2.0f ) ) ||
			( point - lane.farSide ) * lane.across < -8.0f ||
			!IndoorArea( gameRenderWorld->PointInArea( point + UP * 40.0f ) ) ) return Rejection::Floor;
	if( !ClearOfHazards( placement, point ) ) return Rejection::Hazard;
	if( !AmbushRoute( placement, point, lane.farSide ) ) return Rejection::Route;
	if( !door->DirectorDoorSweepClear( placement.hull + point ) ) return Rejection::DoorSweep;
	if( !AmbushOccluded( placement, door, point ) ) return Rejection::Visible;
	return Rejection::None;
}

static void RememberAmbush( int role, AmbushOpportunity candidate )
{
	AmbushOpportunity* oldest = &ambushScout.cache[role][0];
	for( AmbushOpportunity& saved : ambushScout.cache[role] )
	{
		if( saved.area == candidate.area && saved.handle == candidate.handle )
		{
			if( ScoutFresh( saved.at ) ) candidate.firstAt = saved.firstAt;
			saved = candidate;
			return;
		}
		if( saved.at < oldest->at ) oldest = &saved;
	}
	*oldest = candidate;
}

static void NextAmbushPortal()
{
	++ambushScout.portal;
	++ambushScout.visited;
	ambushScout.role = 0;
	ambushScout.offset = 0;
	ambushScout.door = NULL;
}

static void NextAmbushRole()
{
	ambushScout.offset = 0;
	if( ++ambushScout.role >= ARRAY_COUNT( AMBUSH_TYPES ) ) NextAmbushPortal();
}

static bool ClosedAmbushExit( const exitPortal_t& portal, int area )
{
	return portal.w && portal.portalHandle && ( portal.blockingBits & PS_BLOCK_VIEW ) &&
		portal.areas[0] == area && portal.areas[1] != area && IndoorArea( portal.areas[1] );
}

static int ClosestAmbushPortal( idPlayer* player, const idDict& state, int area, int count )
{
	const idVec3 origin = player->GetPhysics()->GetOrigin();
	const idVec3 heading = AmbushHeading( player );
	float closest = Square( 540.0f );
	int index = 0;
	for( int i = 0; i < count; ++i )
	{
		const exitPortal_t portal = gameRenderWorld->GetPortal( area, i );
		if( !ClosedAmbushExit( portal, area ) || state.GetBool( va( "dir_ambush_used_%d", portal.portalHandle ) ) ) continue;
		const idVec3 ahead = portal.w->GetCenter() - origin;
		const float distance = ahead.LengthSqr();
		if( distance < closest && AmbushAhead( ahead, heading ) )
		{
			closest = distance;
			index = i;
		}
	}
	return index;
}

static void ScoutAmbushStep( idPlayer* player, int area, const idDict& state )
{
	AmbushScout& scout = ambushScout;
	const int count = gameRenderWorld->NumPortalsInArea( area );
	if( !count ) return;
	if( area != scout.area || scout.visited >= count )
	{
		scout.area = area;
		scout.portal = ClosestAmbushPortal( player, state, area, count );
		scout.role = scout.offset = scout.visited = 0;
		scout.door = NULL;
	}
	scout.portal %= count;
	const exitPortal_t portal = gameRenderWorld->GetPortal( area, scout.portal );
	if( !ClosedAmbushExit( portal, area ) || state.GetBool( va( "dir_ambush_used_%d", portal.portalHandle ) ) )
	{
		scout.stats.Record( Rejection::PortalClosed );
		NextAmbushPortal();
		return;
	}
	const idVec3 center = portal.w->GetCenter();
	const idVec3 ahead = center - player->GetPhysics()->GetOrigin();
	if( ahead.LengthSqr() > Square( 540.0f ) )
	{
		scout.stats.Record( Rejection::Distance );
		NextAmbushPortal();
		return;
	}
	const char* type = AMBUSH_TYPES[scout.role];
	if( !state.GetBool( va( "dir_seen_type_%s", type ) ) )
	{
		NextAmbushRole();
		return;
	}
	for( const AmbushOpportunity& saved : scout.cache[scout.role] )
	{
		if( saved.area == area && saved.handle == portal.portalHandle && ScoutFresh( saved.at ) &&
			gameLocal.time - saved.at < 550 &&
			( player->GetPhysics()->GetOrigin() - saved.scannedFrom ).LengthSqr() < Square( 64.0f ) )
		{
			NextAmbushRole();
			return;
		}
	}
	AmbushLane& lane = scout.lane;
	idDoor* door = scout.door.GetEntity();
	if( !door )
	{
		if( !BuildAmbushLane( player, portal, lane ) )
		{
			scout.stats.Record( Rejection::DoorLane );
			NextAmbushPortal();
			return;
		}
		door = AmbushBarrier( player, lane );
		scout.door = door;
	}
	if( !door || door->DirectorDoorPortal( true ) != portal.portalHandle )
	{
		scout.stats.Record( Rejection::DoorClass );
		NextAmbushPortal();
		return;
	}

	Placement placement;
	if( !InitPlacement( player, type, placement, true ) )
	{
		scout.stats.Record( placementRejection );
		NextAmbushRole();
		return;
	}
	if( !AmbushRoute( placement, placement.origin, lane.nearSide ) ||
			!DoorWalk( placement.aas, lane.farSide, lane.nearSide ) )
	{
		scout.stats.Record( Rejection::Route );
		NextAmbushRole();
		return;
	}
	const unsigned draw = AmbushPortalDraw( state, portal.portalHandle );
	const int offsetCount = ARRAY_COUNT( AMBUSH_OFFSETS );
	const float offset = AMBUSH_OFFSETS[scout.offset / 2] * ( draw & 1 ? 1.0f : -1.0f );
	const idVec3 side( -lane.across.y, lane.across.x, 0.0f );
	const bool imp = scout.role == 0;
	const float depth = scout.offset % 2 == 0 ? ( imp ? 110.0f : 38.0f ) : ( imp ? 68.0f : 16.0f );
	const idVec3 expected = lane.farSide + lane.across * depth + side * offset;
	AmbushOpportunity candidate;
	const Rejection reason = CheckAmbushPoint( placement, lane, door, expected, true, candidate.point );
	scout.stats.Record( reason );
	if( reason == Rejection::None )
	{
		candidate.door = door;
		candidate.center = center;
		candidate.scannedFrom = placement.origin;
		candidate.handle = portal.portalHandle;
		candidate.area = area;
		candidate.index = scout.portal;
		candidate.at = candidate.firstAt = gameLocal.time;
		RememberAmbush( scout.role, candidate );
		NextAmbushRole();
	}
	else if( ++scout.offset >= offsetCount * 2 ) NextAmbushRole();
}

static void ResetScouting()
{
	approachScout = ApproachScout();
	ambushScout = AmbushScout();
	nextScoutStep = nextScoutReport = 0;
}

static void ScoutOpportunities( idPlayer* player )
{
	const int now = gameLocal.time;
	if( now < nextScoutStep || !player || !gameRenderWorld || !player->AI_ONGROUND ) return;
	nextScoutStep = now + SCOUT_STEP_MS;
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	if( !Safe( player, area ) ) return;

	const Rejection before = placementRejection;
	ScoutApproaches( player );
	const idDict& state = gameLocal.world->spawnArgs;
	if( state.GetInt( "dir_ambush_count" ) < 2 )
	{
		const uint64 started = Sys_Microseconds();
		for( int i = 0; i < 3; ++i )
		{
			ScoutAmbushStep( player, area, state );
			if( Sys_Microseconds() - started >= SCOUT_PASS_US ) break;
		}
		ambushScout.stats.Timed( Sys_Microseconds() - started );
	}
	placementRejection = before;
	if( now >= nextScoutReport )
	{
		if( trace.GetBool() )
		{
			approachScout.stats.Report( "approach" );
			ambushScout.stats.Report( "ambush" );
		}
		else
		{
			approachScout.stats = ScoutStats();
			ambushScout.stats = ScoutStats();
		}
		nextScoutReport = now + 2500;
	}
}

static AmbushOpportunity* BestAmbushOpportunity( idPlayer* player, const char* type )
{
	const int role = AmbushRole( type );
	if( role < 0 || !player || !gameRenderWorld ) return NULL;
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	const idVec3 origin = player->GetPhysics()->GetOrigin();
	const idVec3 heading = AmbushHeading( player );

	AmbushOpportunity* best = NULL;
	float closest = 440.0f;
	for( AmbushOpportunity& candidate : ambushScout.cache[role] )
	{
		if( !ScoutFresh( candidate.at ) || !candidate.door.GetEntity() ||
			gameLocal.world->spawnArgs.GetBool( va( "dir_ambush_used_%d", candidate.handle ) ) ) continue;
		const idVec3 ahead = candidate.center - origin;
		const float distance = ahead.Length();
		if( distance < 66.0f || distance >= closest || !AmbushAhead( ahead, heading ) ) continue;
		if( area != candidate.area &&
			( !IndoorArea( area ) || !gameRenderWorld->AreasAreConnected( area, candidate.area, PS_BLOCK_VIEW ) ) ) continue;
		best = &candidate;
		closest = distance;
	}
	return best;
}

static qhandle_t AmbushScouted( const char* type )
{
	const AmbushOpportunity* candidate = BestAmbushOpportunity( gameLocal.GetLocalPlayer(), type );
	return candidate ? candidate->handle : 0;
}

static idAI* TryAmbush( idPlayer* player, const char* type, unsigned )
{
	idDict& state = gameLocal.world->spawnArgs;
	const int now = gameLocal.time;
	if( !g_monsters.GetBool() || state.GetInt( "dir_mode" ) != 2 ||
			state.FindKey( "dir_lock_door" ) || state.FindKey( "dir_ambush_actor" ) ||
			state.GetInt( "dir_ambush_count" ) >= 2 || now < state.GetInt( "dir_ambush_ready" ) ) return NULL;

	const uint64 started = Sys_Microseconds();
	AmbushOpportunity* candidate = BestAmbushOpportunity( player, type );
	if( !candidate )
	{
		Log( "scout miss kind=ambush reason=cache-empty cost_us=%llu", static_cast<unsigned long long>( Sys_Microseconds() - started ) );
		return NULL;
	}

	const int area = candidate->area;
	const int playerArea = gameRenderWorld->PointInArea( player->GetEyePosition() );
	const qhandle_t selectedHandle = candidate->handle;
	const int age = now - candidate->at;
	idDoor* selected = candidate->door.GetEntity();
	Placement placement;
	AmbushLane lane;
	idVec3 selectedPoint;
	Rejection reason = Rejection::Player;
	if( AmbushPlayer( player, playerArea ) && player->AI_ONGROUND )
	{
		if( !InitPlacement( player, type, placement ) ) reason = placementRejection;
		else if( !selected || selected->DirectorDoorPortal( true ) != selectedHandle ||
				candidate->index >= gameRenderWorld->NumPortalsInArea( area ) ) reason = Rejection::DoorClass;
		else
		{
			const exitPortal_t portal = gameRenderWorld->GetPortal( area, candidate->index );
			const idVec3 ahead = candidate->center - placement.origin;
			if( portal.portalHandle != selectedHandle || !ClosedAmbushExit( portal, area ) )
				reason = Rejection::PortalClosed;
			else if( !AmbushAhead( ahead, AmbushHeading( player ) ) ) reason = Rejection::Behind;
			else if( !BuildAmbushLane( player, portal, lane ) ) reason = Rejection::DoorLane;
			else if( ahead * lane.across < -8.0f ) reason = Rejection::Behind;
			else if( AmbushBarrier( player, lane ) != selected ) reason = Rejection::DoorClass;
			else if( !AmbushRoute( placement, placement.origin, lane.nearSide ) ||
					!DoorWalk( placement.aas, lane.farSide, lane.nearSide ) ) reason = Rejection::Route;
			else reason = CheckAmbushPoint( placement, lane, selected, candidate->point, false, selectedPoint );
		}
	}
	candidate->at = -1;
	Log( "scout use kind=ambush type=%s portal=%d age_ms=%d reason=%s cost_us=%llu", type, selectedHandle, age,
		ReasonName( reason ), static_cast<unsigned long long>( Sys_Microseconds() - started ) );
	if( reason != Rejection::None ) return NULL;

	idDict args;
	args.Set( "classname", type );
	args.SetVector( "origin", selectedPoint );
	args.SetFloat( "angle", ( placement.origin - selectedPoint ).ToYaw() );
	args.SetInt( "hide", 2 ); // Preserve the target when the stock script shows the actor.
	args.SetBool( "ignore_flashlight", true );
	args.Set( "on_activate", "" ); // Start ordinary attacks without the standing sight animation.
	args.SetBool( "director_owned", true );
	args.SetBool( "dir_ambush", true );
	args.SetBool( "dir_ambush_armed", true );
	idEntity* entity = NULL;
	if( !gameLocal.SpawnEntityDef( args, &entity ) || !entity )
	{
		Log( "ambush stage_failed type=%s portal=%d reason=spawn", type, selectedHandle );
		return NULL;
	}
	if( !entity->IsType( idAI::Type ) || !entity->IsHidden() )
	{
		entity->PostEventMS( &EV_Remove, 0 );
		Log( "ambush stage_failed type=%s portal=%d reason=unexpected_actor", type, selectedHandle );
		return NULL;
	}
	idEntityPtr<idEntity> actor;
	actor = entity;
	state.SetInt( "dir_ambush_actor", actor.GetSpawnId() );
	state.Set( "dir_ambush_door", selected->GetName() );
	state.SetInt( "dir_ambush_area", area );
	state.SetInt( "dir_ambush_portal", selectedHandle );
	state.SetInt( "dir_ambush_opportunity_at", candidate->firstAt );
	state.SetInt( "dir_ambush_armed_at", now );
	state.SetVector( "dir_ambush_center", candidate->center );
	state.SetVector( "dir_ambush_across", lane.across );
	state.SetInt( "dir_ambush_until", now + AMBUSH_WAIT );
	state.SetInt( "dir_ambush_ready", now + AMBUSH_COOLDOWN );
	state.SetInt( "dir_ambush_count", state.GetInt( "dir_ambush_count" ) + 1 );
	state.SetBool( va( "dir_ambush_used_%d", selectedHandle ), true );
	Log( "ambush armed door=%s type=%s actor=%d portal=%d opportunity_age_ms=%d distance=%.0f speed=%.0f",
		selected->GetName(), type, entity->entityNumber, selectedHandle, now - candidate->firstAt,
		( candidate->center - placement.origin ).Length(), placement.speed );
	return static_cast<idAI*>( entity );
}

static idAI* AmbushActor( const idDict& state, const char* key )
{
	idEntityPtr<idEntity> ptr;
	ptr.SetSpawnId( state.GetInt( key ) );
	idEntity* entity = ptr.GetEntity();
	return entity && entity->IsType( idAI::Type ) ? static_cast<idAI*>( entity ) : NULL;
}

static void EndAmbush( idDict& state, idAI* actor, idPlayer* target, const char* reason, const char* muzzle = NULL )
{
	const char* door = state.GetString( "dir_ambush_door" );
	const int now = gameLocal.time;
	const int opened = state.GetInt( "dir_ambush_opened_at", -1 );
	Log( "ambush %s door=%s type=%s reason=%s actor=%d opportunity_ms=%d armed_ms=%d opening_ms=%d",
		target ? "release" : "cancel", door, actor ? actor->GetEntityDefName() : "-", reason, actor ? actor->entityNumber : -1,
		now - state.GetInt( "dir_ambush_opportunity_at", now ), now - state.GetInt( "dir_ambush_armed_at", now ),
		opened >= 0 ? now - opened : -1 );
	const char* keys[] = {
		"dir_ambush_actor", "dir_ambush_door", "dir_ambush_area", "dir_ambush_portal", "dir_ambush_until",
		"dir_ambush_opportunity_at", "dir_ambush_armed_at", "dir_ambush_center", "dir_ambush_across",
		"dir_ambush_touch_at", "dir_ambush_opened_at"
	};
	for( const char* key : keys ) state.Delete( key );
	if( !actor ) return;
	if( !target )
	{
		actor->PostEventMS( &EV_Remove, 0 );
		return;
	}

	FundEncounter( state, actor->GetEntityDefName() );
	actor->spawnArgs.Delete( "dir_ambush_armed" );
	actor->spawnArgs.SetInt( "dir_birth", now );
	actor->ProcessEvent( &EV_Activate, target );
	idEntityPtr<idEntity> ptr;
	ptr = actor;
	state.SetInt( "dir_ambush_attack_actor", ptr.GetSpawnId() );
	state.SetInt( "dir_ambush_attack_opened", opened );
	state.SetInt( "dir_ambush_attack_released", now );
	state.SetInt( "dir_ambush_attack_baseline", actor->LastAttackTime() );
	state.Set( "dir_ambush_attack_method", "stock" );
	if( muzzle && actor->GetEnemy() == target )
	{
		static_cast<idActor*>( actor )->Show();
		actor->StartSound( "snd_attackmissile", SND_CHANNEL_WEAPON, 0, false, NULL );
		actor->ProcessEvent( &AI_AttackMissile, muzzle );
		state.Set( "dir_ambush_attack_method", "opening_missile" );
	}
}

static void ReportAmbushAttack( idDict& state )
{
	if( !state.FindKey( "dir_ambush_attack_actor" ) ) return;
	const int now = gameLocal.time;
	const int released = state.GetInt( "dir_ambush_attack_released" );
	idAI* actor = AmbushActor( state, "dir_ambush_attack_actor" );
	const int attack = actor ? actor->LastAttackTime() : 0;
	const bool attacked = actor && attack >= released && attack > state.GetInt( "dir_ambush_attack_baseline" );
	if( !attacked && actor && actor->health > 0 && now - released < AMBUSH_ATTACK_WINDOW ) return;
	Log( "ambush first_attack type=%s actor=%d method=%s observed=%d opening_ms=%d release_ms=%d",
		actor ? actor->GetEntityDefName() : "-", actor ? actor->entityNumber : -1, state.GetString( "dir_ambush_attack_method" ),
		attacked, attacked ? attack - state.GetInt( "dir_ambush_attack_opened", attack ) : -1, attacked ? attack - released : -1 );
	state.Delete( "dir_ambush_attack_actor" );
	state.Delete( "dir_ambush_attack_opened" );
	state.Delete( "dir_ambush_attack_released" );
	state.Delete( "dir_ambush_attack_baseline" );
	state.Delete( "dir_ambush_attack_method" );
}

static bool AmbushClosedForPlayer( idPlayer* player, idDoor* door, const idDict& state )
{
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	const int armedArea = state.GetInt( "dir_ambush_area", -1 );
	const qhandle_t handle = state.GetInt( "dir_ambush_portal" );
	const idVec3 offset = player->GetPhysics()->GetOrigin() - state.GetVector( "dir_ambush_center" );
	return handle && door->DirectorDoorPortal( true ) == handle &&
		( gameRenderWorld->GetPortalState( handle ) & PS_BLOCK_VIEW ) &&
		offset.LengthSqr() <= Square( 520.0f ) && offset * state.GetVector( "dir_ambush_across" ) < 8.0f &&
		IndoorArea( armedArea ) && ( area == armedArea ||
			( IndoorArea( area ) && gameRenderWorld->AreasAreConnected( area, armedArea, PS_BLOCK_VIEW ) ) );
}

static const char* ClearAmbushMissile( idAI* actor, idPlayer* player )
{
	if( idStr::Icmp( actor->GetEntityDefName(), AMBUSH_TYPES[0] ) ||
		idStr::Icmp( actor->spawnArgs.GetString( "def_projectile" ), "projectile_impfireball" ) ) return NULL;
	const char* muzzle = "RMissile";
	const jointHandle_t joint = actor->GetAnimator()->GetJointHandle( muzzle );
	idVec3 start, aim;
	idMat3 axis;
	if( joint == INVALID_JOINT || !actor->GetJointWorldTransform( joint, gameLocal.time, start, axis ) ) return NULL;

	// Require space to react, an unobstructed firing lane, and the engine's projectile path test.
	const idVec3 end = player->GetPhysics()->GetAbsBounds().GetCenter();
	if( ( end - start ).LengthSqr() < Square( 115.0f ) ||
		( end - start ).LengthSqr() > Square( 360.0f ) ) return NULL;
	trace_t trace;
	gameLocal.clip.TracePoint( trace, start, end, MASK_SHOT_BOUNDINGBOX, actor );
	if( trace.fraction < 1.0f && gameLocal.GetTraceEntity( trace ) != player ) return NULL;
	return actor->GetAimDir( start, player, actor, aim ) ? muzzle : NULL;
}

static void UpdateAmbush( idPlayer* player )
{
	idDict& state = gameLocal.world->spawnArgs;
	ReportAmbushAttack( state );
	if( !state.FindKey( "dir_ambush_actor" ) ) return;
	const int now = gameLocal.time;
	idAI* actor = AmbushActor( state, "dir_ambush_actor" );
	idDoor* door = LockdownDoor( state.GetString( "dir_ambush_door" ) );
	const int area = player ? gameRenderWorld->PointInArea( player->GetEyePosition() ) : -1;
	if( !actor || !actor->IsHidden() || !actor->spawnArgs.GetBool( "dir_ambush_armed" ) ||
		!door || !g_monsters.GetBool() || !AmbushPlayer( player, area ) || state.FindKey( "dir_lock_door" ) )
	{
		EndAmbush( state, actor, NULL, "unsafe_or_actor_changed" );
		return;
	}

	const int touch = state.GetInt( "dir_ambush_touch_at", -1 );
	if( touch < 0 )
	{
		if( now >= state.GetInt( "dir_ambush_until" ) ) EndAmbush( state, actor, NULL, "expired" );
		else if( !AmbushClosedForPlayer( player, door, state ) ) EndAmbush( state, actor, NULL, "door_or_approach_changed" );
		return;
	}
	const qhandle_t handle = state.GetInt( "dir_ambush_portal" );
	if( !handle || door->GetActivator() != player || !door->IsOpen() || door->IsBlocked() ||
		( gameRenderWorld->GetPortalState( handle ) & PS_BLOCK_VIEW ) )
	{
		EndAmbush( state, actor, NULL, "no_player_opening" );
		return;
	}
	if( !state.FindKey( "dir_ambush_opened_at" ) )
	{
		state.SetInt( "dir_ambush_opened_at", now );
		Log( "ambush opened door=%s portal=%d opportunity_ms=%d armed_ms=%d touch_ms=%d", door->GetName(), handle,
			now - state.GetInt( "dir_ambush_opportunity_at" ), now - state.GetInt( "dir_ambush_armed_at" ), now - touch );
	}
	const int afterOpening = now - state.GetInt( "dir_ambush_opened_at" );
	const idVec3 origin = actor->GetPhysics()->GetOrigin();
	if( ( origin - player->GetPhysics()->GetOrigin() ).LengthSqr() > Square( 480.0f ) )
	{
		EndAmbush( state, actor, NULL, "player_left_opening" );
		return;
	}

	const bool imp = !idStr::Icmp( actor->GetEntityDefName(), AMBUSH_TYPES[0] );
	const char* muzzle = imp && afterOpening >= 100 ? ClearAmbushMissile( actor, player ) : NULL;
	const DoorOpener opener = OpeningAttack( afterOpening, imp, muzzle != NULL, door->DirectorDoorPortal( false ) == handle );
	if( opener == DoorOpener::Wait ) return;
	Placement placement;
	if( !InitPlacement( player, actor->GetEntityDefName(), placement ) || !ClearOfHazards( placement, origin ) )
	{
		EndAmbush( state, actor, NULL, "opening_position_blocked" );
		return;
	}
	EndAmbush( state, actor, player, opener == DoorOpener::Missile ? "clear_opening_shot" : "stock_opening_attack", muzzle );
}

// Remember the qualifying local-player touch. The native mover acts immediately
// afterward and the per-frame update confirms that it actually opened.
void DoorAmbushTouch( idDoor* door, idEntity* other )
{
	if( !other || other != gameLocal.GetLocalPlayer() || !Running() || !gameRenderWorld ) return;
	idDict& state = gameLocal.world->spawnArgs;
	if( !state.FindKey( "dir_ambush_actor" ) || state.FindKey( "dir_ambush_touch_at" ) ||
		idStr::Icmp( door->GetName(), state.GetString( "dir_ambush_door" ) ) ) return;
	idPlayer* player = static_cast<idPlayer*>( other );
	idAI* actor = AmbushActor( state, "dir_ambush_actor" );
	const int now = gameLocal.time;
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	if( !actor || !actor->IsHidden() || !actor->spawnArgs.GetBool( "dir_ambush_armed" ) ||
		!AmbushPlayer( player, area ) || now >= state.GetInt( "dir_ambush_until" ) ||
		!AmbushClosedForPlayer( player, door, state ) )
	{
		EndAmbush( state, actor, NULL, "unsafe_touch" );
		return;
	}

	Placement placement;
	const idVec3 point = actor->GetPhysics()->GetOrigin();
	const idVec3 origin = player->GetPhysics()->GetOrigin();
	const bool closeRange = !idStr::Icmp( actor->GetEntityDefName(), AMBUSH_TYPES[1] );
	if( ( point - origin ).LengthSqr() < Square( closeRange ? 66.0f : 96.0f ) ||
		!InitPlacement( player, actor->GetEntityDefName(), placement ) ||
		!ClearOfHazards( placement, point ) || !door->DirectorDoorSweepClear( placement.hull + point ) ||
		!AmbushOccluded( placement, door, point ) )
	{
		EndAmbush( state, actor, NULL, "unsafe_opening_position" );
		return;
	}
	state.SetInt( "dir_ambush_touch_at", now );
}
