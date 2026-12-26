// SPDX-License-Identifier: GPL-3.0-or-later
#include "schedule.h"
#include "supply.h"
#include "pursuit.h"
#include <cstring>

#include <cassert>
#include <limits>

namespace
{

using namespace director;

Inputs HealthyTraversal()
{
	Inputs input;
	input.health = 0.90f;
	input.armor = 0.50f;
	input.usableAmmo = 0.80f;
	input.pooled = 0.28f;
	input.recentSpeed = 100.0f;
	input.baselineSpeed = 100.0f;
	input.originalWeight = 100.0f;
	input.wandererWeight = 3.0f;
	input.safe = true;
	input.cooldownReady = true;
	return input;
}

void AssertQuiet( const Inputs& input )
{
	assert( EventAllowed( Event::Quiet, input ) );
	assert( !EventAllowed( Event::BuildUp, input ) );
	assert( !EventAllowed( Event::Presence, input ) );
	assert( !EventAllowed( Event::Wanderer, input ) );
	assert( !EventAllowed( Event::Reinforcement, input ) );
	assert( Choose( input, 0.99f ) == Event::Quiet );
}

void TestPressureAndTempo()
{
	Inputs input = HealthyTraversal();
	const Estimate healthy = Assess( input );
	assert( healthy.tempo == Tempo::Traverse );

	input.exploring = true;
	input.recentSpeed = 50.0f;
	assert( Assess( input ).tempo == Tempo::Explore );
	assert( EventAllowed( Event::BuildUp, input ) );
	assert( EventAllowed( Event::Presence, input ) );
	assert( !EventAllowed( Event::Wanderer, input ) );
	assert( Choose( input, 0.0f ) == Event::Quiet );

	input.backtracking = true;
	assert( EventAllowed( Event::Wanderer, input ) );

	input.exploring = false;
	input.backtracking = false;
	input.recentSpeed = 120.0f;
	input.sprintFraction = 0.80f;
	const Estimate sprinting = Assess( input );
	assert( sprinting.tempo == Tempo::Rush );
	assert( sprinting.pressure > healthy.pressure );
	AssertQuiet( input );

	input.exploring = true;
	assert( EventAllowed( Event::Wanderer, input ) );
	input.retreating = true;
	assert( Assess( input ).pressure > sprinting.pressure );
	AssertQuiet( input );

	input = HealthyTraversal();
	input.recentKills = 2;
	assert( Assess( input ).pressure > healthy.pressure );
	input.recentCombat = 0.50f;
	input.recentDamage = 0.65f;
	assert( Assess( input ).pressure > 0.50f );
	AssertQuiet( input );

	input = HealthyTraversal();
	input.health = 0.30f;
	input.armor = 0.0f;
	input.usableAmmo = 0.15f;
	assert( Assess( input ).readiness < healthy.readiness );
	AssertQuiet( input );
	input = HealthyTraversal();
	input.usableAmmo = 0.0f;
	assert( EventAllowed( Event::BuildUp, input ) && !CanEscalate( input ) );
}

void TestRecoveryAndCancellation()
{
	Inputs input = HealthyTraversal();
	input.activeCombat = true;
	assert( Assess( input ).pressure < 1.0f );
	AssertQuiet( input );

	input.activeCombat = false;
	input.recentKills = 2;
	input.reinforcementAvailable = true;
	input.secondsSinceCombat = 9.99f;
	AssertQuiet( input );

	input.secondsSinceCombat = 10.0f;
	assert( !EventAllowed( Event::Reinforcement, input ) );
	input.recentDamage = 0.50f;
	AssertQuiet( input );
	input.recentDamage = 0;
	input.secondsSinceCombat = 12;
	input.reinforcementAvailable = false;
	input.recentKills = 0;
	const Event planned = Choose( input, 0.99f );
	assert( planned == Event::Wanderer );
	input.safe = false;
	assert( !EventAllowed( planned, input ) );
	AssertQuiet( input );
	input.safe = true;
	input.cooldownReady = false;
	AssertQuiet( input );

	input = HealthyTraversal();
	input.recentSpeed = 0.0f;
	input.secondsSinceCombat = 1000.0f;
	AssertQuiet( input );
}

void TestCombatBudget()
{
	Inputs input = HealthyTraversal();
	input.originalWeight = 50;
	input.addedWeight = 8.0f;
	assert( EventAllowed( Event::Presence, input ) );
	assert( EventAllowed( Event::Wanderer, input ) );
	input.addedWeight = 8.01f;
	assert( !EventAllowed( Event::Presence, input ) );
	assert( !EventAllowed( Event::Wanderer, input ) );
	assert( EventAllowed( Event::BuildUp, input ) );

	input.secondsSinceCombat = 12.0f;
	input.reinforcementAvailable = true;
	input.recentKills = 1;
	input.addedWeight = 5.0f;
	assert( detail::FitsBudget( input, 6 ) );
	input.addedWeight = 5.01f;
	assert( !detail::FitsBudget( input, 6 ) );

	input.addedWeight = 0.0f;
	input.originalWeight = 0.0f;
	assert( !EventAllowed( Event::Presence, input ) );
	assert( !EventAllowed( Event::Wanderer, input ) );
	assert( !EventAllowed( Event::Reinforcement, input ) );
	input.originalWeight = std::numeric_limits<float>::infinity();
	assert( !EventAllowed( Event::Reinforcement, input ) );
	input.originalWeight = 100.0f;
	input.wandererWeight = 0.0f;
	assert( !EventAllowed( Event::Presence, input ) );
	assert( !EventAllowed( Event::Wanderer, input ) );
}

void TestFastRun()
{
	assert( AmmoReadiness( 0, 0 ) == 0 );
	assert( AmmoReadiness( 2, 2 ) == 1 );
	assert( AmmoReadiness( 1, 4 ) < AmmoReadiness( 1, 2 ) );
	assert( AmmoReadiness( 1, 4 ) < 1 );

	Inputs in = HealthyTraversal();
	in.advancing = true;
	in.recentSpeed = in.baselineSpeed = 230;
	in.sprintFraction = 0.8f;
	assert( Assess( in ).tempo == Tempo::Rush );
	assert( RecoverySeconds( in ) == 10 );
	in.activeCombat = true;
	History history;
	history.Kill( 18000, false );
	history.Kill( 20000, false );
	history.Observe( in, 20000 );
	assert( in.quickKills == 2 && RecoverySeconds( in ) == 3 );
	Schedule plan;
	plan.random = 6417;
	assert( plan.Tick( 20000, in ) == Step::Plan );
	assert( plan.Wave() && plan.intent == Intent::Challenge && plan.Summon( in ) );
	assert( plan.Tick( 20250, in ) == Step::Attempt );
	assert( plan.Result( 20250, false ) == Step::Retry );
	assert( plan.Tick( 20500, in ) == Step::Wait );
	const Schedule saved = plan;
	for( int i = 1; i < 6; ++i )
	{
		const int now = 20250 + 500 * i;
		history.Observe( in, now );
		assert( plan.Tick( now, in ) == Step::Attempt );
		assert( plan.Result( now, false ) == ( i == 5 ? Step::Fallback : Step::Retry ) );
	}
	assert( plan.attempts == 0 && plan.pending == Event::Quiet );
	plan = saved;
	assert( plan.Tick( 22250, in ) == Step::Attempt );
	assert( plan.Result( 22250, true ) == Step::Continue );
	assert( plan.Tick( 23750, in ) == Step::Attempt );
	assert( plan.Result( 23750, true ) == Step::Continue );
	assert( plan.Tick( 25500, in ) == Step::Wait );
	plan = saved;
	in.retreating = true;
	assert( RecoverySeconds( in ) == 30 );
	assert( plan.Tick( 23750, in ) == Step::Cancel );
	in.retreating = false;
	in.recentDamage = 0.55f;
	assert( RecoverySeconds( in ) == 30 );
	AssertQuiet( in );
	in.recentDamage = 0;
	in.activeCombat = false;
	history.Observe( in, 28000 );
	assert( !in.quickKills && in.recentKills == 2 && RecoverySeconds( in ) == 10 );
	history.Kill( 29000, true );
	history.Observe( in, 29000 );
	assert( !in.reinforcementAvailable && !in.quickKills );
	history.Observe( in, 50000 );
	assert( !in.recentKills );
	plan = saved;
	assert( plan.Tick( 50000, in ) == Step::Cancel );
	in.advancing = false;
	assert( plan.Tick( 90000, in ) == Step::Wait );
}

void TestGroups()
{
	Inputs in = HealthyTraversal();
	in.advancing = true;
	in.originalWeight = 251;
	in.usableAmmo = 0.33f;
	in.quickKills = 3;
	in.reinforcementAvailable = true;
	in.activeCombat = true;
	Schedule plan;
	assert( plan.Tick( 20000, in ) == Step::Plan );
	assert( plan.intent == Intent::Challenge && plan.Wave() );
	in.safe = false;
	in.transient = true;
	assert( plan.Tick( 20250, in ) == Step::Wait );
	Schedule held = plan;
	assert( held.Tick( 21500, in ) == Step::Cancel );
	in.safe = true;
	in.transient = false;
	in.engaged = 3;
	assert( plan.Tick( 21000, in ) == Step::Wait );
	in.engaged = 1;
	assert( plan.Tick( 21250, in ) == Step::Attempt );
	assert( plan.Result( 21250, true ) == Step::Continue );
	in.live = 3;
	assert( plan.Tick( 23000, in ) == Step::Wait );
	in.live = 1;
	assert( plan.Tick( 23250, in ) == Step::Attempt );
	assert( plan.Result( 23250, true ) == Step::Continue );
	assert( plan.Tick( 26000, in ) == Step::Wait );
	in.waveKill = true;
	assert( plan.Tick( 26250, in ) == Step::Attempt );
	assert( plan.Result( 26250, true ) == Step::Delivered );
	in.live = 0;
	assert( plan.Tick( 45000, in ) == Step::Wait );
	assert( plan.Tick( 90000, in ) == Step::Plan );
	assert( plan.Wave() && plan.intent == Intent::PowerFantasy );
	in.recentDamage = 0.25f;
	assert( plan.Tick( 90500, in ) == Step::Cancel );
	in.recentDamage = 0;
	in.usableAmmo = 0;
	assert( plan.Tick( 100000, in ) == Step::Wait );
	in.melee = true;
	assert( plan.Tick( 101000, in ) == Step::Wait );
	in.melee = false;
	assert( plan.Tick( 101250, in ) == Step::Wait );
	in.berserkMs = 9000;
	in.reinforcementAvailable = false;
	in.quickKills = 0;
	assert( plan.Tick( 103000, in ) == Step::Plan );
	assert( plan.boosted && plan.intent == Intent::PowerFantasy );
	assert( plan.Tick( 103250, in ) == Step::Attempt && !plan.Summon( in ) );
	Schedule retry = plan;
	assert( retry.Result( 103250, false ) == Step::Retry && !retry.Summon( in ) );
	assert( retry.Result( 103750, false ) == Step::Retry && retry.Summon( in ) );
	in.berserkMs = 7999;
	assert( !retry.Summon( in ) );
	in.berserkMs = 1000;
	assert( plan.Tick( 103500, in ) == Step::Cancel );
	History h;
	h.Kill( 500, false, true );
	h.Kill( 900, true );
	assert( h.mastery == 0 && !h.follow && h.authored == 0 );
	assert( h.Reserve( 250 ) == 35 );
	History late;
	late.authored = 60;
	assert( late.Reserve( 250 ) == 5 );
	late.authored = 70;
	assert( late.Reserve( 250 ) == 0 );
	h.Kill( 1200, false );
	h.Kill( 1300, false );
	assert( h.mastery > 0 );
	h.mastery = 0.8f;
	h.Kill( 60000, false );
	assert( h.mastery == 0.8f );
	h.Kill( 62000, false, false, 0.4f );
	assert( h.mastery < 0.8f );
	assert( OpeningRest( 0.1f ) == 15000 && OpeningRest( 0.9f ) == 60000 );
	Schedule surge;
	surge.pending = Event::Reinforcement;
	surge.boosted = surge.surgeUsed = true;
	surge.delivered = 1;
	surge.expires = 140000;
	Inputs overdrive = HealthyTraversal();
	overdrive.berserkMs = 14000;
	overdrive.engaged = 6;
	assert( surge.Tick( 120000, overdrive ) == Step::Wait );
	overdrive.waveKill = true;
	assert( surge.Tick( 120250, overdrive ) == Step::Attempt );
	overdrive.engaged = 8;
	assert( surge.Tick( 120500, overdrive ) == Step::Wait );
	in.berserkMs = 10000;
	plan = Schedule{};
	in.addedWeight = 100;
	in.surgeSpent = 34;
	assert( !plan.CanStartGroup( in ) );
	in.surgeSpent = 33;
	assert( plan.CanStartGroup( in ) );
	in.health = 0.30f;
	assert( !plan.CanStartGroup( in ) );
}

void TestReserves()
{
	Inputs in = HealthyTraversal();
	in.health = in.armor = 1;
	in.quickKills = 3;
	in.reinforcementAvailable = true;
	Schedule plan;
	assert( plan.Tick( 30000, in ) == Step::Plan );
	// Recorded last checkpoint before the heavy encounter in the v4 pilot.
	in.pooled = 0.03f;
	in.usableAmmo = 0.45f;
	assert( Assess( in ).readiness < 0.4f && Assess( in ).pressure >= 0.5f );
	assert( plan.Tick( 30250, in ) == Step::Cancel );
	in.pooled = in.usableAmmo = 0;
	const Estimate empty = Assess( in );
	assert( Distressed( in ) && empty.readiness < 0.15f && empty.pressure >= 0.8f );
	in.melee = true;
	assert( Assess( in ).readiness > empty.readiness && !CanEscalate( in ) );
	in.melee = false;
	in.heavy = true;
	in.rangedNeed = 1000;
	assert( Assess( in ).pressure == 1 && Assess( in ).readiness == 0 );
	in.berserkMs = 9000;
	assert( CanEscalate( in ) );
	in.berserkMs = 0;
	in.firepower = 800;
	in.pooled = 0.20f;
	in.usableAmmo = 0.65f;
	assert( ResourceCrisis( in ) );
	in.firepower = 1250;
	assert( CanEscalate( in ) );
	in.addedWeight = -3;
	assert( detail::FitsBudget( in, 25 ) && !detail::FitsBudget( in, 26 ) );
	in.addedWeight = -11;
	assert( !detail::FitsBudget( in, 1 ) );
}

void TestSupply()
{
	using namespace supply;
	assert( EstimateCost( "monster_demon_revenant" ) == 272 );
	assert( EstimateCost( "monster_zombie_commando" ) == 170 );
	assert( EstimateCost( "monster_demon_mancubus" ) == 1000 );
	const Box& shells = *FindBox( "ammo_shells_small" );
	assert( !FindBox( "weapon_shotgun" ) && !FindBox( "item_health" ) );
	assert( !Extra( shells, 0, 4, 100 ) && !Extra( shells, 79, 4, 100 ) );
	assert( !Extra( shells, 400, 100, 100 ) && !Extra( shells, 400, 102, 100 ) );
	assert( Extra( shells, 400, 98, 100 ) == 2 && Extra( shells, 400, 4, 100 ) == 4 );
	for( const Box& box : Boxes )
	{
		assert( DamagePerRound( box.stat ) == box.cost );
		assert( Extra( box, box.cost, 0, 99 ) == 1 );
	}
	Account account;
	account.Omit( 3 );
	assert( account.credit == 0 );
	account.Deliver( EstimateCost( "monster_demon_wraith" ) );
	assert( account.credit == 15 && account.offset == 0 );
	account.Deliver( EstimateCost( "monster_demon_imp" ) );
	const int extra = Extra( shells, account.credit, 4, 100 );
	assert( extra == 1 );
	account.credit -= extra * shells.cost;
	assert( account.credit == 55 && !Extra( shells, account.credit, 4, 100 ) );
	account.Deliver( MaxCredit );
	assert( account.credit == MaxCredit );
	account.Omit( 9 );
	account.Deliver( 80 );
	assert( account.offset == 235 && account.credit == MaxCredit );
}

void TestPickupResponse()
{
	Schedule plan;
	Inputs in = HealthyTraversal();
	const int now = 20000;
	assert( plan.AcceptPickup( now, in ) );
	assert( !plan.AcceptPickup( 14000, in ) );
	assert( plan.PickupStep( now, in, 1249, true ) == Step::Wait );
	const Schedule restored = plan;
	assert( restored.PickupStep( now, in, 1250, true ) == Step::Attempt );
	assert( plan.PickupStep( now, in, 1751, true ) == Step::Cancel );
	assert( plan.PickupStep( now, in, 1250, false ) == Step::Cancel );
	assert( plan.PickupStep( now, in, -1, true ) == Step::Cancel );
	for( const auto& box : supply::Boxes )
	{
		assert( !supply::ResponseBox( box, 1, false ) );
		assert( !supply::ResponseBox( box, 0, true ) );
	}
	assert( supply::ResponseBox( *supply::FindBox( "ammo_clip_large" ), 0, false ) );
	assert( !supply::ResponseBox( *supply::FindBox( "ammo_clip_small" ), 0, false ) );

	auto blocked = [&]( const Inputs& state )
	{
		assert( !plan.AcceptPickup( now, state ) );
		assert( plan.PickupStep( now, state, 1300, true ) == Step::Cancel );
	};
	Inputs changed = in;
	changed.activeCombat = true;
	blocked( changed );
	changed = in;
	changed.secondsSinceCombat = 2;
	blocked( changed );
	changed = in;
	changed.cooldownReady = false;
	blocked( changed );
	changed = in;
	changed.safe = false;
	blocked( changed );
	changed = in;
	changed.live = 1;
	blocked( changed );
	changed = in;
	changed.recentDamage = 0.12f;
	blocked( changed );
	changed = in;
	changed.pooled = 0.12f;
	blocked( changed );
	changed = in;
	changed.usableAmmo = 0.32f;
	blocked( changed );
	changed = in;
	changed.berserkMs = 7000;
	blocked( changed );
	changed = in;
	changed.addedWeight = 20;
	blocked( changed );
	plan.pending = Event::Reinforcement;
	blocked( in );
	plan.pending = Event::Presence;
	assert( plan.Result( now, true ) == Step::Delivered );
	blocked( in );
}

void TestCampaign()
{
	assert( ChapterCount == 27 );
	for( int map = 1; map <= ChapterCount; ++map )
	{
		assert( Adjacent( map, map - 1, 2, 2 ) == ( map > 1 ) );
		assert( !Adjacent( map, map - 2, 2, 2 ) && !Adjacent( map, map - 1, 1, 2 ) );
		for( int other = 1; other < map; ++other )
			assert( std::strcmp( Chapters[map - 1], Chapters[other - 1] ) );
	}
	for( int map : { 0, 19, 23, 27, 28 } )
	{
		Inputs in = HealthyTraversal();
		in.phase = ChapterPhase( map, 5 );
		in.advancing = in.reinforcementAvailable = true;
		in.quickKills = 3;
		AssertQuiet( in );
		Schedule plan;
		assert( plan.Tick( 30000, in ) == Step::Wait );
	}
	Inputs opening = HealthyTraversal();
	opening.phase = ChapterPhase( 1, 0 );
	assert( ChapterPhase( 2, 0 ) == opening.phase && ChapterPhase( 2, 1 ) == Phase::Invasion );
	opening.advancing = true;
	opening.usableAmmo = opening.pooled = opening.firepower = 0;
	assert( !ResourceCrisis( opening ) && !CanEscalate( opening ) && Assess( opening ).pressure < 0.2f );
	assert( EventAllowed( Event::BuildUp, opening ) && !EventAllowed( Event::Presence, opening ) );
	Inputs changed = opening;
	changed.dialogue = true;
	AssertQuiet( changed );
	changed.dialogue = false;
	changed.recentSpeed = 310;
	changed.sprintFraction = 1;
	AssertQuiet( changed );
	changed = opening;
	changed.activeCombat = true;
	assert( ResourceCrisis( changed ) );
	AssertQuiet( changed );
	changed = opening;
	changed.phase = Phase::Labs;
	changed.secondsSinceCombat = 29.9f;
	AssertQuiet( changed );
	changed.secondsSinceCombat = 30.0f;
	assert( EventAllowed( Event::BuildUp, changed ) && !CanEscalate( changed ) );

	int cues = 0, quiet = 0;
	for( int seed = 1; seed <= 32; ++seed )
	{
		Schedule plan;
		plan.random = ChapterSeed( seed, 1 );
		assert( plan.random != ChapterSeed( seed, 2 ) );
		const Step step = plan.Tick( 20000, opening );
		if( step == Step::Quiet ) { ++quiet; continue; }
		++cues;
		assert( step == Step::Plan && plan.pending == Event::BuildUp && plan.intent == Intent::Immersion );
		Schedule restored = plan;
		assert( restored.Tick( 20250, opening ) == Step::Cue && plan.Tick( 20250, opening ) == Step::Cue );
		assert( restored.Draw() == plan.Draw() && restored.ready == 50250 );
	}
	assert( cues && quiet );
	int early = 0, middle = 0;
	for( int i = 0; i < 100; ++i )
	{
		Inputs in = HealthyTraversal();
		in.phase = ChapterPhase( 4, 1 );
		early += Choose( in, i * 0.01f ) == Event::BuildUp;
		in.phase = ChapterPhase( 12, 1 );
		middle += Choose( in, i * 0.01f ) == Event::BuildUp;
	}
	assert( early > middle && middle > 0 );
}

void TestPursuitAndRelief()
{
	Pursuit pursuer{ 0, 900, false };
	pursuer.Sample( 11999, 920, false );
	assert( !pursuer.remote );
	pursuer.Sample( 12000, 970, false );
	assert( pursuer.remote );
	pursuer.Sample( 12250, 940, false );
	assert( pursuer.remote );
	pursuer.Sample( 12500, 890, false );
	assert( !pursuer.remote );
	pursuer.Sample( 25000, 890, false );
	assert( pursuer.remote );
	pursuer.Sample( 25250, 890, true );
	assert( !pursuer.remote );
	pursuer.Sample( 39000, 850, false );
	pursuer.Sample( 39250, 480, false );
	assert( !pursuer.remote );
	// v5 Recycling Sector at 08:26.516. Only the survivor's location is hypothetical.
	Inputs in = HealthyTraversal();
	in.health = in.armor = 1;
	in.originalWeight = 216;
	in.addedWeight = 24;
	in.usableAmmo = 0.73f;
	in.pooled = 0.24f;
	in.firepower = 8105;
	in.rangedNeed = 130;
	in.advancing = in.activeCombat = true;
	in.engaged = 2;
	in.quickKills = 4;
	in.mastery = 0.88f;
	in.reinforcementAvailable = true;
	in.live = 1;
	Schedule plan;
	plan.pending = Event::Presence;
	plan.expires = 512000;
	assert( !plan.CanStartGroup( in ) );
	in.remote = 1;
	assert( plan.Tick( 506516, in ) == Step::Plan && plan.Wave() );
	Schedule saved = plan;
	in.remote = 0;
	assert( plan.Tick( 506766, in ) == Step::Wait );
	in.remote = 1;
	assert( plan.Tick( 507016, in ) == Step::Attempt );
	assert( plan.Result( 507016, true ) == Step::Continue );
	in.live = 2;
	assert( plan.Tick( 508516, in ) == Step::Attempt );
	assert( !EventAllowed( Event::Presence, in ) );
	in.live = 1;
	in.health = 0.32f;
	assert( !plan.CanStartGroup( in ) && plan.Tick( 508766, in ) == Step::Cancel );
	in.health = 1;
	in.retryRelief = true;
	const int draw = saved.random;
	assert( saved.Tick( 507016, in ) == Step::Wait && saved.random == draw && saved.Wave() );
	assert( !saved.CanStartGroup( in ) );
	Inputs pickup = HealthyTraversal();
	pickup.live = 1;
	Schedule idle;
	assert( !idle.AcceptPickup( 507016, pickup ) );
	pickup.remote = 1;
	assert( idle.AcceptPickup( 507016, pickup ) );
	pickup.retryRelief = true;
	assert( !idle.AcceptPickup( 507016, pickup ) );
	assert( saved.Tick( saved.expires, in ) == Step::Cancel && saved.random == draw );
}

void TestOpportunities()
{
	Inputs in = HealthyTraversal();
	in.live = in.remote = 2;
	in.advancing = true;
	assert( !in.Full() && !in.BlockingActor() );
	Pursuit stuck{ 0, 950, true };
	stuck.Sample( 13000, 680, false, 0 );
	assert( stuck.remote );
	stuck.Sample( 14000, 680, false, 80 );
	assert( !stuck.remote );

	Schedule p;
	p.ready = 70000;
	p.lastDelivery = 17000;
	assert( !p.CanStageDoor( 25000, in ) && p.CanStageDoor( 26000, in ) );
	in.dialogue = true;
	assert( !p.CanStageDoor( 26000, in ) );
	in.dialogue = false;
	in.outdoor = true;
	in.airMs = 14000;
	in.airTravelMs = 8001;
	assert( !p.CanStageDoor( 26000, in ) && !ExteriorReady( in ) );
	assert( p.Tick( 26000, in ) == Step::Wait );
	in.airTravelMs = 8000;
	assert( p.Tick( 26500, in ) == Step::Plan && p.exterior && p.target == 4 );
	assert( p.Tick( 26750, in ) == Step::Attempt );
	assert( p.Result( 26750, true ) == Step::Continue );
	--in.airMs;
	assert( p.Tick( 27000, in ) == Step::Cancel && p.crossings == 1 );
	History late;
	late.authored = 90;
	assert( late.Reserve( 251, true ) == 12 && late.Reserve( 251, false ) == 0 );
	in.airMs += 1000;
	assert( p.Tick( 28000, in ) == Step::Wait );
	in.outdoor = false;
	assert( p.Tick( 29000, in ) == Step::Wait && !p.exteriorUsed );
	in.outdoor = true;
	assert( p.Tick( 32000, in ) == Step::Plan );
	in.outdoor = false;
	in.live = 2;
	in.remote = 0;
	in.berserkMs = 29500;
	in.heavy = true;
	in.addedWeight = 22;
	assert( p.Tick( 33000, in ) == Step::Plan && p.boosted && !p.exterior && p.target == 8 );
	assert( p.Tick( 33500, in ) == Step::Attempt );
	in.live = 8;
	assert( p.Tick( 34000, in ) == Step::Wait );
	in.live = 3;
	in.surgeSpent = 36;
	assert( p.Tick( 34500, in ) == Step::Cancel );
	in.surgeSpent = 0;
	assert( p.Tick( 35000, in ) == Step::Wait );
	in.berserkMs = 0;
	assert( p.Tick( 36000, in ) == Step::Wait && !p.surgeUsed );
	in.berserkMs = 3999;
	assert( !PowerWindow( in ) );
}

void TestPairing()
{
	Schedule plan;
	plan.pending = Event::Reinforcement;
	plan.delivered = 1;
	auto in = HealthyTraversal();
	assert( plan.PairWeight( in, true, false ) == 1 );
	in.arena = true;
	assert( plan.PairWeight( in, true, false ) == 2 );
	assert( plan.PairWeight( in, false, true ) == 2 );
	assert( plan.PairWeight( in, false, false ) == 1 );
	plan.exterior = true;
	assert( plan.PairWeight( in, true, false ) == 1 );
	plan.exterior = false;
	plan.boosted = true;
	assert( plan.PairWeight( in, true, false ) == 1 );
	plan.boosted = false;
	plan.attempts = 2;
	assert( plan.PairWeight( in, true, false ) == 1 );
}

void TestHoldWindow()
{
	Schedule s;
	s.pending = Event::Reinforcement;
	s.intent = Intent::Challenge;
	s.lastDelivery = 10000;
	s.expires = 16000;
	s.delivered = 2;
	auto in = HealthyTraversal();
	in.localWave = in.live = 2;
	assert( s.CanTryHold( 10250, in, 0, 0, false ) );
	assert( !s.CanTryHold( 10999, in, 1, 10250, true ) );
	assert( !s.CanTryHold( 11000, in, 1, 10250, false ) );
	assert( s.CanTryHold( 11000, in, 1, 10250, true ) );
	assert( !s.CanTryHold( 12500, in, 3, 11500, true ) );
	assert( !s.CanTryHold( 13250, in, 1, 10250, true ) );
	auto eligible = [&]() { return s.CanTryHold( 11000, in, 0, 0, false ); };
	in.localWave = 1;
	assert( !eligible() );
	in.localWave = 2;
	in.retryRelief = true;
	assert( !eligible() );
	in.retryRelief = false;
	in.addedWeight = 20;
	assert( !eligible() );
	in.addedWeight = 0;
	in.outdoor = true;
	assert( !eligible() );
	in.outdoor = false;
	in.health = 0.6f;
	assert( !eligible() );
	in.health = 1;
	s.delivered = 1;
	assert( !eligible() );
	s.delivered = s.target;
	assert( !eligible() );
	s.delivered = 2;
	s.intent = Intent::PowerFantasy;
	assert( !eligible() );
	s.intent = Intent::Challenge;
	s.expires = 11500;
	assert( !eligible() );
}

void TestChoices()
{
	const Inputs input = HealthyTraversal();
	int quiet = 0;
	int buildUp = 0;
	int presence = 0;
	int wanderer = 0;
	int repeatedWanderers = 0;
	for( int sample = 0; sample < 1000; ++sample )
	{
		const float roll = ( sample + 0.5f ) / 1000.0f;
		const Event choice = Choose( input, roll );
		assert( EventAllowed( choice, input ) );
		switch( choice )
		{
			case Event::Quiet: ++quiet; break;
			case Event::BuildUp: ++buildUp; break;
			case Event::Presence: ++presence; break;
			case Event::Wanderer: ++wanderer; break;
			case Event::Reinforcement: assert( false ); break;
		}
		if( Choose( input, roll, Event::Wanderer ) == Event::Wanderer )
		{
			++repeatedWanderers;
		}
	}
	assert( quiet >= 300 && quiet <= 400 );
	assert( presence > buildUp && wanderer > buildUp );
	assert( repeatedWanderers > 0 && repeatedWanderers < wanderer );
	assert( Choose( input, -1.0f ) == Event::Quiet );
	assert( Choose( input, 1.0f ) == Event::Quiet );
	assert( Choose( input, std::numeric_limits<float>::quiet_NaN() ) == Event::Quiet );
}

}

int main()
{
	TestPressureAndTempo();
	TestRecoveryAndCancellation();
	TestCombatBudget();
	TestFastRun();
	TestGroups();
	TestReserves();
	TestSupply();
	TestPickupResponse();
	TestOpportunities();
	TestPairing();
	TestHoldWindow();
	TestChoices();
	TestCampaign();
	TestPursuitAndRelief();
}
