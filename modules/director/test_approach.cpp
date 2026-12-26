// SPDX-License-Identifier: GPL-3.0-or-later
namespace director
{
#include "approach.h"
}

using director::ApproachRank;
using director::ForwardApproachExit;

static_assert( ForwardApproachExit( 200, 340 ), "A nearby forward exit can turn off the current heading" );
static_assert( ForwardApproachExit( -4, 28 ), "An adjacent portal can still straddle the viewpoint" );
static_assert( !ForwardApproachExit( -30, 32 ), "Do not revisit a portal the player is leaving behind" );
static_assert( !ForwardApproachExit( 180, 480 ), "Do not inspect far peripheral exits" );
static_assert( !ForwardApproachExit( 620, 650 ), "Bound the portal search distance" );

static_assert( ApproachRank( 224, 240, 0, 300 ) > ApproachRank( 480, 500, 0, 550 ),
	"A stationary player benefits from the nearer approach" );
static_assert( ApproachRank( 480, 500, 256, 550 ) > ApproachRank( 224, 240, 256, 300 ),
	"Sprint lead should outrank a hint the player can quickly overrun" );
static_assert( ApproachRank( 420, 450, 200, 490 ) > ApproachRank( 420, 450, 200, 800 ),
	"Prefer the shorter real walking route for the same lead" );
static_assert( ApproachRank( 420, 450, 200, 490 ) > ApproachRank( 420, 620, 200, 490 ),
	"Prefer a direct approach over a far lateral offset" );

int main() {}
