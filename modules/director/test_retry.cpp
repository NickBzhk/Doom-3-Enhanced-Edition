// SPDX-License-Identifier: GPL-3.0-or-later
#include "retry.h"
#include "campaign.h"

#include <cassert>
#include <limits>

namespace
{
using namespace director::retry;

static_assert( director::CurrentPilot( director::PilotVersion, 2, 18 ) );
static_assert( director::CurrentPilot( director::PilotVersion, 1, 18 ) );
static_assert( !director::CurrentPilot( director::PilotVersion, 0, 18 ) );
static_assert( !director::CurrentPilot( 7, 2, 18 ) );
static_assert( !director::CurrentPilot( director::PilotVersion, 2, 0 ) );
static_assert( director::CanImportDelta( 7, 2, 18, 123 ) );
static_assert( !director::CanImportDelta( 6, 2, 18, 123 ) );
static_assert( !director::CanImportDelta( 7, 2, 17, 123 ) );
static_assert( !director::CanImportDelta( 7, 1, 18, 123 ) );
static_assert( !director::CanImportDelta( 7, 2, 18, 0 ) );

constexpr Key Run{ 123, 10 };
constexpr Point Obstacle{ 100, 200, 20 };
constexpr Point NearbyObstacle{ 300, 200, 20 };
constexpr Point Beyond{ 500, 200, 20 };
constexpr std::uint32_t WallTime = 1000;

void TestObservedDeath()
{
	Attempt attempt;
	assert( !attempt.ObserveLife( false ) ); // A dead checkpoint.
	assert( !attempt.ObserveLife( true ) );
	assert( attempt.ObserveLife( false ) );
	assert( !attempt.ObserveLife( false ) ); // Later frames or ragdoll damage.

	Memory memory;
	memory.RecordDeath( Run, Obstacle, WallTime );
	attempt = {};
	assert( !attempt.ObserveLife( true ) ); // Voluntary reload.
	assert( !memory.Relief( Run, Obstacle, WallTime ) );
	assert( attempt.ObserveLife( false ) );
	assert( memory.RecordDeath( Run, NearbyObstacle, WallTime + 60 ) == 2 );
	assert( memory.Relief( Run, Obstacle, WallTime + 60 ) );
}

void TestScopeAndExpiry()
{
	Memory memory;
	assert( memory.RecordDeath( Run, Obstacle, WallTime ) == 1 );
	assert( memory.RecordDeath( Run, Obstacle, WallTime + 1 ) == 2 );
	assert( memory.RecordDeath( Run, Obstacle, WallTime + 2 ) == 3 );
	assert( memory.RecordDeath( Run, Obstacle, WallTime + 3 ) == MaxDeaths );
	constexpr auto now = WallTime + 3;
	assert( memory.Relief( Run, NearbyObstacle, now ) );
	assert( !memory.Relief( { 124, 10 }, NearbyObstacle, now ) );
	assert( !memory.Relief( { 123, 11 }, NearbyObstacle, now ) );
	assert( !memory.Relief( Run, Beyond, now ) );
	assert( !memory.Relief( Run, { Obstacle.x, Obstacle.y, Obstacle.z + 97 }, now ) );
	assert( !memory.Relief( Run, NearbyObstacle, now - 1 ) ); // Real clock moved backward.
	assert( memory.Relief( Run, NearbyObstacle, now + ExpirySeconds - 1 ) );
	assert( !memory.Relief( Run, NearbyObstacle, now + ExpirySeconds ) );
	assert( memory.RecordDeath( Run, NearbyObstacle, now + ExpirySeconds ) == 1 );
	assert( memory.RecordDeath( { 0, 10 }, Obstacle, now ) == 0 );
	assert( memory.RecordDeath( Run, { std::numeric_limits<float>::infinity(), 0, 0 }, now ) == 0 );
}

void TestOverlappingLocations()
{
	Memory memory;
	memory.RecordDeath( Run, Obstacle, WallTime );
	memory.RecordDeath( Run, Obstacle, WallTime );
	memory.RecordDeath( Run, Beyond, WallTime );
	assert( memory.Relief( Run, { 330, 200, 20 }, WallTime ) );
	assert( !memory.Relief( Run, Beyond, WallTime ) );
}

void TestBoundedHistory()
{
	Memory memory;
	for( int i = 0; i < Capacity; ++i )
	{
		const Key key{ Run.run, static_cast<unsigned int>( i ) };
		assert( memory.RecordDeath( key, Obstacle, WallTime + i ) == 1 );
	}
	assert( memory.RecordDeath( { Run.run, Capacity }, Obstacle, WallTime + Capacity ) == 1 );
	assert( memory.Nearby( { Run.run, 0 }, Obstacle, WallTime + Capacity ) < 0 );
	assert( memory.Nearby( { Run.run, 1 }, Obstacle, WallTime + Capacity ) >= 0 );
}

void TestRecovery()
{
	Memory memory;
	memory.RecordDeath( Run, Obstacle, WallTime );
	memory.RecordDeath( Run, NearbyObstacle, WallTime );
	Attempt attempt;
	assert( !attempt.ObserveLife( true ) );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 500, true ) == -1 ); // No approach yet.
	assert( attempt.Advance( memory, Run, NearbyObstacle, WallTime, 750, true ) == -1 );
	assert( attempt.Advance( memory, Run, NearbyObstacle, WallTime, 16000, true ) == -1 ); // Still near.
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 16500, true ) == -1 );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 23000, false ) == -1 ); // Combat broke the quiet.
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 24000, true ) == -1 );

	attempt = {}; // Voluntary reload loses partial recovery.
	assert( !attempt.ObserveLife( true ) );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 40000, true ) == -1 );
	assert( memory.Relief( Run, Obstacle, WallTime ) );
	assert( attempt.Advance( memory, Run, NearbyObstacle, WallTime, 40250, true ) == -1 );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 40500, true ) == -1 );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 40500 + ClearTimeMs - 1, true ) == -1 );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 40500 + ClearTimeMs, true ) == 1 );
	assert( !memory.Relief( Run, Obstacle, WallTime ) );
	assert( attempt.Advance( memory, Run, Beyond, WallTime, 40500 + ClearTimeMs * 2, true ) == -1 );
}
}

int main()
{
	TestObservedDeath();
	TestScopeAndExpiry();
	TestOverlappingLocations();
	TestBoundedHistory();
	TestRecovery();
}
