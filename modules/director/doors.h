// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Included within namespace director.
constexpr int LOCKDOWN_MS = 14000;
constexpr int AMBUSH_MUZZLE_WAIT = 650;
constexpr float REFUGE_MIN_TRAVEL = 72.0f;
constexpr float REFUGE_DOOR_CLEARANCE = 112.0f;
constexpr float REFUGE_REACHED = 40.0f;

enum class DoorOpener { Wait, Stock, Missile };

constexpr DoorOpener OpeningAttack( int elapsed, bool imp, bool clearShot, bool fullyOpen )
{
	if( elapsed < 0 ) return DoorOpener::Wait;
	if( !imp ) return DoorOpener::Stock;
	if( elapsed < 100 ) return DoorOpener::Wait;
	if( clearShot ) return DoorOpener::Missile;
	return fullyOpen || elapsed >= AMBUSH_MUZZLE_WAIT ? DoorOpener::Stock : DoorOpener::Wait;
}

constexpr bool LiveDoorHold( int elapsed, int remaining )
{
	return elapsed >= 0 && elapsed < LOCKDOWN_MS && remaining > 0 && remaining <= LOCKDOWN_MS - elapsed;
}

constexpr bool RetreatRefugeSpacing( float travelSquared, float doorDistanceSquared )
{
	return travelSquared >= REFUGE_MIN_TRAVEL * REFUGE_MIN_TRAVEL &&
		doorDistanceSquared >= REFUGE_DOOR_CLEARANCE * REFUGE_DOOR_CLEARANCE;
}
