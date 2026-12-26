// SPDX-License-Identifier: GPL-3.0-or-later

namespace director
{
static void Log( const char* format, ... );

namespace
{
constexpr float MIN_SPAWN_DISTANCE = 192.0f;
constexpr float MAX_SPAWN_DISTANCE = 800.0f;
constexpr float MAX_WALK_DISTANCE = 1000.0f;
constexpr float ARRIVAL_LOOKAHEAD = 0.8f;
constexpr float MAX_EYE_ADVANCE = 256.0f;
constexpr float MIN_EYE_ADVANCE = 16.0f;
constexpr float APPROACH_COS = 0.45f;
constexpr int WALK_TRAVEL = TFL_WALK | TFL_AIR;
constexpr int FLY_TRAVEL = WALK_TRAVEL | TFL_FLY;
constexpr int HAZARD_CONTENTS = CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA;
const idVec3 UP( 0.0f, 0.0f, 1.0f );
const idBounds NAV_SEARCH( idVec3( -28, -28, -40 ), idVec3( 28, 28, 32 ) );

enum class Rejection
{
	None,
	Player,
	Actor,
	PlayerNav,
	Floor,
	Distance,
	Behind,
	Visible,
	Exposed,
	Hazard,
	Nav,
	Route,
	AirRoute,
	Arrival,
	Portal,
	Spawn,
	PortalClosed,
	DoorClass,
	DoorLane,
	DoorSweep,
	PortalRoll,
	CacheEmpty,
	Stale,
	Count
};

Rejection placementRejection = Rejection::None;

struct Placement
{
	idPlayer* player;
	idAAS* aas;
	idBounds hull;
	idVec3 origin;
	idVec3 eye;
	idMat3 viewAxis;
	idVec3 viewHeading;
	idVec3 motion;
	idVec3 heading;
	idVec3 futureEyes[3];
	int futureEyeCount = 0;
	float viewWidth;
	float viewHeight;
	float speed;
	bool fast;
	bool flying;
	bool exterior = false;
	idVec3 playerNav;
	int playerArea;
};

void PlayMaggotArrivalCue( const idPlayer& player, const idVec3& source );

const char* ActorAasName( const char* type )
{
	if( !idStr::Icmp( type, "monster_demon_mancubus" ) ) return "aas_mancubus";
	return idStr::Icmp( type, "monster_demon_pinky" ) ? "aas48" : "aas96";
}

bool IsFlyingActor( const char* type )
{
	return !idStr::Icmp( type, "monster_flying_cacodemon" );
}

idAAS* ActorAas( const char* type )
{
	idAAS* aas = gameLocal.GetAAS( ActorAasName( type ) );
	if( !aas || !aas->GetSettings() || ( IsFlyingActor( type ) && !aas->GetSettings()->allowFlyReachabilities ) )
	{
		return NULL;
	}
	return aas;
}

int WalkArea( const Placement& placement, const idVec3& point, idVec3& navPoint );

int FlyArea( const Placement& placement, const idVec3& point )
{
	const int area = placement.aas->PointAreaNum( point );
	if( area <= 0 || !( placement.aas->AreaFlags( area ) & ( AREA_REACHABLE_WALK | AREA_REACHABLE_FLY ) ) ||
			( placement.aas->AreaFlags( area ) & ( AREA_LIQUID | AREA_CROUCH ) ) ||
			( placement.aas->AreaTravelFlags( area ) & ~FLY_TRAVEL ) )
	{
		return 0;
	}
	return area;
}

bool ActorHull( const char* monsterDef, Placement& placement, int& flyOffset )
{
	const idDict* monster = gameLocal.FindEntityDefDict( monsterDef, false );
	if( !monster )
	{
		return false;
	}
	const idDict& def = *monster;
	if( placement.flying ) flyOffset = def.GetInt( "fly_offset" );
	const idTypeInfo* type = idClass::GetClass( def.GetString( "spawnclass" ) );
	if( !type || !type->IsType( idAI::Type ) || idStr::Icmp( def.GetString( "use_aas" ), ActorAasName( monsterDef ) ) ||
			def.GetBool( "big_monster" ) || def.GetBool( "noclipmodel" ) || *def.GetString( "clipmodel" ) )
	{
		return false;
	}

	// Match the box constructed by idEntity::InitDefaultPhysics.
	idBounds& hull = placement.hull;
	if( !def.GetVector( "mins", NULL, hull[0] ) || !def.GetVector( "maxs", NULL, hull[1] ) )
	{
		idVec3 size;
		if( !def.GetVector( "size", NULL, size ) )
		{
			return false;
		}
		hull[0].Set( -0.5f * size.x, -0.5f * size.y, 0.0f );
		hull[1].Set( 0.5f * size.x, 0.5f * size.y, size.z );
	}
	return true;
}

bool InitPlacement( idPlayer* player, const char* monsterDef, Placement& placement, bool scouting = false )
{
	if( !player || !monsterDef || !gameRenderWorld ||
			!player->GetPhysics()->GetGravityNormal().Compare( -UP, 0.01f ) )
	{
		placementRejection = Rejection::Player;
		return false;
	}
	placementRejection = Rejection::Actor;
	placement.player = player;
	placement.flying = IsFlyingActor( monsterDef );
	placement.aas = ActorAas( monsterDef );
	if( !placement.aas ) return false;
	const idBounds& navHull = placement.aas->GetSettings()->boundingBoxes[0];
	idBounds& hull = placement.hull;
	int flyOffset = 0;
	if( scouting )
	{
		// Looking up an unused actor definition can load media synchronously.
		// Scan with the navigation hull. Always revalidate the real actor at use.
		if( placement.flying ) return false;
		hull = navHull;
	}
	else if( !ActorHull( monsterDef, placement, flyOffset ) ) return false;
	if( !navHull.ContainsPoint( hull[0] ) || !navHull.ContainsPoint( hull[1] ) ||
			hull[0].z != 0.0f || hull[1].z <= 0.0f || hull[0].x >= hull[1].x || hull[0].y >= hull[1].y )
	{
		return false;
	}

	placement.origin = player->GetPhysics()->GetOrigin();
	placementRejection = Rejection::PlayerNav;
	if( placement.flying )
	{
		// The actor flies toward its target's eye height plus the stock offset.
		placement.playerNav = placement.origin + player->EyeOffset() + UP * flyOffset;
		placement.playerArea = FlyArea( placement, placement.playerNav );
		if( !placement.playerArea )
		{
			return false;
		}
	}
	else
	{
		placement.playerArea = WalkArea( placement, placement.origin, placement.playerNav );
	}
	if( !placement.playerArea )
	{
		player->GetAASLocation( placement.aas, placement.playerNav, placement.playerArea );
		if( placement.playerArea <= 0 || ( placement.playerNav - placement.origin ).LengthSqr() > Square( 40.0f ) )
		{
			return false;
		}
		const idVec3 cached = placement.playerNav;
		placement.playerArea = WalkArea( placement, cached, placement.playerNav );
		if( !placement.playerArea )
		{
			return false;
		}
	}

	const renderView_t* view = player->GetRenderView();
	float fovX, fovY;
	if( view && view->fov_x > 0.0f && view->fov_y > 0.0f )
	{
		placement.eye = view->vieworg;
		placement.viewAxis = view->viewaxis;
		fovX = view->fov_x;
		fovY = view->fov_y;
	}
	else
	{
		player->GetViewPos( placement.eye, placement.viewAxis );
		gameLocal.CalcFov( player->CalcFov( true ), fovX, fovY );
	}
	// Leave a margin for view bob and the edge of the actor.
	placement.viewWidth = idMath::Tan( DEG2RAD( Min( 85.0f, fovX * 0.5f + 8.0f ) ) );
	placement.viewHeight = idMath::Tan( DEG2RAD( Min( 85.0f, fovY * 0.5f + 8.0f ) ) );
	placement.motion = player->GetPhysics()->GetLinearVelocity();
	placement.motion.z = 0.0f;
	placement.speed = placement.motion.Normalize();
	placement.fast = placement.speed > Max( 110.0f, pm_walkspeed.GetFloat() * 1.15f );
	placement.viewHeading = placement.viewAxis[0];
	placement.viewHeading.z = 0.0f;
	if( placement.viewHeading.Normalize() < 0.01f )
	{
		placement.viewHeading = idAngles( 0.0f, player->viewAngles.yaw, 0.0f ).ToForward();
	}
	placement.heading = placement.fast ? placement.motion : placement.viewHeading;
	return true;
}

void ProjectEyes( Placement& placement )
{
	const float distance = Min( MAX_EYE_ADVANCE, placement.speed * ARRIVAL_LOOKAHEAD );
	const idPhysics* physics = placement.player->GetPhysics();
	const idClipModel* hull = physics->GetClipModel();
	if( !placement.player->AI_ONGROUND || !hull || distance < MIN_EYE_ADVANCE )
	{
		return;
	}

	// Stop the projection at the first obstruction to the player's hull or camera.
	const idVec3 advance = placement.motion * distance;
	trace_t body, view;
	gameLocal.clip.Translation( body, placement.origin, placement.origin + advance,
		hull, hull->GetAxis(), physics->GetClipMask(), placement.player );
	gameLocal.clip.TracePoint( view, placement.eye, placement.eye + advance, MASK_OPAQUE, placement.player );
	const float travel = distance * Min( body.fraction, view.fraction );
	if( travel < MIN_EYE_ADVANCE )
	{
		return;
	}
	placement.futureEyeCount = ARRAY_COUNT( placement.futureEyes );
	for( int i = 0; i < placement.futureEyeCount; ++i )
	{
		const float step = ( travel - 4.0f ) * ( i + 1 ) / placement.futureEyeCount;
		placement.futureEyes[i] = placement.eye + placement.motion * step;
	}
}

bool IsWorldOrStaticFloor( int entityNum )
{
	if( entityNum == ENTITYNUM_WORLD )
	{
		return true;
	}
	const idEntity* ent = gameLocal.entities[entityNum];
	return ent && ent->IsType( idStaticEntity::Type ) && !ent->GetBindMaster();
}

bool OnFloor( const Placement& placement, const idVec3& sample, float rise, float drop, idVec3& point )
{
	trace_t floor;
	const int floorMask = MASK_MONSTERSOLID | HAZARD_CONTENTS;
	if( !gameLocal.clip.TracePoint( floor, sample + UP * rise, sample - UP * drop, floorMask, placement.player ) ||
			floor.fraction == 0.0f || ( floor.c.contents & HAZARD_CONTENTS ) ||
			floor.c.normal.z < placement.aas->GetSettings()->minFloorCos || !IsWorldOrStaticFloor( floor.c.entityNum ) )
	{
		return false;
	}
	const idVec3 ground = floor.endpos;
	// Sweep the actor, then confirm its feet remain close to the center trace.
	const float step = placement.aas->GetSettings()->maxStepHeight;
	if( !gameLocal.clip.TraceBounds( floor, ground + UP * step, ground - UP * 4.0f,
			placement.hull, floorMask, placement.player ) || floor.fraction == 0.0f ||
			( floor.c.contents & HAZARD_CONTENTS ) || !IsWorldOrStaticFloor( floor.c.entityNum ) ||
			floor.c.normal.z < placement.aas->GetSettings()->minFloorCos || ( floor.endpos - ground ).LengthSqr() > Square( step ) )
	{
		return false;
	}
	point = floor.endpos + UP;
	return true;
}

bool ProtectedDoor( const idEntity* ent )
{
	const idDict& args = ent->spawnArgs;
	return args.GetInt( "locked" ) || args.GetBool( "no_touch" ) || args.GetBool( "player_only" ) ||
		args.GetBool( "toggle" ) || args.GetBool( "crusher" ) || args.GetFloat( "damage" ) > 0.0f ||
		*args.GetString( "requires" ) || *args.GetString( "syncLock" ) || ent->targets.Num() ||
		gameLocal.program.GetDef( &type_entity, va( "$%s", ent->GetName() ), &def_namespace ) != NULL;
}

bool ClearOfEntities( const idBounds& bounds, bool atSpawn )
{
	constexpr int MAX_NEARBY = 48;
	idEntity* nearby[MAX_NEARBY];
	const int count = gameLocal.clip.EntitiesTouchingBounds( bounds, MASK_SOLID | CONTENTS_TRIGGER,
		nearby, MAX_NEARBY );
	for( int i = 0; i < count; ++i )
	{
		const idEntity* ent = nearby[i];
		if( ent->IsType( idDoor::Type ) )
		{
			const idDoor* door = static_cast<const idDoor*>( ent );
			const idMover_Binary* master = door->GetMoveMaster();
			if( ProtectedDoor( door ) || ( master && master != door && ProtectedDoor( master ) ) ||
					( atSpawn && door->GetPhysics()->GetAbsBounds().IntersectsBounds( bounds ) ) )
			{
				return false;
			}
		}
		else if( ent->IsType( idMover::Type ) || ent->IsType( idMover_Binary::Type ) ||
				ent->IsType( idMover_Periodic::Type ) || ent->IsType( idTrigger_Hurt::Type ) ||
				( ent->IsType( idTrigger_Multi::Type ) &&
					( ent->spawnArgs.GetBool( "anyTouch" ) || ent->spawnArgs.GetBool( "noClient" ) ||
						( atSpawn && ent->targets.Num() > 0 ) ) ) )
		{
			return false;
		}
	}
	return count < MAX_NEARBY;
}

bool ClearOfHazards( const Placement& placement, const idVec3& point )
{
	trace_t obstacle;
	const int mask = MASK_MONSTERSOLID | HAZARD_CONTENTS;
	if( gameLocal.clip.TraceBounds( obstacle, point, point, placement.hull, mask, placement.player ) )
	{
		return false;
	}
	if( gameLocal.vacuumAreaNum >= 0 )
	{
		const int area = gameRenderWorld->PointInArea( point + UP * ( placement.hull[1].z * 0.5f ) );
		if( area < 0 || placement.exterior != gameRenderWorld->AreasAreConnected( gameLocal.vacuumAreaNum, area, PS_BLOCK_AIR ) )
		{
			return false;
		}
	}
	// Leave room around airlocks even when the ordinary door is unlocked.
	if( placement.exterior )
	{
		idEntity* doors[32];
		int count = gameLocal.clip.EntitiesTouchingBounds( ( placement.hull + point ).Expand( 144.0f ), -1, doors, 32 );
		if( count == 32 ) return false;
		for( int i = 0; i < count; ++i )
			if( doors[i]->IsType( idDoor::Type ) ) return false;
	}
	return ClearOfEntities( ( placement.hull + point ).Expand( 16.0f ), true );
}

int WalkArea( const Placement& placement, const idVec3& point, idVec3& navPoint )
{
	const int area = placement.aas->PointReachableAreaNum( point, NAV_SEARCH, AREA_REACHABLE_WALK );
	if( area <= 0 || ( placement.aas->AreaFlags( area ) & ( AREA_LEDGE | AREA_LIQUID | AREA_CROUCH ) ) ||
			( placement.aas->AreaTravelFlags( area ) & ~WALK_TRAVEL ) )
	{
		return 0;
	}
	navPoint = point;
	placement.aas->PushPointIntoAreaNum( area, navPoint );
	return ( navPoint - point ).LengthSqr() <= Square( 16.0f ) ? area : 0;
}

bool RouteSegmentClear( const Placement& placement, const idVec3& from, const idVec3& to )
{
	if( ( to - from ).LengthSqr() < 1.0f )
	{
		return true;
	}
	// The AAS covers the feet and step height. Check what currently occupies the route.
	idBounds torso = placement.hull;
	torso[0].z = Min( placement.aas->GetSettings()->maxStepHeight + 2.0f, torso[1].z * 0.5f );
	trace_t trace;
	if( gameLocal.clip.TraceBounds( trace, from, to, torso, CONTENTS_SOLID | HAZARD_CONTENTS, placement.player ) )
	{
		return false;
	}
	idBounds corridor;
	corridor.FromBoundsTranslation( placement.hull, from, mat3_identity, to - from );
	return ClearOfEntities( corridor, false );
}

bool HasShortWalkRoute( const Placement& placement, int area, idVec3 from, float& length )
{
	length = 0.0f;
	for( int i = 0; i < 20 && area != placement.playerArea; ++i )
	{
		idReachability* reach = NULL;
		int travelTime;
		if( !placement.aas->RouteToGoalArea( area, from, placement.playerArea, WALK_TRAVEL, travelTime, &reach ) ||
				!reach || reach->travelType != TFL_WALK || reach->toAreaNum == area )
		{
			return false;
		}
		length += ( reach->start - from ).Length() + ( reach->end - reach->start ).Length();
		if( length > MAX_WALK_DISTANCE ||
				( placement.aas->AreaFlags( reach->toAreaNum ) & ( AREA_LIQUID | AREA_CROUCH ) ) ||
				!RouteSegmentClear( placement, from, reach->start ) || !RouteSegmentClear( placement, reach->start, reach->end ) )
		{
			return false;
		}
		area = reach->toAreaNum;
		from = reach->end;
	}
	length += ( placement.playerNav - from ).Length();
	return area == placement.playerArea && length <= MAX_WALK_DISTANCE &&
		RouteSegmentClear( placement, from, placement.playerNav );
}

bool HasShortRoute( const Placement& placement, int area, const idVec3& from, float& length )
{
	if( !placement.flying )
	{
		return HasShortWalkRoute( placement, area, from, length );
	}
	aasTrace_t navTrace;
	navTrace.flags = AREA_LIQUID | AREA_CROUCH;
	navTrace.travelFlags = ~FLY_TRAVEL;
	placement.aas->Trace( navTrace, from, placement.playerNav );
	if( navTrace.fraction < 1.0f )
	{
		return false;
	}
	aasPath_t path;
	if( !placement.aas->FlyPathToGoal( path, area, from, placement.playerArea, placement.playerNav, FLY_TRAVEL ) ||
			( path.moveGoal - placement.playerNav ).LengthSqr() > Square( 2.0f ) )
	{
		return false;
	}
	// Require the full flying hull to fit from the perch to the goal.
	trace_t trace;
	if( gameLocal.clip.TraceBounds( trace, from, placement.playerNav, placement.hull,
			MASK_MONSTERSOLID | HAZARD_CONTENTS, placement.player ) )
	{
		return false;
	}
	idBounds corridor;
	corridor.FromBoundsTranslation( placement.hull, from, mat3_identity, placement.playerNav - from );
	length = ( placement.playerNav - from ).Length();
	return ClearOfEntities( corridor, false );
}

bool InView( const Placement& placement, const idVec3& eye, const idVec3& point )
{
	const float height = placement.hull[1].z;
	const float width = Max( -placement.hull[0].x, placement.hull[1].x );
	const float depth = Max( -placement.hull[0].y, placement.hull[1].y );
	const float radius = idVec3( width, depth, height * 0.5f ).Length();
	const idVec3 center = point + UP * ( height * 0.5f ) - eye;
	const float far = center * placement.viewAxis[0] + radius;
	return far >= 0.0f &&
		idMath::Fabs( center * placement.viewAxis[1] ) <= far * placement.viewWidth + radius &&
		idMath::Fabs( center * placement.viewAxis[2] ) <= far * placement.viewHeight + radius;
}

bool InApproach( const Placement& placement, const idVec3& eye, const idVec3& point )
{
	// A lower floor can enter the camera after a small change of pitch.
	idVec3 offset = point - eye;
	offset.z = 0.0f;
	float forward = offset * placement.viewHeading;
	if( placement.speed * ARRIVAL_LOOKAHEAD >= MIN_EYE_ADVANCE )
	{
		forward = Max( forward, offset * placement.motion );
	}
	return forward >= APPROACH_COS * offset.Length();
}

bool BehindStaticCover( const Placement& placement, const idVec3& eye, const idVec3& point )
{
	const float height = placement.hull[1].z;
	const float width = Max( -placement.hull[0].x, placement.hull[1].x );
	const float depth = Max( -placement.hull[0].y, placement.hull[1].y );
	idVec3 toward = point - eye;
	toward.z = 0.0f;
	toward.Normalize();
	const float shoulder = Max( width, depth );
	const idVec3 side( -toward.y * shoulder, toward.x * shoulder, 0.0f );
	const idVec3 torso = point + UP * ( height * 0.68f );
	const idVec3 samples[] = { torso, point + UP * height, torso + side, torso - side, point + UP * 4.0f };
	for( const idVec3& sample : samples )
	{
		trace_t view;
		if( !gameLocal.clip.TracePoint( view, eye, sample, MASK_OPAQUE, placement.player ) ||
				view.fraction <= 0.0f || !IsWorldOrStaticFloor( view.c.entityNum ) )
		{
			return false;
		}
	}
	return true;
}

Rejection CheckConcealment( const Placement& placement, const idVec3& point, bool& covered )
{
	covered = true;
	const bool ahead = InApproach( placement, placement.eye, point );
	for( int i = -1; i < placement.futureEyeCount; ++i )
	{
		const idVec3& eye = i < 0 ? placement.eye : placement.futureEyes[i];
		if( BehindStaticCover( placement, eye, point ) )
		{
			continue;
		}
		covered = false;
		const bool inView = InView( placement, eye, point );
		if( i < 0 && inView )
		{
			return Rejection::Visible;
		}
		if( ahead || inView || InApproach( placement, eye, point ) )
		{
			return Rejection::Exposed;
		}
	}
	return Rejection::None;
}

Rejection CheckPosition( const Placement& placement, const idVec3& point, int& area, idVec3& nav, bool portal, bool& covered )
{
	const idVec3 offset = point - placement.origin;
	const float distanceSqr = offset.LengthSqr();
	if( distanceSqr < Square( MIN_SPAWN_DISTANCE ) || distanceSqr > Square( MAX_SPAWN_DISTANCE ) )
	{
		return Rejection::Distance;
	}
	if( portal && placement.fast && offset * placement.heading < placement.speed * 0.2f )
	{
		return Rejection::Behind;
	}
	covered = false;
	if( !portal )
	{
		const Rejection reason = CheckConcealment( placement, point, covered );
		if( reason != Rejection::None )
		{
			return reason;
		}
	}
	else if( distanceSqr < Square( 340.0f ) && InView( placement, placement.eye, point ) &&
			!BehindStaticCover( placement, placement.eye, point ) )
	{
		// Native long teleports start hidden and announce their arrival at range.
		return Rejection::Visible;
	}
	if( !ClearOfHazards( placement, point ) )
	{
		return Rejection::Hazard;
	}
	if( placement.flying )
	{
		nav = point;
		area = FlyArea( placement, point );
	}
	else
	{
		area = WalkArea( placement, point, nav );
	}
	return area > 0 ? Rejection::None : Rejection::Nav;
}

const char* ReasonName( Rejection reason )
{
	switch( reason )
	{
		case Rejection::Player: return "player-state";
		case Rejection::Actor: return "actor-definition";
		case Rejection::PlayerNav: return "player-aas";
		case Rejection::Floor: return "no-floor";
		case Rejection::Distance: return "distance";
		case Rejection::Behind: return "stale-behind";
		case Rejection::Visible: return "visible";
		case Rejection::Exposed: return "exposed-approach";
		case Rejection::Hazard: return "hazard-or-occupied";
		case Rejection::Nav: return "candidate-aas";
		case Rejection::Route: return "walk-route";
		case Rejection::AirRoute: return "flight-route";
		case Rejection::Arrival: return "late-arrival";
		case Rejection::Portal: return "portal-effect";
		case Rejection::Spawn: return "spawn-entity";
		case Rejection::PortalClosed: return "portal-state";
		case Rejection::DoorClass: return "protected-door";
		case Rejection::DoorLane: return "door-lane";
		case Rejection::DoorSweep: return "door-sweep";
		case Rejection::PortalRoll: return "portal-roll";
		case Rejection::CacheEmpty: return "cache-empty";
		case Rejection::Stale: return "stale";
		default: return "ok";
	}
}

constexpr int SCOUT_LIFETIME = 2500;
constexpr int SCOUT_STEP_MS = 48;
constexpr uint64 SCOUT_PASS_US = 450;

struct ScoutStats
{
	int counts[static_cast<int>( Rejection::Count )] = {};
	int ticks = 0;
	uint64 totalUs = 0;
	uint64 peakUs = 0;

	void Record( Rejection reason )
	{
		++counts[static_cast<int>( reason )];
	}

	void Timed( uint64 cost )
	{
		++ticks;
		totalUs += cost;
		peakUs = Max( peakUs, cost );
	}

	idStr Describe() const
	{
		idStr summary;
		for( int i = 0; i < ARRAY_COUNT( counts ); ++i )
		{
			if( counts[i] ) summary += va( " %s=%d", ReasonName( static_cast<Rejection>( i ) ), counts[i] );
		}
		return summary;
	}

	void Report( const char* kind )
	{
		if( !ticks ) return;
		Log( "scout scan kind=%s ticks=%d total_us=%llu peak_us=%llu%s", kind, ticks,
			static_cast<unsigned long long>( totalUs ), static_cast<unsigned long long>( peakUs ), Describe().c_str() );
		*this = ScoutStats();
	}
};

bool ScoutFresh( int at )
{
	return at >= 0 && gameLocal.time >= at && gameLocal.time - at <= SCOUT_LIFETIME;
}

#include "approach.inl"

idEntity* MakeWaypoint( const Placement& placement, const idVec3& spot )
{
	idVec3 navStart;
	const int area = WalkArea( placement, spot, navStart );
	if( area <= 0 )
	{
		return NULL;
	}
	aasPath_t path;
	if( !placement.aas->WalkPathToGoal( path, area, navStart, placement.playerArea, placement.playerNav, WALK_TRAVEL ) )
	{
		return NULL;
	}
	idVec3 offset = path.moveGoal - spot;
	const float distance = offset.Normalize();
	if( distance < 72.0f )
	{
		return NULL;
	}
	idVec3 point;
	if( !OnFloor( placement, spot + offset * Min( distance, 144.0f ), 20.0f, 24.0f, point ) ||
			!ClearOfHazards( placement, point ) ||
			( InView( placement, placement.eye, point ) && !BehindStaticCover( placement, placement.eye, point ) ) ||
			( point - placement.origin ).LengthSqr() < Square( MIN_SPAWN_DISTANCE - 72.0f ) )
	{
		return NULL;
	}
	idVec3 navEnd, walkEnd;
	int walkArea;
	const int goal = WalkArea( placement, point, navEnd );
	if( goal <= 0 || !placement.aas->WalkPathValid( area, navStart, goal, navEnd, WALK_TRAVEL, walkEnd, walkArea ) ||
			!RouteSegmentClear( placement, navStart, navEnd ) )
	{
		return NULL;
	}
	idDict args;
	args.Set( "classname", "path_corner" );
	args.SetVector( "origin", point );
	idEntity* node = NULL;
	gameLocal.SpawnEntityDef( args, &node );
	return node;
}
}

const char* PlacementReason()
{
	return ReasonName( placementRejection );
}

bool CanSummon( const char* monsterDef )
{
	// Only these actors use the stock long-portal sequence in this roster.
	if( !monsterDef || ( idStr::Icmp( monsterDef, "monster_demon_imp" ) &&
			idStr::Icmp( monsterDef, "monster_demon_wraith" ) &&
			idStr::Icmp( monsterDef, "monster_demon_revenant" ) &&
			idStr::Icmp( monsterDef, "monster_zombie_commando" ) &&
			idStr::Icmp( monsterDef, "monster_demon_pinky" ) ) )
	{
		return false;
	}
	const idDict* def = gameLocal.FindEntityDefDict( monsterDef, false );
	return def && *def->GetString( "fx_teleport3" );
}

bool FindSpot( idPlayer* player, const char* monsterDef, unsigned seed, bool ambush, idVec3& spot, bool portal = false, bool exterior = false, int windowMs = 0 )
{
	Placement placement;
	placement.exterior = exterior;
	if( !InitPlacement( player, monsterDef, placement ) )
	{
		return false;
	}

	if( portal && !CanSummon( monsterDef ) )
	{
		placementRejection = Rejection::Portal;
		return false;
	}
	if( !portal )
	{
		ProjectEyes( placement );
	}
	const float radii[] = { 208.0f, 280.0f, 364.0f, 472.0f, 600.0f, 736.0f };
	const float offsets[] = { 0, 30, -30, 60, -60, 90, -90, 120, -120, 150, -150, 180 };
	const float phase = ( float( seed & 255u ) / 255.0f - 0.5f ) * 28.0f;
	const float yaw = placement.heading.ToYaw();
	const float lead = idMath::ClampFloat( 270.0f, 620.0f, placement.speed * 2.0f );
	const idVec3 intercept = placement.origin + placement.heading * lead;
	const bool preferAhead = placement.fast || ambush;
	constexpr int MAX_ROUTE_CHECKS = 10;
	int routeChecks = 0;
	Rejection rejection = Rejection::Floor;
	bool found = false;
	bool bestCovered = false;
	float best = 0.0f;
	for( unsigned r = 0; r < ARRAY_COUNT( radii ) && routeChecks < MAX_ROUTE_CHECKS; ++r )
	{
		const float radius = radii[( r + ( seed >> 8 ) % ARRAY_COUNT( radii ) ) % ARRAY_COUNT( radii )];
		for( const float offset : offsets )
		{
			if( routeChecks >= MAX_ROUTE_CHECKS ) break;
			float sine, cosine;
			idMath::SinCos( DEG2RAD( yaw + offset + phase ), sine, cosine );
			const idVec3 direction( cosine, sine, 0.0f );
			const float ahead = direction * placement.heading;
			if( portal && placement.fast && radius * ahead < placement.speed * 0.2f )
			{
				continue;
			}

			idVec3 point, nav;
			int area;
			const idVec3 sample = placement.origin + direction * radius;
			if( placement.flying )
			{
				point = sample + UP * ( 56.0f + ( ( r + seed ) & 1u ) * 32.0f );
			}
			else if( !OnFloor( placement, sample, 48.0f, 88.0f, point ) )
			{
				continue;
			}
			bool covered;
			const Rejection reason = CheckPosition( placement, point, area, nav, portal, covered );
			if( reason != Rejection::None )
			{
				// Report the furthest stage reached by any candidate.
				if( reason > rejection )
				{
					rejection = reason;
				}
				continue;
			}
			const float score = preferAhead ? 2.0f * ahead - ( point - intercept ).Length() * 0.002f : 0.0f;
			// A screened approach takes precedence over an open peripheral fallback.
			if( found && ( ( bestCovered && !covered ) ||
					( bestCovered == covered && ( score <= best || !preferAhead ) ) ) )
			{
				continue;
			}
			float length;
			if( HasShortRoute( placement, area, nav, length ) )
			{
				// Charge travel and the stock long portal before admitting a
				// time-limited encounter. Keep four seconds of useful contact.
				const int arrival = int( length * 1000 / 160 ) + ( portal ? 4000 : 0 );
				if( windowMs && windowMs - arrival < 4000 )
				{
					rejection = Rejection::Arrival;
					++routeChecks;
					continue;
				}
				const float routeScore = score - length * 0.001f;
				if( !found || ( covered && !bestCovered ) || routeScore > best )
				{
					spot = point;
					best = routeScore;
					found = true;
					bestCovered = covered;
				}
				if( !preferAhead && ( portal || covered ) )
				{
					break;
				}
			}
			rejection = placement.flying ? Rejection::AirRoute : Rejection::Route;
			if( ++routeChecks == MAX_ROUTE_CHECKS )
			{
				break;
			}
		}
		if( found && !preferAhead && ( portal || bestCovered ) )
		{
			break;
		}
	}
	placementRejection = found ? Rejection::None : rejection;
	return found;
}

idAI* Spawn( idPlayer* player, const char* monsterDef, const idVec3& spot, bool summon, bool wander, bool approach = false, bool exterior = false )
{
	Placement placement;
	placement.exterior = exterior;
	if( !InitPlacement( player, monsterDef, placement ) )
	{
		return NULL;
	}
	idVec3 confirmed = spot;
	if( !placement.flying &&
			( !OnFloor( placement, spot, 4.0f, 8.0f, confirmed ) || ( confirmed - spot ).LengthSqr() > Square( 2.0f ) ) )
	{
		placementRejection = Rejection::Floor;
		return NULL;
	}
	int area;
	idVec3 nav;
	if( !summon )
	{
		ProjectEyes( placement );
	}
	bool covered;
	placementRejection = CheckPosition( placement, confirmed, area, nav, summon, covered );
	if( placementRejection == Rejection::None && approach && !covered ) placementRejection = Rejection::Exposed;
	if( placementRejection != Rejection::None )
	{
		return NULL;
	}
	float length;
	if( !HasShortRoute( placement, area, nav, length ) )
	{
		placementRejection = placement.flying ? Rejection::AirRoute : Rejection::Route;
		return NULL;
	}
	if( summon && !CanSummon( monsterDef ) )
	{
		placementRejection = Rejection::Portal;
		return NULL;
	}

	idDict args;
	args.Set( "classname", monsterDef );
	args.SetVector( "origin", confirmed );
	args.SetFloat( "angle", ( placement.origin - confirmed ).ToYaw() );
	args.SetBool( "director_owned", true );
	// The stock monster script plays the long portal and teleport animation.
	args.SetInt( "teleport", summon ? 3 : 0 );
	idEntity* node = NULL;
	if( !summon && ( wander || ( approach && !placement.fast ) ) && !placement.flying )
	{
		node = MakeWaypoint( placement, confirmed );
		if( node )
		{
			args.Set( "target", node->GetName() );
			args.SetFloat( "angle", ( node->GetPhysics()->GetOrigin() - confirmed ).ToYaw() );
		}
	}
	idEntity* ent = NULL;
	if( !gameLocal.SpawnEntityDef( args, &ent ) || !ent )
	{
		placementRejection = Rejection::Spawn;
		if( node )
		{
			node->PostEventMS( &EV_Remove, 0 );
		}
		return NULL;
	}
	if( !summon && !idStr::Icmp( monsterDef, "monster_demon_maggot" ) )
	{
		idVec3 offset = confirmed - placement.eye;
		offset.z = 0.0f;
		if( offset * placement.viewHeading < -0.25f * offset.Length() )
		{
			PlayMaggotArrivalCue( *player, ent->GetPhysics()->GetOrigin() + UP * ( placement.hull[1].z * 0.55f ) );
		}
	}
	// A sprinting player can clear the room before a waiting actor wakes.
	// Use stock activation for an interception. Keep private patrols independent.
	if( summon || ( placement.fast && !wander ) )
	{
		ent->ProcessEvent( &EV_Activate, player );
	}
	return static_cast<idAI*>( ent );
}
}
