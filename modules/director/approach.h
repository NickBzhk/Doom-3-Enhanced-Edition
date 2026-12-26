// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Included within namespace director. Distances are in world units.
constexpr bool ForwardApproachExit( float ahead, float range )
{
	return range <= 600.0f && ( ahead >= 0.45f * range || ( range <= 32.0f && ahead >= -8.0f ) );
}

constexpr float ApproachRank( float ahead, float range, float eyeAdvance, float walkLength )
{
	const float desired = 224.0f + eyeAdvance;
	const float error = ahead - desired;
	return -( error < 0 ? -error : error ) - 0.4f * ( range - ahead ) - 0.25f * walkLength;
}
