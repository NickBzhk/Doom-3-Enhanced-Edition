// SPDX-License-Identifier: GPL-3.0-or-later
namespace director
{
#include "doors.h"
}

using director::DoorOpener;
using director::LiveDoorHold;
using director::OpeningAttack;
using director::RetreatRefugeSpacing;

static_assert( OpeningAttack( -1, true, true, true ) == DoorOpener::Wait, "An unconfirmed opening cannot fire" );
static_assert( OpeningAttack( 0, false, false, false ) == DoorOpener::Stock, "Melee wakes on native opening" );
static_assert( OpeningAttack( 99, true, true, false ) == DoorOpener::Wait, "The player gets an opening cue" );
static_assert( OpeningAttack( 100, true, true, false ) == DoorOpener::Missile, "Fire when the path first clears" );
static_assert( OpeningAttack( 100, true, false, true ) == DoorOpener::Stock, "An obstructed open doorway falls back safely" );
static_assert( OpeningAttack( 649, true, false, false ) == DoorOpener::Wait, "Moving leaves get a bounded clearance window" );
static_assert( OpeningAttack( 650, true, false, false ) == DoorOpener::Stock, "The staged imp cannot wait behind a mover indefinitely" );

static_assert( LiveDoorHold( 0, 14000 ), "The initial hold starts within the watchdog" );
static_assert( LiveDoorHold( 9000, 5000 ), "A hold can outlast the old eight-second window" );
static_assert( !LiveDoorHold( 14000, 0 ), "The watchdog expires on schedule" );
static_assert( !LiveDoorHold( 9000, 6000 ), "A follow-up stage cannot extend the watchdog" );
static_assert( !LiveDoorHold( -1, 14000 ), "Reject an invalid restored clock" );

static_assert( RetreatRefugeSpacing( 72 * 72, 112 * 112 ), "A short refuge still gives room to back away" );
static_assert( RetreatRefugeSpacing( 112 * 112, 176 * 176 ), "A longer refuge still qualifies" );
static_assert( !RetreatRefugeSpacing( 40 * 40, 176 * 176 ), "A refuge must be beyond the arrival radius" );
static_assert( !RetreatRefugeSpacing( 72 * 72, 111 * 111 ), "Do not direct the player back into the held doorway" );

int main() {}
