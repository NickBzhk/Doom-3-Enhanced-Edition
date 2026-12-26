// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace director
{
// An unseen pursuer may lose its influence on pacing, never its population slot.
// Track accumulated approach, not small fluctuations in a single sample.
struct Pursuit
{
	int lastEvidence;
	float distance;
	bool remote;

	void Sample( int now, float range, bool contact, float approach = -1 )
	{
		// The engine supplies displacement of the actor toward the current
		// player position. Pacing back and forth cannot revive a stuck pursuer.
		const bool closing = approach < 0 ? distance - range >= 64.0f : approach >= 64.0f;
		if( contact || range < 512.0f || closing )
		{
			distance = range;
			lastEvidence = now;
			remote = false;
			return;
		}
		if( range > distance ) distance = range;
		if( range >= 640.0f && now - lastEvidence >= 12000 ) remote = true;
	}
};
}
