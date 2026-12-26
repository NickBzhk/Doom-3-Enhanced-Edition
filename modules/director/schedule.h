// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pacing.h"

namespace director
{
inline int OpeningRest( float fatigue )
{
	return 15000 + int( 45000 * std::clamp( ( fatigue - 0.30f ) / 0.50f, 0.0f, 1.0f ) );
}

struct History
{
	int kills[4] = { -60000, -60000, -60000, -60000 };
	int combat = -1;
	bool follow = false;
	float mastery = 0;
	int authored = 0;

	void Kill( int now, bool owned, bool boosted = false, float damage = 0 )
	{
		combat = now;
		follow = !owned && !boosted;
		// A power-up or Director wave must never train the next escalation.
		if( !follow ) return;
		++authored;
		const float efficiency = damage >= 0.20f ? 0.0f : now - kills[0] <= 8000 ? 1.0f : std::max( 0.35f, mastery );
		mastery += 0.22f * ( efficiency - mastery );
		for( int i = 3; i > 0; --i ) kills[i] = kills[i - 1];
		kills[0] = now;
	}

	// Pace ordinary spending across the chapter independently of power-ups.
	float Reserve( float weight, bool anotherCrossing = false ) const
	{
		const float cap = detail::Allowance( weight );
		// After one outdoor delivery leave space for a return crossing. This is
		// part of the ordinary allowance, released on re-entry into vacuum.
		const float crossing = anotherCrossing ? std::min( 12.0f, std::floor( cap * 0.25f ) ) : 0;
		return std::max( crossing, cap - ( 20.0f + authored / 2 ) );
	}

	void Observe( Inputs& in, int now )
	{
		if( in.activeCombat ) combat = now;
		in.secondsSinceCombat = combat < 0 ? -1.0f : ( now - combat ) * 0.001f;
		in.recentKills = in.quickKills = 0;
		for( int time : kills )
		{
			if( now - time < 30000 ) ++in.recentKills;
			if( now - time < 8000 ) ++in.quickKills;
		}
		in.mastery = mastery;
		in.reinforcementAvailable = follow && now - kills[0] <= 15000;
	}
};

enum class Step { Wait, Plan, Cancel, Quiet, Cue, Attempt, Retry, Fallback, Continue, Delivered };

struct Schedule
{
	int random = 1;
	int ready = 15000;
	int expires = 0;
	int attempts = 0;
	int delivered = 0;
	int unsafeSince = -1;
	int lastDelivery = -60000;
	int retryAfter = 0;
	bool nextFlow = false;
	bool boosted = false;
	bool exterior = false;
	bool exteriorUsed = false;
	int crossings = 0;
	bool surgeUsed = false;
	int target = 3;
	Event pending = Event::Quiet;
	Event previous = Event::Quiet;
	Intent intent = Intent::Exploration;

	unsigned Draw()
	{
		random = ( 1664525u * static_cast<unsigned>( random ) + 1013904223u ) & 0x7fffffffu;
		return static_cast<unsigned>( random );
	}

	bool Wave() const { return pending == Event::Reinforcement; }

	// Prefer immediate off-camera arrivals during a surge. A long summon
	// needs enough time for the animation and a reachable fight.
	bool Summon( const Inputs& in ) const
	{
		if( !Wave() || ( boosted && in.berserkMs < 8000 ) ) return false;
		return ( intent == Intent::Challenge && !delivered && !attempts ) || ( attempts >= 2 && attempts < 5 );
	}

	int Cost( const Inputs& in ) const
	{
		// Upper bound on this role. Only the selected actor is charged.
		const int reserve = Wave() && !boosted ? 3 * std::max( 0, target - delivered - 1 ) : 0;
		const bool strong = boosted || ( in.health >= 0.75f && in.usableAmmo >= 0.35f );
		const int limit = attempts >= 4 || !strong ? 4 : ( in.arena && !boosted && !exterior ? 9 : 6 );
		for( int cost = limit; cost > 3; --cost )
			if( detail::FitsBudget( in, cost + reserve ) ) return cost;
		return 3;
	}

	void Finish( int now, int delay, Event event )
	{
		ready = now + delay;
		previous = event;
		pending = Event::Quiet;
		attempts = delivered = 0;
		unsafeSince = -1;
		boosted = exterior = false;
		target = 3;
	}

	// Use the same gate before collecting a box and throughout the short
	// response window. A refill cannot make its own encounter affordable.
	bool AcceptPickup( int now, Inputs in ) const
	{
		if( pending != Event::Quiet || now < ready || now < retryAfter || in.BlockingActor() || in.engaged ||
			in.berserkMs || in.health < 0.75f || in.recentDamage >= 0.10f ||
			in.pooled < 0.18f || in.usableAmmo < 0.40f || Distressed( in ) ) return false;
		in.wandererWeight = Cost( in );
		return EventAllowed( Event::Presence, in );
	}

	Step PickupStep( int now, const Inputs& in, int age, bool nearby ) const
	{
		if( age < 0 || age > 1750 || !nearby || !AcceptPickup( now, in ) ) return Step::Cancel;
		return age < 1250 ? Step::Wait : Step::Attempt;
	}

	bool CanStageDoor( int now, const Inputs& in ) const
	{
		return !Wave() && now >= retryAfter && now - lastDelivery >= 9000 && !in.holding &&
			!in.outdoor && !in.berserkMs && !in.BlockingActor() && !in.activeCombat && !in.engaged &&
			in.safe && in.cooldownReady && !Distressed( in ) && CanEscalate( in ) &&
			in.health >= 0.70f && in.recentDamage < 0.12f && in.usableAmmo >= 0.30f &&
			( in.secondsSinceCombat < 0 || in.secondsSinceCombat >= RecoverySeconds( in ) ) &&
			detail::FitsBudget( in, 3 );
	}

	// Vary the first pair in a spacious room. Repeated placement failures
	// release the preference, and the caller still checks cost and familiarity.
	int PairWeight( const Inputs& in, bool leadRanged, bool candidateRanged ) const
	{
		return Wave() && !boosted && !exterior && delivered == 1 && attempts < 2 &&
			in.arena && leadRanged != candidateRanged ? 2 : 1;
	}

	// A door may come into range as the player moves between stages. Do
	// not wait for a door, add a stage or prolong the group's deadline.
	bool CanTryHold( int now, const Inputs& in, int checks, int checkedAt, bool moved ) const
	{
		return Wave() && intent == Intent::Challenge && !boosted && !exterior &&
			delivered >= 2 && delivered < target && in.localWave >= 2 &&
			now >= lastDelivery && now - lastDelivery <= 3000 && now + 500 < expires &&
			checks < 3 && ( !checks || ( now - checkedAt >= 750 && moved ) ) &&
			in.safe && !in.holding && !in.outdoor && !in.berserkMs && !Distressed( in ) &&
			in.health >= 0.75f && in.recentDamage < 0.12f && CanEscalate( in ) && detail::FitsBudget( in, 3 );
	}

	bool CanStartGroup( const Inputs& in ) const
	{
		if( !in.safe || in.holding || in.Full() || Distressed( in ) || !CanEscalate( in ) ||
			in.health < 0.70f || in.recentDamage >= 0.14f || ( in.outdoor && !ExteriorReady( in ) ) ) return false;
		if( in.berserkMs > 0 ) return !surgeUsed && PowerWindow( in ) && detail::FitsBudget( in, 3 );
		if( in.outdoor ) return !exteriorUsed && detail::FitsBudget( in, 6 );
		if( !in.cooldownReady || in.BlockingActor() ) return false;
		if( in.phase == Phase::Invasion && ( in.quickKills < 3 || in.mastery < 0.50f ) ) return false;
		return in.reinforcementAvailable &&
			( in.quickKills >= 2 || ( ( in.mastery >= 0.48f || in.escort ) && in.quickKills && ( in.advancing || in.arena || in.escort ) ) ) &&
			detail::FitsBudget( in, 6 );
	}

	Step Tick( int now, const Inputs& in )
	{
		// A retry keeps the checkpoint decision and its original deadline. Do
		// not roll a substitute or deliver an overdue burst when relief ends.
		if( in.retryRelief )
		{
			if( pending != Event::Quiet && now >= expires )
			{
				Finish( now, delivered ? 55000 : 1500, delivered ? pending : previous );
				return Step::Cancel;
			}
			return Step::Wait;
		}
		if( !in.berserkMs ) surgeUsed = false;
		if( !in.outdoor ) exteriorUsed = false;
		const bool surge = PowerWindow( in ) && !surgeUsed;
		const bool crossing = in.outdoor && !exteriorUsed && !in.berserkMs && now - lastDelivery >= 2500;
		const bool special = surge || crossing;
		if( pending == Event::Quiet && !special && ( in.Full() || !in.cooldownReady || now < ready || in.outdoor ) ) return Step::Wait;

		// A finite opportunity can preempt an ordinary cooldown. Already delivered
		// actors still occupy their slots and keep their original charges.
		if( ( special || ( !Wave() && !in.outdoor && !in.berserkMs ) ) && CanStartGroup( in ) )
		{
			intent = surge || ( !crossing && nextFlow ) ? Intent::PowerFantasy : Intent::Challenge;
			boosted = surge;
			exterior = in.outdoor;
			surgeUsed |= boosted;
			exteriorUsed |= exterior;
			delivered = 0;
			target = boosted ? 8 : ( ( exterior || in.arena || in.escort ) && detail::FitsBudget( in, 12 ) ? 4 :
				detail::FitsBudget( in, 9 ) ? 3 : 2 );
			pending = Event::Reinforcement;
			attempts = 0;
			unsafeSince = -1;
			ready = now;
			expires = now + ( boosted ? std::min( 26000, in.berserkMs ) : exterior ? 10500 : 15000 );
			return Step::Plan;
		}

		if( pending != Event::Quiet )
		{
			const bool hold = !in.safe && in.transient && ( unsafeSince < 0 || now - unsafeSince < 1250 );
			const bool blocked = pending == Event::BuildUp ? in.Protected() : Distressed( in ) || !CanEscalate( in );
			if( now >= expires || ( !in.safe && !hold ) || blocked || exterior != in.outdoor ||
				( exterior && !ExteriorReady( in ) ) || ( in.berserkMs && !boosted ) ||
				( boosted && !PowerWindow( in ) ) || ( !Wave() && !in.cooldownReady ) ||
				( Wave() && ( in.health < 0.65f || in.recentDamage >= 0.18f ||
					!detail::FitsBudget( in, 3 ) ) ) )
			{
				Finish( now, delivered ? 55000 : 1500, delivered ? pending : previous );
				return Step::Cancel;
			}
			if( hold )
			{
				if( unsafeSince < 0 ) unsafeSince = now;
				return Step::Wait;
			}
			unsafeSince = -1;
			if( now < ready ) return Step::Wait;
			if( Wave() )
			{
				const int limit = boosted ? ( in.waveKill && in.recentDamage < 0.10f ? 8 : 6 ) :
					exterior || in.escort || in.arena ? 5 : 3;
				if( in.Full() || in.engaged >= limit ) return Step::Wait;
				if( !boosted && !exterior )
				{
					if( !delivered && ( in.BlockingActor() || ( in.activeCombat && !in.quickKills ) ) ) return Step::Wait;
					if( delivered >= 2 && !in.waveKill && !in.arena && !in.escort && !in.holding ) return Step::Wait;
				}
				return Step::Attempt;
			}
			if( !EventAllowed( pending, in ) ) return Step::Wait;
			if( pending == Event::BuildUp )
			{
				Finish( now, intent == Intent::Immersion ? 30000 : 13500, pending );
				return Step::Cue;
			}
			return Step::Attempt;
		}

		if( !in.safe || in.Protected() || in.outdoor || in.berserkMs || ( !in.advancing && !in.reinforcementAvailable ) )
			return Step::Wait;
		Inputs forecast = in;
		if( CanEscalate( in ) && !Distressed( in ) )
		{
			const float rest = RecoverySeconds( in );
			if( rest > 10 || ( in.activeCombat && !in.quickKills ) ) return Step::Wait;
			forecast.activeCombat = false;
			if( in.secondsSinceCombat >= 0 ) forecast.secondsSinceCombat = std::max( rest, in.secondsSinceCombat );
		}
		else if( !EventAllowed( Event::BuildUp, in ) ) return Step::Wait;
		if( !EventAllowed( Event::BuildUp, forecast ) && !EventAllowed( Event::Presence, forecast ) ) return Step::Wait;
		pending = Choose( forecast, ( Draw() >> 8 ) / 8388608.0f, previous );
		intent = pending == Event::BuildUp ? ( in.phase == Phase::Immersion ? Intent::Immersion : Intent::Horror ) :
			pending == Event::Quiet ? Intent::Exploration : Intent::Pressure;
		if( pending == Event::Quiet )
		{
			Finish( now, 7000, Event::Quiet );
			return Step::Quiet;
		}
		expires = now + 14500;
		return Step::Plan;
	}

	Step Result( int now, bool placed )
	{
		if( placed )
		{
			lastDelivery = now;
			if( Wave() )
			{
				if( !delivered && exterior ) ++crossings;
				if( !delivered && !boosted && !exterior ) nextFlow = intent == Intent::Challenge;
				++delivered;
				attempts = 0;
				if( delivered < target )
				{
					ready = now + ( boosted ? 850 : exterior ? 1150 : delivered == 1 ? 1500 : 2000 );
					if( delivered == 1 && !boosted && !exterior ) expires = now + 14000;
					return Step::Continue;
				}
			}
			Finish( now, Wave() ? 62000 : 38000, pending );
			return Step::Delivered;
		}
		if( ++attempts < ( Wave() ? 6 : 4 ) )
		{
			ready = now + ( Wave() ? 500 : 750 );
			return Step::Retry;
		}
		retryAfter = now + 7500;
		Finish( now, delivered ? 55000 : 7500, delivered ? pending : previous );
		return Step::Fallback;
	}
};
}
