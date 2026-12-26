// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "campaign.h"
#include <algorithm>
#include <cmath>

namespace director
{

enum class Event { Quiet, BuildUp, Presence, Wanderer, Reinforcement };
enum class Intent { Exploration, Horror, Pressure, Challenge, PowerFantasy, Recovery, Immersion };
enum class Tempo { Explore, Traverse, Rush };

struct Inputs
{
	// Resources and recent activity use fractions of their reference values.
	float health = 1.0f;
	float armor = 0.0f;
	float usableAmmo = 0.0f;
	float pooled = 0.0f;
	float firepower = 0.0f; // Approximate damage from distinct owned ranged reserves.
	float rangedNeed = 0.0f; // Remaining health without a proven close-range answer.
	bool heavy = false;
	float recentDamage = 0.0f;
	float recentCombat = 0.0f;
	float recentSpeed = 0.0f;
	float baselineSpeed = 0.0f;
	float sprintFraction = 0.0f;
	// A negative age means there is no observed combat to recover from.
	float secondsSinceCombat = -1.0f;
	float originalWeight = 0.0f;
	float addedWeight = 0.0f;
	float reservedWeight = 0;
	float wandererWeight = 0.0f;
	float mastery = 0;
	int berserkMs = 0;
	Phase phase = Phase::Midgame;
	int live = 0; // Physical actors, including armed ambushes and distant survivors.
	int remote = 0;
	int localWave = 0; // Living, nearby members of this specific reinforcement group.
	bool retryRelief = false;
	bool dialogue = false;
	bool arena = false;
	bool escort = false;
	bool healing = false;
	bool holding = false;
	bool outdoor = false;
	int airMs = 0;
	int airTravelMs = 0;
	int surgeSpent = 0;
	int Local() const { return live - std::clamp( remote, 0, live ); }
	bool Full() const { return live >= 8 || Local() >= ( berserkMs >= 4000 ? 6 : arena || escort || outdoor ? 4 : 3 ); }
	bool BlockingActor() const { return live >= 8 || Local() > 0; }
	bool Protected() const { return retryRelief || dialogue || phase == Phase::Protected; }
	int engaged = 0;
	bool melee = false; // All current attackers can be handled with demonstrated saw proficiency.
	bool transient = false;
	bool waveKill = false;
	int recentKills = 0;
	int quickKills = 0; // Authored kills in the last eight seconds.
	bool exploring = false;
	bool advancing = false;
	bool backtracking = false;
	bool retreating = false;
	bool activeCombat = false;
	bool safe = false;
	bool cooldownReady = false;
	bool reinforcementAvailable = false;
};

struct Estimate
{
	float pressure;
	float readiness;
	Tempo tempo;
	float load;
	float vulnerability;
};

// Reserve capacity spans many encounters. Normalize each distinct pool once,
// then map the mean smoothly so only a fully stocked loadout reaches one.
inline float AmmoReadiness( float total, int pools )
{
	return pools > 0 ? 2.0f * total / ( pools + total ) : 0.0f;
}

constexpr float ThinReserve = 0.10f;

inline bool PowerWindow( const Inputs& in )
{
	return in.berserkMs >= 4000;
}

inline bool PeacefulOpening( const Inputs& in )
{
	return in.phase == Phase::Immersion && !in.activeCombat && !in.engaged && in.secondsSinceCombat < 0;
}

inline bool ResourceCrisis( const Inputs& in )
{
	return !PeacefulOpening( in ) && !PowerWindow( in ) && ( in.pooled < 0.045f || in.usableAmmo < 0.15f ||
		in.firepower < in.rangedNeed * 1.25f );
}

inline bool CanEscalate( const Inputs& in )
{
	return CombatChapter( in.phase ) && !in.Protected() && ( PowerWindow( in ) ||
		( !ResourceCrisis( in ) && in.pooled >= ThinReserve && in.usableAmmo >= 0.25f ) );
}

// Keep the retreat distance, oxygen margin and damage guards independent.
// This also prevents an ordinary indoor plan from following the player outside.
inline bool ExteriorReady( const Inputs& in )
{
	return in.outdoor && in.airTravelMs >= 0 && in.airMs >= 9000 && in.airTravelMs <= in.airMs - 6000 &&
		in.health >= 0.70f && in.recentDamage < 0.14f && !in.retreating && CanEscalate( in ) &&
		( PowerWindow( in ) || ( in.usableAmmo >= 0.32f && in.pooled >= 0.13f ) );
}

inline float ResourceStress( const Inputs& in )
{
	if( PeacefulOpening( in ) || PowerWindow( in ) ) return 0;
	const float endurance = 0.68f * ( 1 - std::clamp( in.pooled / 0.12f, 0.0f, 1.0f ) );
	const float immediate = 0.80f * ( 1 - std::clamp( in.usableAmmo / 0.33f, 0.0f, 1.0f ) );
	const float deficit = in.rangedNeed > 0 ? 1 - std::clamp( in.firepower / ( 1.25f * in.rangedNeed ), 0.0f, 1.0f ) : 0;
	const float shortage = std::max( endurance, immediate );
	return std::max( deficit, in.melee && !in.heavy ? shortage * 0.65f : shortage );
}

inline Estimate Assess( const Inputs& input )
{
	const float health = std::clamp( input.health, 0.0f, 1.0f );
	const float armor = std::clamp( input.armor, 0.0f, 1.0f );
	const float ammo = std::clamp( input.usableAmmo, 0.0f, 1.0f );
	const float damage = std::clamp( input.recentDamage, 0.0f, 1.0f );
	const float sprint = std::clamp( input.sprintFraction, 0.0f, 1.0f );
	const float kills = 0.15f * std::clamp( input.recentKills, 0, 4 );
	const float combat = std::clamp( std::max( input.recentCombat, kills ), 0.0f, 1.0f );
	const float speed = input.baselineSpeed > 0.0f ? std::max( 0.0f, input.recentSpeed ) / input.baselineSpeed : 0.0f;
	const float abovePace = std::clamp( speed - 1.0f, 0.0f, 1.0f );

	Tempo tempo = Tempo::Explore;
	if( input.retreating || ( input.recentSpeed >= 190 && sprint >= 0.45f ) || speed >= 1.50f || ( speed >= 1.15f && sprint >= 0.30f ) )
	{
		tempo = Tempo::Rush;
	}
	else if( !input.exploring && speed >= 0.55f )
	{
		tempo = Tempo::Traverse;
	}

	// Movement and rate of fire describe intensity. Count scarcity even during a lull.
	const float load = std::clamp( 0.50f * combat + 0.20f * sprint + 0.10f * abovePace +
		0.20f * std::min( input.engaged, 3 ) / 3, 0.0f, 1.0f );
	const float stress = ResourceStress( input );
	const float vulnerability = std::clamp( 0.80f * damage + 0.40f * ( 1 - health ) +
		0.10f * ( 1 - armor ) + ( PeacefulOpening( input ) ? 0.0f : std::max( stress, 0.12f * ( 1 - ammo ) ) ) + ( input.retreating ? 0.35f : 0.0f ), 0.0f, 1.0f );
	const float readiness = ( 0.52f * health + 0.38f * ammo + 0.10f * armor ) * ( 1 - stress );
	return { std::min( 1.0f, vulnerability + 0.18f * load ), readiness, tempo, load, vulnerability };
}

inline bool Distressed( const Inputs& in )
{
	return in.retryRelief || in.retreating || in.health < 0.45f || in.recentDamage >= 0.25f ||
		ResourceCrisis( in );
}

// Never infer mastery from Shift alone. A clean win can shorten the wait even
// when the player has already slowed down to inspect the next room.
inline float RecoverySeconds( const Inputs& in )
{
	if( in.retreating || in.health < 0.45f || ResourceCrisis( in ) || in.recentDamage >= 0.45f ) return 30;
	if( in.recentDamage >= 0.25f || in.health < 0.65f ) return 16;
	if( in.recentDamage < 0.12f && in.health >= 0.75f && in.usableAmmo >= 0.30f && in.quickKills )
	{
		if( in.quickKills >= 2 || Assess( in ).tempo == Tempo::Rush ) return 3;
		return 5;
	}
	return 10;
}

namespace detail
{

constexpr int AddedPercent = 22;
constexpr float MaxAddedWeightFraction = AddedPercent / 100.0f;
inline float Allowance( float weight ) { return std::floor( weight * AddedPercent / 100.0f ); }
constexpr int SurgeAllowance = 36;

inline bool FitsBudget( const Inputs& input, float weight )
{
	if( PowerWindow( input ) ) return weight > 0 && input.surgeSpent >= 0 && weight <= SurgeAllowance - input.surgeSpent;
	return std::isfinite( input.originalWeight ) && input.originalWeight > 0.0f &&
		weight > 0.0f && input.addedWeight >= -0.10f * input.originalWeight &&
		weight <= Allowance( input.originalWeight ) - input.addedWeight - input.reservedWeight;
}

inline bool Allowed( Event event, const Inputs& input, const Estimate& estimate )
{
	if( event == Event::Quiet )
	{
		return true;
	}
	if( input.outdoor || input.berserkMs ) return false;
	// Presentation has no ammo cost. An empty inventory alone cannot veto it.
	if( event == Event::BuildUp )
	{
		return input.safe && input.cooldownReady && !input.Protected() && !input.activeCombat &&
			!input.retreating && !input.engaged && !input.berserkMs && input.health >= 0.55f &&
			input.recentDamage < 0.12f && estimate.tempo != Tempo::Rush &&
			( input.advancing || input.backtracking || estimate.tempo == Tempo::Traverse || input.exploring ) &&
			std::isfinite( input.secondsSinceCombat ) &&
			( input.secondsSinceCombat < 0 || input.secondsSinceCombat >= RecoverySeconds( input ) );
	}
	if( input.Full() || !CanEscalate( input ) || !input.safe || !input.cooldownReady || input.activeCombat || input.retreating ||
		!std::isfinite( input.secondsSinceCombat ) ||
		( input.secondsSinceCombat >= 0.0f && input.secondsSinceCombat < RecoverySeconds( input ) ) ||
		!( input.health >= 0.35f && input.usableAmmo >= 0.15f && estimate.readiness >= 0.40f ) )
	{
		return false;
	}

	const bool progress = input.advancing || input.exploring || input.backtracking || estimate.tempo == Tempo::Traverse;
	switch( event )
	{
		case Event::BuildUp:
			break;
		case Event::Presence:
			return progress && estimate.pressure <= 0.42f && estimate.readiness >= 0.55f &&
				input.health >= 0.40f && input.usableAmmo >= 0.25f && FitsBudget( input, input.wandererWeight );
		case Event::Wanderer:
			return progress && ( input.backtracking || estimate.tempo != Tempo::Explore ) &&
				estimate.pressure <= 0.28f && estimate.readiness >= 0.62f &&
				input.health >= 0.45f && input.usableAmmo >= 0.30f && FitsBudget( input, input.wandererWeight );
		case Event::Reinforcement: // Groups have separate mid-fight checks in Schedule.
			return false;
		case Event::Quiet:
			break;
	}
	return false;
}

}

// Recheck a pending event against the latest observations without drawing again.
inline bool EventAllowed( Event event, const Inputs& input )
{
	return detail::Allowed( event, input, Assess( input ) );
}

// The caller provides a random fraction in [0, 1) for a fresh opportunity.
inline Event Choose( const Inputs& input, float roll, Event previous = Event::Quiet )
{
	if( !( roll >= 0.0f && roll < 1.0f ) )
	{
		return Event::Quiet;
	}

	struct Choice
	{
		Event event;
		float weight;
	};
	Choice candidates[] = {
		{ Event::Quiet, 0.60f },
		{ Event::BuildUp, 0.18f },
		{ Event::Presence, 0.45f },
		{ Event::Wanderer, 0.50f }
	};
	const Estimate estimate = Assess( input );
	if( estimate.tempo == Tempo::Explore ) candidates[1].weight = 0.65f;
	if( RecoverySeconds( input ) <= 5 )
	{
		candidates[0].weight = 0.10f;
		candidates[1].weight = 0.24f;
		candidates[2].weight = 1.25f;
	}
	// Chapter identity changes the odds. A clean streak can still change the mood.
	if( input.phase == Phase::Immersion )
	{
		candidates[0].weight = 0.95f;
		candidates[1].weight = 0.75f;
	}
	else if( input.phase == Phase::Invasion || input.phase == Phase::Labs )
	{
		const bool early = input.phase == Phase::Invasion;
		candidates[0].weight += early ? 0.35f : 0.15f;
		candidates[1].weight += early ? 1.05f : 0.65f;
		candidates[3].weight *= early ? 0.35f : 0.65f;
	}
	else if( input.phase == Phase::Survival )
	{
		candidates[0].weight += input.pooled < 0.18f ? 0.55f : 0.10f;
		candidates[2].weight *= 1.20f;
	}
	float total = 0.0f;
	for( Choice& candidate : candidates )
	{
		if( !detail::Allowed( candidate.event, input, estimate ) )
		{
			candidate.weight = 0.0f;
		}
		else if( candidate.event != Event::Quiet && candidate.event == previous )
		{
			candidate.weight *= 0.25f;
		}
		total += candidate.weight;
	}

	float pick = roll * total;
	for( const Choice& candidate : candidates )
	{
		if( pick < candidate.weight )
		{
			return candidate.event;
		}
		pick -= candidate.weight;
	}
	return Event::Quiet;
}

}
