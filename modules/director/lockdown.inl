// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside namespace director in Game_local.cpp.
#include "doors.h"

static bool Safe( idPlayer* player, int area );

constexpr float LOCKDOWN_RANGE = 360.0f;
constexpr float RETREAT_RANGE = 520.0f;
constexpr float REFUGE_ROUTE_RANGE = 320.0f;

// Screen authored epairs before inheritance. The engine checks each leaf again at use time.
static void MarkLockdownDoors( idMapFile* map, const idDict& refs )
{
	const char* keys[] = {
		"classname", "name", "origin", "model", "team", "skin", "rotation", "angle", "movedir",
		"lip", "speed", "time", "wait", "triggersize", "snd_open", "snd_close", "snd_opened",
		"snd_unlocked", "snd_locked", "s_shader", "s_mindistance", "s_maxdistance", "s_volume", "s_waitfortrigger"
	};
	int count = 0;
	for( int i = 0; i < map->GetNumEntities(); ++i )
	{
		const idDict& args = map->GetEntity( i )->epairs;
		const char* name = args.GetString( "name" );
		if( idStr::Icmp( args.GetString( "classname" ), "func_door" ) || refs.GetInt( name ) || Scripted( name ) )
		{
			continue;
		}
		bool plain = true;
		for( int k = 0; k < args.GetNumKeyVals() && plain; ++k )
		{
			const idStr& key = args.GetKeyVal( k )->GetKey();
			plain = false;
			for( const char* allowed : keys )
			{
				if( key == allowed )
				{
					plain = true;
					break;
				}
			}
		}
		idEntity* door = plain ? gameLocal.FindEntity( name ) : NULL;
		if( door && door->GetType() == &idDoor::Type )
		{
			door->spawnArgs.SetBool( "dir_plain_door", true );
			++count;
		}
	}
	Log( "lockdown doors screened=%d", count );
}

static bool LockdownEnabled()
{
	return Running() && gameRenderWorld && gameLocal.world->spawnArgs.GetInt( "dir_mode" ) == 2;
}

static idDoor* LockdownDoor( const char* name )
{
	idEntity* ent = name[0] ? gameLocal.FindEntity( name ) : NULL;
	return ent && ent->GetType() == &idDoor::Type ? static_cast<idDoor*>( ent ) : NULL;
}

static bool IndoorArea( int area )
{
	return area >= 0 && area < gameRenderWorld->NumAreas() &&
		( gameLocal.vacuumAreaNum < 0 || !gameRenderWorld->AreasAreConnected( gameLocal.vacuumAreaNum, area, PS_BLOCK_AIR ) );
}

static bool Doorway( int area, qhandle_t handle, exitPortal_t& portal )
{
	if( !handle || area < 0 || area >= gameRenderWorld->NumAreas() ) return false;
	for( int i = 0; i < gameRenderWorld->NumPortalsInArea( area ); ++i )
	{
		portal = gameRenderWorld->GetPortal( area, i );
		if( portal.portalHandle == handle )
		{
			return portal.w && portal.areas[0] == area && portal.areas[1] != area && IndoorArea( portal.areas[1] );
		}
	}
	return false;
}

static bool DoorFloor( const idVec3& point, int area, idPlayer* player, idVec3& feet )
{
	trace_t trace;
	if( !gameLocal.clip.TracePoint( trace, point + UP * 32.0f, point - UP * 64.0f,
			CONTENTS_SOLID | HAZARD_CONTENTS, player ) || trace.fraction == 0.0f ||
			( trace.c.contents & HAZARD_CONTENTS ) || trace.c.normal.z < 0.7f ||
			!IsWorldOrStaticFloor( trace.c.entityNum ) )
	{
		return false;
	}
	const int landed = gameRenderWorld->PointInArea( trace.endpos + UP * 40.0f );
	if( area >= 0 ? landed != area : !IndoorArea( landed ) ) return false;
	feet = trace.endpos;
	return true;
}

static bool DoorWalk( idAAS* aas, idVec3 start, idVec3 goal )
{
	const int from = aas->PointReachableAreaNum( start, NAV_SEARCH, AREA_REACHABLE_WALK );
	const int to = aas->PointReachableAreaNum( goal, NAV_SEARCH, AREA_REACHABLE_WALK );
	if( !from || !to || ( ( aas->AreaFlags( from ) | aas->AreaFlags( to ) ) &
			( AREA_LEDGE | AREA_LIQUID | AREA_CROUCH ) ) ) return false;
	const idVec3 floor = goal;
	aas->PushPointIntoAreaNum( from, start );
	aas->PushPointIntoAreaNum( to, goal );
	if( ( goal - floor ).LengthSqr() > Square( 16.0f ) ) return false;
	idVec3 reached;
	int area;
	return aas->WalkPathValid( from, start, to, goal, WALK_TRAVEL, reached, area );
}

// Keep the room search local even when open portals connect most of a level.
struct LockdownRooms
{
	int areas[8];
	int count = 0;
};

static LockdownRooms NearbyRooms( int start, const idVec3& origin, qhandle_t held = 0 )
{
	LockdownRooms rooms;
	rooms.areas[rooms.count++] = start;
	for( int visit = 0; visit < rooms.count && rooms.count < ARRAY_COUNT( rooms.areas ); ++visit )
	{
		const int area = rooms.areas[visit];
		for( int i = 0; i < gameRenderWorld->NumPortalsInArea( area ) && rooms.count < ARRAY_COUNT( rooms.areas ); ++i )
		{
			const exitPortal_t portal = gameRenderWorld->GetPortal( area, i );
			const int next = portal.areas[1];
			if( !portal.w || portal.portalHandle == held || ( portal.blockingBits & PS_BLOCK_VIEW ) ||
				( portal.w->GetCenter() - origin ).LengthSqr() > Square( RETREAT_RANGE ) || !IndoorArea( next ) ) continue;
			bool known = false;
			for( int j = 0; j < rooms.count; ++j ) known |= rooms.areas[j] == next;
			if( !known ) rooms.areas[rooms.count++] = next;
		}
	}
	return rooms;
}

static bool DoorLanding( idPlayer* player, const exitPortal_t& portal, idVec3& near, idVec3* far = NULL )
{
	idVec3 normal;
	float planeDistance;
	portal.w->GetPlane( normal, planeDistance );
	if( idMath::Fabs( normal.z ) > 0.15f ) return false;
	normal.z = 0.0f;
	normal.Normalize();
	idBounds aperture;
	portal.w->GetBounds( aperture );
	idVec3 center = portal.w->GetCenter();
	center.z = aperture[0].z + 32.0f;
	for( float offset : { 48.0f, -48.0f, 32.0f, -32.0f, 64.0f, -64.0f } )
	{
		if( DoorFloor( center + normal * offset, portal.areas[0], player, near ) &&
			( !far || DoorFloor( center - normal * offset, portal.areas[1], player, *far ) ) ) return true;
	}
	return false;
}

static const idBounds LOCKDOWN_TORSO( idVec3( -15, -15, 20 ), idVec3( 15, 15, 70 ) );

static bool RetreatSegment( idPlayer* player, const idVec3& start, const idVec3& end )
{
	trace_t trace;
	const int mask = CONTENTS_SOLID | CONTENTS_PLAYERCLIP | HAZARD_CONTENTS;
	if( gameLocal.clip.TraceBounds( trace, start, end, LOCKDOWN_TORSO, mask, player ) ) return false;
	idBounds swept;
	swept.FromBoundsTranslation( LOCKDOWN_TORSO, start, mat3_identity, end - start );
	return ClearOfEntities( swept, false );
}

// Check the actual travel corridor as well as navigation so a linked render area
// beyond a locked mover, lift, or hazard cannot establish a retreat.
static bool RetreatWalk( idPlayer* player, idAAS* aas, const idVec3& start, const idVec3& end, float limit )
{
	if( ( start - end ).LengthSqr() > Square( limit ) ) return false;
	if( DoorWalk( aas, start, end ) && RetreatSegment( player, start, end ) ) return true;

	const int goal = aas->PointReachableAreaNum( end, NAV_SEARCH, AREA_REACHABLE_WALK );
	int area = aas->PointReachableAreaNum( start, NAV_SEARCH, AREA_REACHABLE_WALK );
	idVec3 from = start;
	float length = 0.0f;
	for( int i = 0; i < 10 && area > 0 && goal > 0 && area != goal; ++i )
	{
		int time;
		idReachability* reach = NULL;
		if( !aas->RouteToGoalArea( area, from, goal, WALK_TRAVEL, time, &reach ) || !reach ||
			reach->travelType != TFL_WALK || reach->toAreaNum == area ||
			( aas->AreaFlags( reach->toAreaNum ) & ( AREA_LEDGE | AREA_LIQUID | AREA_CROUCH ) ) ) return false;
		length += ( from - reach->start ).Length() + ( reach->start - reach->end ).Length();
		if( length > limit || !RetreatSegment( player, from, reach->start ) ||
			!RetreatSegment( player, reach->start, reach->end ) ) return false;
		from = reach->end;
		area = reach->toAreaNum;
	}
	return area == goal && goal > 0 && length + ( from - end ).Length() <= limit &&
		DoorWalk( aas, from, end ) && RetreatSegment( player, from, end );
}

static bool RetreatExit( idPlayer* player, idAAS* aas, const exitPortal_t& portal,
	const idVec3& heldCenter, bool ordinaryDoor )
{
	if( ( portal.blockingBits & PS_BLOCK_VIEW ) && !ordinaryDoor ) return false;
	idVec3 near, far;
	if( !DoorLanding( player, portal, near, &far ) ||
		( far - heldCenter ).LengthSqr() < Square( 112.0f ) || !DoorWalk( aas, near, far ) ||
		!RetreatWalk( player, aas, player->GetPhysics()->GetOrigin(), near, RETREAT_RANGE ) ) return false;
	trace_t trace;
	if( gameLocal.clip.TraceBounds( trace, far, far, LOCKDOWN_TORSO, MASK_PLAYERSOLID | HAZARD_CONTENTS, player ) ) return false;
	// Only an explicitly screened door may obstruct its own crossing.
	return ( portal.blockingBits & PS_BLOCK_VIEW ) ? ordinaryDoor : RetreatSegment( player, near, far );
}

static qhandle_t FindRetreat( idPlayer* player, idAAS* aas, int area, const exitPortal_t& held, const char*& alternateName )
{
	const idVec3 origin = player->GetPhysics()->GetOrigin();
	const idVec3 heldCenter = held.w->GetCenter();
	const LockdownRooms rooms = NearbyRooms( area, origin, held.portalHandle );
	for( int i = 0; i < rooms.count; ++i )
	{
		const int room = rooms.areas[i];
		for( int j = 0; j < gameRenderWorld->NumPortalsInArea( room ); ++j )
		{
			const exitPortal_t portal = gameRenderWorld->GetPortal( room, j );
			if( portal.w && portal.portalHandle != held.portalHandle && IndoorArea( portal.areas[1] ) &&
				( portal.w->GetCenter() - origin ).LengthSqr() <= Square( RETREAT_RANGE ) &&
				RetreatExit( player, aas, portal, heldCenter, false ) ) return portal.portalHandle;
		}
	}
	for( idEntity* ent = gameLocal.spawnedEntities.Next(); ent; ent = ent->spawnNode.Next() )
	{
		if( ent->GetType() != &idDoor::Type || !ent->spawnArgs.GetBool( "dir_plain_door" ) ||
			( ent->GetPhysics()->GetAbsBounds().GetCenter() - origin ).LengthSqr() > Square( RETREAT_RANGE ) ) continue;
		const qhandle_t handle = static_cast<idDoor*>( ent )->DirectorDoorPortal( false );
		if( !handle || handle == held.portalHandle ) continue;
		for( int i = 0; i < rooms.count; ++i )
		{
			exitPortal_t portal;
			if( Doorway( rooms.areas[i], handle, portal ) && RetreatExit( player, aas, portal, heldCenter, true ) )
			{
				alternateName = ent->GetName();
				return handle;
			}
		}
	}
	return 0;
}

static bool RefugeSpace( idPlayer* player, const LockdownRooms& rooms, const idLocationEntity* location, const idVec3& floor )
{
	const idVec3 center = floor + UP * 40.0f;
	const int area = gameRenderWorld->PointInArea( center );
	bool connected = false;
	for( int i = 0; i < rooms.count; ++i ) connected |= rooms.areas[i] == area;
	if( !connected || gameLocal.LocationForPoint( center ) != location ) return false;

	const float radius = pm_bboxwidth.GetFloat() * 0.5f;
	const idBounds standing( idVec3( -radius, -radius, 1.0f ), idVec3( radius, radius, pm_normalheight.GetFloat() ) );
	trace_t trace;
	return !gameLocal.clip.TraceBounds( trace, floor, floor, standing, MASK_PLAYERSOLID | HAZARD_CONTENTS, player );
}

static bool RetreatLane( idPlayer* player, idAAS* aas, const LockdownRooms& rooms, const idVec3& blocked, idVec3& refuge )
{
	const idVec3 start = player->GetPhysics()->GetOrigin();
	idVec3 away = start - blocked;
	away.z = 0;
	if( away.Normalize() < 1.0f ) return false;
	const idVec3 side( -away.y, away.x, 0.0f );
	const idLocationEntity* location = gameLocal.LocationForPoint( player->GetEyePosition() );
	const idVec3 directions[] = {
		away, away + side * 0.65f, away - side * 0.65f,
		away + side * 1.25f, away - side * 1.25f, side, -side
	};
	for( float distance : { 176.0f, 112.0f, REFUGE_MIN_TRAVEL } )
	{
		for( idVec3 dir : directions )
		{
			dir.Normalize();
			const idVec3 sample = start + dir * distance;
			const idVec3 doorOffset( sample.x - blocked.x, sample.y - blocked.y, 0.0f );
			idVec3 floor;
			if( !RetreatRefugeSpacing( Square( distance ), doorOffset.LengthSqr() ) ||
				!DoorFloor( sample, -1, player, floor ) || idMath::Fabs( floor.z - start.z ) > 16.0f ||
				!RefugeSpace( player, rooms, location, floor ) ||
				!RetreatWalk( player, aas, start, floor, REFUGE_ROUTE_RANGE ) ) continue;
			refuge = floor;
			return true;
		}
	}
	return false;
}

static bool TryLockdown( idPlayer* player )
{
	if( !LockdownEnabled() || !player ) return false;
	idDict& state = gameLocal.world->spawnArgs;
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	idAAS* aas = gameLocal.GetAAS( "aas48" );
	if( !Safe( player, area ) || !player->AI_ONGROUND || !aas || !aas->GetSettings() ||
		state.FindKey( "dir_lock_door" ) || state.FindKey( "dir_ambush_actor" ) ) return false;

	const idVec3 origin = player->GetPhysics()->GetOrigin();
	const idLocationEntity* location = gameLocal.LocationForPoint( player->GetEyePosition() );
	const LockdownRooms rooms = NearbyRooms( area, origin );
	idDoor* selected = NULL;
	exitPortal_t blocked;
	idVec3 near, refuge;
	qhandle_t retreat = 0;
	const char* alternateName = "";
	float closest = LOCKDOWN_RANGE;
	int nearby = 0, plain = 0, stationary = 0, local = 0, inRange = 0, landed = 0, approach = 0;
	for( idEntity* ent = gameLocal.spawnedEntities.Next(); ent; ent = ent->spawnNode.Next() )
	{
		if( ent->GetType() != &idDoor::Type ||
			( ent->GetPhysics()->GetAbsBounds().GetCenter() - origin ).LengthSqr() > Square( LOCKDOWN_RANGE + 96.0f ) ) continue;
		++nearby;
		if( !ent->spawnArgs.GetBool( "dir_plain_door" ) ) continue;
		++plain;
		idDoor* door = static_cast<idDoor*>( ent );
		const qhandle_t handle = door->DirectorDoorPortal( true );
		if( !handle ) continue;
		++stationary;
		for( int i = 0; i < rooms.count; ++i )
		{
			exitPortal_t portal;
			if( !Doorway( rooms.areas[i], handle, portal ) || !( portal.blockingBits & PS_BLOCK_VIEW ) ) continue;
			++local;
			const idVec3 center = portal.w->GetCenter();
			const float distance = ( center - origin ).Length();
			if( distance >= closest || distance < 76.0f ) continue;
			++inRange;
			idVec3 landing;
			if( !DoorLanding( player, portal, landing ) ||
				( location && gameLocal.LocationForPoint( landing + UP * 40.0f ) != location ) ) continue;
			++landed;
			if( !RetreatWalk( player, aas, origin, landing, LOCKDOWN_RANGE ) ) continue;
			++approach;
			const char* nextAlternate = "";
			idVec3 nextRefuge = vec3_origin;
			const qhandle_t nextRetreat = FindRetreat( player, aas, area, portal, nextAlternate );
			if( !nextRetreat && !RetreatLane( player, aas, rooms, center, nextRefuge ) ) continue;
			selected = door;
			blocked = portal;
			near = landing;
			refuge = nextRefuge;
			closest = distance;
			retreat = nextRetreat;
			alternateName = nextAlternate;
		}
	}
	if( !selected )
	{
		const char* reason = approach ? "no_retreat" : landed ? "no_approach" : inRange ? "no_landing" :
			local ? "outside_range" : stationary ? "no_local_closed_portal" : "no_screened_door";
		Log( "lockdown skip reason=%s area=%d rooms=%d nearby=%d plain=%d screened=%d local=%d in_range=%d landing=%d approach=%d",
			reason, area, rooms.count, nearby, plain, stationary, local, inRange, landed, approach );
		return false;
	}
	state.Set( "dir_lock_door", selected->GetName() );
	state.SetInt( "dir_lock_start", gameLocal.time );
	state.SetInt( "dir_lock_until", gameLocal.time + LOCKDOWN_MS );
	state.SetInt( "dir_lock_area", blocked.areas[0] );
	state.SetInt( "dir_lock_portal", blocked.portalHandle );
	state.SetInt( "dir_lock_retreat", retreat );
	state.Set( "dir_lock_alternate", alternateName );
	state.Set( "dir_lock_location", location ? location->GetName() : "" );
	state.SetVector( "dir_lock_near", near );
	state.SetVector( "dir_lock_refuge", refuge );
	Log( "lockdown start door=%s area=%d player_area=%d retreat=%d refuge=%d refuge_distance=%.0f duration=%d", selected->GetName(),
		blocked.areas[0], area, retreat, !retreat, retreat ? 0.0f : ( refuge - origin ).Length(), LOCKDOWN_MS );
	return true;
}

static const char* LockdownInvalid( idPlayer* player, idDoor* door, idDict& state, bool checkRetreat )
{
	const int now = gameLocal.time;
	if( !LiveDoorHold( now - state.GetInt( "dir_lock_start", now ), state.GetInt( "dir_lock_until" ) - now ) )
		return "watchdog";
	if( !player || !door ) return "missing_player_or_door";
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	if( !Safe( player, area ) || player->health < 65 ||
		( player->lastDmgTime > 0 && gameLocal.time - player->lastDmgTime < 400 && player->usercmd.forwardmove < 0 ) )
		return "player_safety";

	const qhandle_t handle = state.GetInt( "dir_lock_portal" );
	const int doorArea = state.GetInt( "dir_lock_area", -1 );
	if( !handle || !IndoorArea( doorArea ) || door->DirectorDoorPortal( true ) != handle ||
		!( gameRenderWorld->GetPortalState( handle ) & PS_BLOCK_VIEW ) ) return "door_changed";
	const char* locationName = state.GetString( "dir_lock_location" );
	const idLocationEntity* location = gameLocal.LocationForPoint( player->GetEyePosition() );
	if( locationName[0] && ( !location || idStr::Icmp( locationName, location->GetName() ) ) ) return "left_location";
	const idVec3 origin = player->GetPhysics()->GetOrigin();
	const idVec3 near = state.GetVector( "dir_lock_near" );
	if( ( origin - near ).LengthSqr() > Square( RETREAT_RANGE ) ||
		!gameRenderWorld->AreasAreConnected( doorArea, area, PS_BLOCK_VIEW ) ) return "left_room";
	if( !checkRetreat ) return NULL;

	idAAS* aas = gameLocal.GetAAS( "aas48" );
	exitPortal_t blocked;
	if( !aas || !aas->GetSettings() || !Doorway( doorArea, handle, blocked ) ||
		!RetreatWalk( player, aas, origin, near, RETREAT_RANGE ) ) return "lost_room_route";
	const qhandle_t retreat = state.GetInt( "dir_lock_retreat" );
	const LockdownRooms rooms = NearbyRooms( area, origin, handle );
	idDoor* alternate = LockdownDoor( state.GetString( "dir_lock_alternate" ) );
	if( retreat )
	{
		const bool ordinaryDoor = alternate && alternate->DirectorDoorPortal( false ) == retreat;
		for( int i = 0; i < rooms.count; ++i )
		{
			exitPortal_t portal;
			if( Doorway( rooms.areas[i], retreat, portal ) && RetreatExit( player, aas, portal, blocked.w->GetCenter(), ordinaryDoor ) ) return NULL;
		}
	}
	else
	{
		const idVec3 refuge = state.GetVector( "dir_lock_refuge" );
		if( ( refuge - origin ).LengthSqr() <= Square( REFUGE_REACHED ) ) return "reached_refuge";
		idVec3 floor;
		if( DoorFloor( refuge, -1, player, floor ) && ( floor - refuge ).LengthSqr() <= Square( 2.0f ) &&
			RefugeSpace( player, rooms, location, floor ) &&
			RetreatWalk( player, aas, origin, floor, REFUGE_ROUTE_RANGE ) ) return NULL;
	}

	// A moving ordinary retreat door may be temporarily unscreened. A different
	// verified exit or fallback lane can still protect the player during its travel.
	const char* alternateName = "";
	idVec3 refuge = vec3_origin;
	const qhandle_t next = FindRetreat( player, aas, area, blocked, alternateName );
	if( !next && !RetreatLane( player, aas, rooms, blocked.w->GetCenter(), refuge ) ) return "retreat_lost";
	// Reaching a replacement refuge must release the hold too.
	state.SetInt( "dir_lock_retreat", next );
	state.Set( "dir_lock_alternate", alternateName );
	state.SetVector( "dir_lock_refuge", refuge );
	return NULL;
}

static void UpdateLockdown( idPlayer* player, bool keep )
{
	if( !gameLocal.world ) return;
	idDict& state = gameLocal.world->spawnArgs;
	const char* name = state.GetString( "dir_lock_door" );
	if( !name[0] ) return;
	const char* reason = !player ? "reset" : !keep ? "wave_or_pressure" : !LockdownEnabled() ? "disabled" :
		LockdownInvalid( player, LockdownDoor( name ), state, true );
	if( !reason ) return;
	Log( "lockdown end door=%s reason=%s held_ms=%d touched=%d", name, reason,
		gameLocal.time - state.GetInt( "dir_lock_start", gameLocal.time ), state.GetBool( "dir_lock_cued" ) );
	const char* keys[] = {
		"dir_lock_door", "dir_lock_start", "dir_lock_until", "dir_lock_area", "dir_lock_portal",
		"dir_lock_retreat", "dir_lock_alternate", "dir_lock_location", "dir_lock_near", "dir_lock_refuge", "dir_lock_cued"
	};
	for( const char* key : keys ) state.Delete( key );
}

// Only intercept the local player's automatic touch. Scripts, AI and mover state remain native.
bool BlockDoorTouch( idDoor* door, idEntity* other )
{
	if( !other || !LockdownEnabled() || other != gameLocal.GetLocalPlayer() ) return false;
	idDict& state = gameLocal.world->spawnArgs;
	if( idStr::Icmp( state.GetString( "dir_lock_door" ), door->GetName() ) ||
		LockdownInvalid( static_cast<idPlayer*>( other ), door, state, false ) ) return false;
	if( !state.GetBool( "dir_lock_cued" ) )
	{
		door->StartSound( "snd_locked", SND_CHANNEL_ANY, 0, false, NULL );
		state.SetBool( "dir_lock_cued", true );
		Log( "lockdown touch door=%s held_ms=%d", door->GetName(), gameLocal.time - state.GetInt( "dir_lock_start" ) );
	}
	return true;
}
