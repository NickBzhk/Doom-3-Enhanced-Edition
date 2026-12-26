// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <string_view>

namespace director
{
namespace supply
{
// Approximate effective damage, used for both encounter cost and conversions.
// Choosing a different finisher or missing a shot never changes the allowance.
constexpr int MaxCredit = 1200;
constexpr int CostPerWeight = 35;

inline int EstimateCost( std::string_view type )
{
	if( type == "monster_demon_revenant" ) return 272;
	if( type == "monster_zombie_commando" ) return 170;
	if( type == "monster_demon_mancubus" ) return 1000;
	if( type == "monster_demon_pinky" ) return 200;
	if( type == "monster_flying_cacodemon" ) return 170;
	if( type == "monster_demon_imp" || type == "monster_demon_wraith" ) return 120;
	return 80;
}

struct Account
{
	int credit = 0;
	int offset = 0;

	void Omit( int weight )
	{
		offset = std::min( MaxCredit, offset + weight * CostPerWeight );
	}

	void Deliver( int cost )
	{
		const int saved = std::min( offset, cost );
		offset -= saved;
		credit = std::min( MaxCredit, credit + cost - saved );
	}
};

struct Box
{
	const char* type;
	const char* stat;
	int cost;
	int maxExtra;
};

// Limit each box independently so a single pickup cannot absorb a whole chapter.
constexpr Box Boxes[] = {
	{ "ammo_bullets_small", "ammo_bullets", 10, 6 },
	{ "ammo_bullets_large", "ammo_bullets", 10, 12 },
	{ "ammo_shells_small", "ammo_shells", 80, 4 },
	{ "ammo_shells_large", "ammo_shells", 80, 6 },
	{ "ammo_clip_small", "ammo_clip", 8, 12 },
	{ "ammo_clip_large", "ammo_clip", 8, 20 },
	{ "ammo_cells_small", "ammo_cells", 15, 12 },
	{ "ammo_cells_large", "ammo_cells", 15, 20 },
	{ "ammo_belt_small", "ammo_belt", 18, 15 },
	{ "ammo_grenade_small", "ammo_grenades", 120, 2 },
	{ "ammo_rockets_small", "ammo_rockets", 150, 2 },
	{ "ammo_rockets_large", "ammo_rockets", 150, 3 }
};

inline const Box* FindBox( std::string_view type )
{
	for( const Box& box : Boxes )
		if( type == box.type ) return &box;
	return nullptr;
}

inline bool ResponseBox( const Box& box, int creditBefore, bool used )
{
	return !used && creditBefore == 0 && std::string_view( box.type ).find( "_large" ) != std::string_view::npos;
}

inline int DamagePerRound( std::string_view stat )
{
	for( const Box& box : Boxes )
		if( stat == box.stat ) return box.cost;
	return stat == "ammo_bfg" ? 300 : 0;
}

inline int Extra( const Box& box, int credit, int afterPickup, int limit )
{
	if( afterPickup < 0 || afterPickup >= limit || credit <= 0 ) return 0;
	return std::min( { box.maxExtra, limit - afterPickup, credit / box.cost } );
}
}
}
