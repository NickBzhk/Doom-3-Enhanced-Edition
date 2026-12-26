// SPDX-License-Identifier: GPL-3.0-or-later

// Election is bounded. The first attempts favour a distinctive lead and later
// attempts release that preference if the actual hull or route did not fit.
static const char* PickType( const idDict& state, const Inputs& in, const Schedule& plan, bool portalOnly = false, const char* replacing = NULL )
{
	enum Role { Imp, Maggot, Wraith, Zombie, Pinky, Flyer, Revenant, Commando, Mancubus };
	auto ranged = []( Role role ) { return role == Imp || role == Flyer || role == Revenant || role == Mancubus; };
	struct Candidate
	{
		const char* type;
		Role role;
		int frequency;
	};
	constexpr Candidate roster[] = {
		{ "monster_demon_imp", Imp, 4 },
		{ "monster_demon_maggot", Maggot, 4 },
		{ "monster_demon_wraith", Wraith, 5 },
		{ "monster_zombie_fat", Zombie, 2 },
		{ "monster_zombie_maint_bald", Zombie, 1 },
		{ "monster_zombie_maint_skinny", Zombie, 1 },
		{ "monster_zombie_maint_nojaw", Zombie, 1 },
		{ "monster_zombie_labcoat_neckstump", Zombie, 1 },
		{ "monster_zombie_labcoat_skinny", Zombie, 1 },
		{ "monster_demon_pinky", Pinky, 7 },
		{ "monster_flying_cacodemon", Flyer, 6 },
		{ "monster_demon_revenant", Revenant, 8 },
		{ "monster_zombie_commando", Commando, 6 },
		{ "monster_demon_mancubus", Mancubus, 3 }
	};
	const bool lead = !plan.delivered && ( plan.Wave() || in.arena || in.escort || replacing );
	const int reserve = plan.Wave() && !plan.boosted ? 3 * Max( 0, plan.target - plan.delivered - 1 ) : 0;
	const char* last = state.GetString( "dir_last_type" );
	bool leadRanged = false;
	if( plan.delivered == 1 )
		for( const Candidate& c : roster )
			if( !idStr::Icmp( last, c.type ) ) leadRanged = ranged( c.role );
	int weights[ARRAY_COUNT( roster )] = {};
	int best = -1;
	unsigned total = 0;
	for( unsigned i = 0; i < ARRAY_COUNT( roster ); ++i )
	{
		const Candidate& c = roster[i];
		const int cost = RoleCost( c.type );
		if( replacing && ( cost <= Weight( replacing ) || !idStr::Icmp( replacing, c.type ) ) ) continue;
		const bool heavy = c.role >= Pinky;
		const bool seen = state.GetBool( va( "dir_seen_type_%s", c.type ) );
		const bool supported = in.arena || in.escort || in.healing;
		const char* reject = !seen ? "introduction" :
			( plan.boosted && ( c.role == Flyer || c.role == Mancubus ) ) ? "melee" :
			( plan.exterior && ( c.role == Zombie || c.role == Mancubus ) ) ? "crossing" :
			( c.role == Mancubus && ( !lead || !in.arena || in.heavy || in.firepower < in.rangedNeed + 2200 ) ) ? "arena" :
			( heavy && !plan.boosted && ( in.health < 0.75f || in.usableAmmo < 0.35f ||
				in.firepower < 1.25f * ( in.rangedNeed + supply::EstimateCost( c.type ) ) ) ) ? "resources" :
			( cost > in.wandererWeight || !detail::FitsBudget( in, cost + reserve ) ) ? "budget" :
			( portalOnly && !CanSummon( c.type ) ) ? "portal" :
			( heavy && !ActorAas( c.type ) ) ? "navigation" : NULL;
		if( reject )
		{
			if( heavy && lead && !plan.attempts ) Log( "candidate type=%s reject=%s", c.type, reject );
			continue;
		}
		const bool leadRole = heavy && ( lead || plan.boosted ) && plan.attempts < 2;
		const bool repeat = !idStr::Icmp( last, c.type );
		const bool aerial = plan.exterior && !plan.attempts && c.role == Flyer;
		const int tier = ( repeat ? 0 : 4 ) + ( leadRole ? 2 : 0 ) + int( aerial );
		if( tier < best ) continue;
		if( tier > best )
		{
			for( int& weight : weights ) weight = 0;
			best = tier;
			total = 0;
		}
		weights[i] = c.frequency * ( heavy && supported ? 2 : 1 ) * plan.PairWeight( in, leadRanged, ranged( c.role ) );
		total += weights[i];
	}
	if( !total ) return NULL;
	unsigned pick = ( static_cast<unsigned>( plan.random ) >> 8 ) % total;
	for( unsigned i = 0; i < ARRAY_COUNT( roster ); ++i )
	{
		if( pick < static_cast<unsigned>( weights[i] ) ) return roster[i].type;
		pick -= weights[i];
	}
	return NULL;
}
