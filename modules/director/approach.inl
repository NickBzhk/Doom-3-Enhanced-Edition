// SPDX-License-Identifier: GPL-3.0-or-later
// Render areas supply opportunities. Collision and AAS decide whether they are usable.
#include "approach.h"

constexpr float APPROACH_OFFSETS[] = { 112.0f, -112.0f, 0.0f, 192.0f, -192.0f, 64.0f, -64.0f };
constexpr int SCOUT_APPROACH_OFFSETS = 5;
constexpr uint64 FRESH_APPROACH_US = 1500;
constexpr int FRESH_APPROACH_PROBES = 24;
struct ApproachOpportunity
{
	idVec3 point = vec3_origin;
	int at = -1;
	int area = -1;
	int mid = -1;
	int end = -1;
	int first = 0;
	int second = -1;
	qhandle_t firstHandle = 0;
	qhandle_t secondHandle = 0;
};

struct ApproachScout
{
	int area = -1;
	int first = 0;
	int second = -1;
	int offset = 0;
	ApproachOpportunity cache[6];
	ScoutStats stats;
};

ApproachScout approachScout;

bool OpenExit( const exitPortal_t& exit, int area, int avoid )
{
	return exit.w && !exit.blockingBits && exit.areas[0] == area &&
		exit.areas[1] >= 0 && exit.areas[1] < gameRenderWorld->NumAreas() &&
		exit.areas[1] != area && exit.areas[1] != avoid;
}

bool ForwardExit( const Placement& placement, const exitPortal_t& exit )
{
	idVec3 offset = exit.w->GetCenter() - placement.eye;
	offset.z = 0.0f;
	return ForwardApproachExit( offset * placement.heading, offset.Length() );
}

float PointApproachRank( const Placement& placement, const idVec3& point, float length )
{
	idVec3 offset = point - placement.origin;
	offset.z = 0.0f;
	const float eyeAdvance = placement.futureEyeCount ?
		Max( 0.0f, ( placement.futureEyes[placement.futureEyeCount - 1] - placement.eye ) * placement.heading ) : 0.0f;
	return ApproachRank( offset * placement.heading, offset.Length(), eyeAdvance, length );
}

Rejection CheckApproachPoint( const Placement& placement, const idVec3& expected, int area, bool probe, idVec3& point, float& length )
{
	if( ( expected - placement.origin ) * placement.heading < 96.0f ) return Rejection::Behind;
	if( !OnFloor( placement, expected, probe ? 36.0f : 4.0f, probe ? 100.0f : 8.0f, point ) ||
			( !probe && ( point - expected ).LengthSqr() > Square( 2.0f ) ) ||
			gameRenderWorld->PointInArea( point + UP * 36.0f ) != area )
		return Rejection::Floor;

	idVec3 nav;
	int navArea;
	bool covered;
	const Rejection reason = CheckPosition( placement, point, navArea, nav, false, covered );
	if( reason != Rejection::None ) return reason;
	if( !covered ) return Rejection::Exposed;
	return HasShortWalkRoute( placement, navArea, nav, length ) ? Rejection::None : Rejection::Route;
}

struct ApproachOpening
{
	idVec3 center;
	idVec3 across;
	int area;
};

bool ReadApproachOpening( const Placement& placement, const exitPortal_t& exit, ApproachOpening& opening )
{
	idBounds bounds;
	exit.w->GetBounds( bounds );
	opening.center = exit.w->GetCenter();
	opening.center.z = bounds[0].z + 36.0f;
	opening.area = exit.areas[1];
	float distance;
	exit.w->GetPlane( opening.across, distance );
	if( idMath::Fabs( opening.across.z ) > 0.2f || bounds[1].z - bounds[0].z < placement.hull[1].z ) return false;
	opening.across.z = 0;
	opening.across.Normalize();
	if( gameRenderWorld->PointInArea( opening.center + opening.across * 16 ) != opening.area ) opening.across = -opening.across;
	return gameRenderWorld->PointInArea( opening.center + opening.across * 16 ) == opening.area &&
		gameRenderWorld->PointInArea( opening.center - opening.across * 16 ) == exit.areas[0];
}

idVec3 ApproachSample( const ApproachOpening& opening, float offset )
{
	const idVec3 side( -opening.across.y, opening.across.x, 0 );
	return opening.center + opening.across * ( offset == 0 ? 168.0f : 96.0f ) + side * offset;
}

void RememberApproach( const ApproachOpportunity& candidate )
{
	ApproachOpportunity* oldest = &approachScout.cache[0];
	for( ApproachOpportunity& saved : approachScout.cache )
	{
		if( saved.area == candidate.area && saved.first == candidate.first && saved.second == candidate.second )
		{
			saved = candidate;
			return;
		}
		if( saved.at < oldest->at ) oldest = &saved;
	}
	*oldest = candidate;
}

void NextApproachPortal()
{
	++approachScout.first;
	approachScout.second = -1;
	approachScout.offset = 0;
}

void ScoutApproachStep( const Placement& placement, int here )
{
	ApproachScout& scout = approachScout;
	if( here != scout.area )
	{
		scout.area = here;
		scout.first = 0;
		scout.second = -1;
		scout.offset = 0;
	}

	const int count = gameRenderWorld->NumPortalsInArea( here );
	if( !count ) return;
	if( scout.first >= count )
	{
		scout.first = 0;
		scout.second = -1;
		scout.offset = 0;
	}
	const exitPortal_t first = gameRenderWorld->GetPortal( here, scout.first );
	const bool open = OpenExit( first, here, -1 );
	if( !open || !ForwardExit( placement, first ) )
	{
		scout.stats.Record( open ? Rejection::Behind : Rejection::PortalClosed );
		NextApproachPortal();
		return;
	}
	ApproachOpportunity candidate;
	candidate.at = gameLocal.time;
	candidate.area = here;
	candidate.mid = candidate.end = first.areas[1];
	candidate.first = scout.first;
	candidate.firstHandle = first.portalHandle;
	exitPortal_t target = first;
	if( scout.second >= 0 )
	{
		if( scout.second >= gameRenderWorld->NumPortalsInArea( candidate.mid ) )
		{
			NextApproachPortal();
			return;
		}
		target = gameRenderWorld->GetPortal( candidate.mid, scout.second );
		if( !OpenExit( target, candidate.mid, here ) )
		{
			scout.stats.Record( Rejection::PortalClosed );
			++scout.second;
			return;
		}
		candidate.second = scout.second;
		candidate.secondHandle = target.portalHandle;
		candidate.end = target.areas[1];
	}

	ApproachOpening opening;
	float length;
	const Rejection reason = ReadApproachOpening( placement, target, opening ) ?
		CheckApproachPoint( placement, ApproachSample( opening, APPROACH_OFFSETS[scout.offset] ),
			opening.area, true, candidate.point, length ) : Rejection::Portal;
	scout.stats.Record( reason );
	if( reason == Rejection::None ) RememberApproach( candidate );
	if( ++scout.offset == SCOUT_APPROACH_OFFSETS || reason == Rejection::None || reason == Rejection::Portal )
	{
		++scout.second;
		scout.offset = 0;
	}
}

void ScoutApproaches( idPlayer* player )
{
	const uint64 started = Sys_Microseconds();
	Placement placement;
	if( InitPlacement( player, "monster_demon_imp", placement, true ) )
	{
		const int area = gameRenderWorld->PointInArea( placement.eye );
		if( area >= 0 )
		{
			ProjectEyes( placement );
			for( int i = 0; i < 3; ++i )
			{
				ScoutApproachStep( placement, area );
				if( Sys_Microseconds() - started >= SCOUT_PASS_US ) break;
			}
		}
	}
	else approachScout.stats.Record( placementRejection );
	approachScout.stats.Timed( Sys_Microseconds() - started );
}

bool CurrentApproachExit( int area, int index, int to, qhandle_t handle, int avoid, exitPortal_t& exit )
{
	if( index < 0 || index >= gameRenderWorld->NumPortalsInArea( area ) ) return false;
	exit = gameRenderWorld->GetPortal( area, index );
	return OpenExit( exit, area, avoid ) && exit.portalHandle == handle && exit.areas[1] == to;
}

struct ApproachChoice
{
	idVec3 point = vec3_origin;
	float score = 0.0f;
	float length = 0.0f;
	int depth = 0;

	void Consider( const Placement& placement, const idVec3& candidate, float travel, int candidateDepth )
	{
		const float rank = PointApproachRank( placement, candidate, travel );
		if( depth && rank <= score ) return;
		point = candidate;
		score = rank;
		length = travel;
		depth = candidateDepth;
	}
};

ApproachChoice CachedApproach( const Placement& placement, int here, unsigned seed, uint64 started )
{
	ApproachChoice best;
	int oldest = -1;
	int probes = 0;
	Rejection last = Rejection::CacheEmpty;
	const unsigned start = seed % ARRAY_COUNT( approachScout.cache );
	for( unsigned i = 0; i < ARRAY_COUNT( approachScout.cache ); ++i )
	{
		const ApproachOpportunity& saved = approachScout.cache[( start + i ) % ARRAY_COUNT( approachScout.cache )];
		const bool passedFirst = here == saved.mid && saved.second >= 0;
		if( !passedFirst && here != saved.area ) continue;
		if( !ScoutFresh( saved.at ) )
		{
			last = Rejection::Stale;
			continue;
		}
		const int depth = !passedFirst && saved.second >= 0 ? 2 : 1;
		const int age = gameLocal.time - saved.at;
		oldest = Max( oldest, age );
		exitPortal_t first, second;
		const bool open = passedFirst ?
			CurrentApproachExit( here, saved.second, saved.end, saved.secondHandle, saved.area, first ) :
			CurrentApproachExit( here, saved.first, saved.mid, saved.firstHandle, -1, first ) &&
			( depth == 1 || CurrentApproachExit( saved.mid, saved.second, saved.end, saved.secondHandle, here, second ) );
		if( !open ) last = Rejection::PortalClosed;
		else if( !ForwardExit( placement, first ) ) last = Rejection::Behind;
		else
		{
			idVec3 point;
			float length;
			last = CheckApproachPoint( placement, saved.point, saved.end, false, point, length );
			++probes;
			if( last == Rejection::None ) best.Consider( placement, point, length, depth );
		}
		const uint64 elapsed = Sys_Microseconds() - started;
		Log( "scout use kind=approach age_ms=%d depth=%d reason=%s cost_us=%llu", age, depth, ReasonName( last ),
			static_cast<unsigned long long>( elapsed ) );
		if( probes >= 3 || elapsed >= FRESH_APPROACH_US ) break;
	}
	if( !best.depth )
		Log( "scout miss kind=approach age_ms=%d reason=%s cost_us=%llu", oldest, ReasonName( last ),
			static_cast<unsigned long long>( Sys_Microseconds() - started ) );
	return best;
}

struct ApproachLane
{
	ApproachOpening opening;
	qhandle_t handle;
	float rank;
	int depth;
};

// Keep only the best few lanes so that samples can alternate among them.
template<int Capacity>
void QueueApproachLane( idStaticList<ApproachLane, Capacity>& lanes, const ApproachLane& lane )
{
	for( int j = 0; j < lanes.Num(); ++j )
	{
		if( lanes[j].handle == lane.handle && lanes[j].opening.area == lane.opening.area ) return;
	}
	int i = lanes.Num();
	while( i > 0 && lane.rank > lanes[i - 1].rank ) --i;
	if( i == Capacity ) return;
	if( lanes.Num() < Capacity ) lanes.SetNum( lanes.Num() + 1 );
	for( int j = lanes.Num() - 1; j > i; --j ) lanes[j] = lanes[j - 1];
	lanes[i] = lane;
}

template<int Capacity>
void FindApproachLanes( const Placement& placement, int area, int avoid, int depth, unsigned seed, int limit,
	idStaticList<ApproachLane, Capacity>& lanes, ScoutStats& stats )
{
	const int count = gameRenderWorld->NumPortalsInArea( area );
	if( !count ) return;
	const int start = seed % count;
	for( int i = 0; i < Min( count, limit ); ++i )
	{
		const exitPortal_t exit = gameRenderWorld->GetPortal( area, ( start + i ) % count );
		if( exit.areas[1] == avoid ) continue;
		if( !OpenExit( exit, area, avoid ) )
		{
			stats.Record( Rejection::PortalClosed );
			continue;
		}
		if( ( depth == 1 && !ForwardExit( placement, exit ) ) ||
				( exit.w->GetCenter() - placement.eye ).LengthSqr() > Square( MAX_SPAWN_DISTANCE ) )
		{
			stats.Record( Rejection::Behind );
			continue;
		}
		ApproachOpening opening;
		if( !ReadApproachOpening( placement, exit, opening ) )
		{
			stats.Record( Rejection::Portal );
			continue;
		}
		QueueApproachLane( lanes, { opening, exit.portalHandle, PointApproachRank( placement, ApproachSample( opening, 0 ), 0 ), depth } );
	}
}

ApproachChoice FreshApproach( const Placement& placement, int here, unsigned seed, uint64 started )
{
	ScoutStats stats;
	idStaticList<ApproachLane, 4> entrances;
	idStaticList<ApproachLane, 8> lanes;
	FindApproachLanes( placement, here, -1, 1, seed, 24, entrances, stats );
	for( int i = 0; i < entrances.Num(); ++i )
	{
		const ApproachLane& lane = entrances[i];
		QueueApproachLane( lanes, lane );
		if( Sys_Microseconds() - started < FRESH_APPROACH_US )
			FindApproachLanes( placement, lane.opening.area, here, 2, seed, 12, lanes, stats );
	}

	ApproachChoice best;
	int probes = 0;
	for( const float offset : APPROACH_OFFSETS )
	{
		for( int i = 0; i < lanes.Num() && probes < FRESH_APPROACH_PROBES; ++i )
		{
			if( Sys_Microseconds() - started >= FRESH_APPROACH_US ) break;
			const ApproachLane& lane = lanes[i];
			idVec3 point;
			float length;
			const Rejection reason = CheckApproachPoint( placement, ApproachSample( lane.opening, offset ),
				lane.opening.area, true, point, length );
			++probes;
			stats.Record( reason );
			if( reason == Rejection::None ) best.Consider( placement, point, length, lane.depth );
		}
		if( probes >= FRESH_APPROACH_PROBES || Sys_Microseconds() - started >= FRESH_APPROACH_US ) break;
	}
	const uint64 elapsed = Sys_Microseconds() - started;
	Log( "scout fresh kind=approach lanes=%d probes=%d depth=%d speed=%.0f ahead=%.0f walk=%.0f cost_us=%llu%s",
		lanes.Num(), probes, best.depth, placement.speed,
		best.depth ? ( best.point - placement.origin ) * placement.heading : 0.0f, best.length,
		static_cast<unsigned long long>( elapsed ), stats.Describe().c_str() );
	return best;
}

static int FindApproach( idPlayer* player, const char* type, unsigned seed, idVec3& spot )
{
	Placement placement;
	if( !InitPlacement( player, type, placement ) || placement.flying ) return 0;
	const int here = gameRenderWorld->PointInArea( placement.eye );
	if( here < 0 ) return 0;
	ProjectEyes( placement );

	const uint64 started = Sys_Microseconds();
	ApproachChoice best = CachedApproach( placement, here, seed, started );
	if( !best.depth && Sys_Microseconds() - started < FRESH_APPROACH_US )
		best = FreshApproach( placement, here, seed, started );
	if( best.depth ) spot = best.point;
	return best.depth;
}
