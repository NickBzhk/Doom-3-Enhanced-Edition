// SPDX-License-Identifier: GPL-3.0-or-later
// The legacy checkpoint importer belongs to the retained v4/v5 helpers.
// Distinguish checkpoint sources in diagnostics without recording custom slot names.
static bool loadingDelta = false;
static const char* loadingSlot = "unknown";

void LoadingSlot( const char* slot )
{
	loadingDelta = !idStr::Icmp( slot, "deltaexport" );
	loadingSlot = IsAutosave( slot ) ? "automatic" : IsQuickSave( slot ) ? "quick" : "manual";
}

static int Chapter()
{
	const char* name = gameLocal.GetMapName();
	if( idStr::Icmpn( name, "maps/game/", 10 ) ) return 0;
	for( int i = 0; i < ChapterCount; ++i )
		if( !idStr::Icmp( name + 10, Chapters[i] ) ) return i + 1;
	return 0;
}

static Phase CurrentPhase( const idDict& s )
{
	return ChapterPhase( s.GetInt( CampaignKey ), s.GetInt( "dir_authored" ) );
}

// Only permanent facts and slow observations cross a map boundary. In particular,
// a plan, spent weight, actor, door, active power and local timers never travel.
static void CopyMemory( const idDict& from, idDict& to )
{
	const char* fields[] = { "dir_experience", "dir_wins", "dir_clean", "dir_last_type",
		"dir_next_flow", "dir_fatigue", "dir_baseline", "dir_barrel_kills", "dir_supply",
		"dir_seed", "dir_run", "dir_last", "dir_variant" };
	for( auto key : fields )
		if( from.FindKey( key ) ) to.Set( key, from.GetString( key ) );
	for( int i = 0; i < from.GetNumKeyVals(); ++i )
	{
		const idKeyValue* pair = from.GetKeyVal( i );
		const idStr& k = pair->GetKey();
		if( !k.IcmpPrefix( "dir_seen_type_" ) || !k.IcmpPrefix( "dir_combat_monster_" ) )
			to.Set( k, pair->GetValue() );
	}
}

static void Carry( idDict& info )
{
	if( !gameLocal.world || Chapter() >= ChapterCount ) return;
	const idDict& s = gameLocal.world->spawnArgs;
	if( const auto* selected = s.FindKey( MenuModeKey ) )
		info.Set( MenuModeKey, selected->GetValue() );
	if( !Running() ) return;
	CopyMemory( s, info );
	info.SetInt( "dir_previous", Chapter() );
	info.SetInt( "dir_previous_mode", s.GetInt( "dir_mode" ) );
	info.SetFloat( "dir_fatigue", std::clamp( 0.35f * s.GetFloat( "dir_fatigue" ) +
		0.65f * s.GetFloat( "dir_strain" ), 0.0f, 1.0f ) );
}

static void BeginChapter( idDict& s, const idDict& info )
{
	const int chapter = Chapter();
	const bool carried = Adjacent( chapter, info.GetInt( "dir_previous" ), s.GetInt( "dir_mode" ),
		info.GetInt( "dir_previous_mode" ) ) && info.GetInt( "dir_run" ) > 0;
	if( carried ) CopyMemory( info, s );
	else
	{
		// A fixed comparison seed must never merge the retries of two new games.
		const int run = ChapterSeed( static_cast<unsigned>( Sys_Microseconds() ), static_cast<unsigned>( ::time( NULL ) ) ) | 1;
		s.SetInt( "dir_run", run );
		s.SetInt( "dir_seed", seed.GetInteger() ? seed.GetInteger() : run );
	}
	s.SetInt( CampaignKey, chapter );
	s.SetInt( "dir_random", ChapterSeed( s.GetInt( "dir_seed" ), chapter ) );
	s.SetFloat( "dir_mastery", s.GetFloat( "dir_experience" ) );
	const float fatigue = s.GetFloat( "dir_fatigue" );
	s.SetFloat( "dir_strain", fatigue );
	const int rest = OpeningRest( fatigue );
	s.SetInt( "dir_ready", gameLocal.time + rest );
	s.SetInt( "dir_opening", gameLocal.time + rest );
	Log( "chapter map=%s carried=%d mastery=%.2f wins=%d clean=%d strain=%.2f opening=%d last=%s credit=%d chapter=%d run=%d seedBase=%d",
		gameLocal.GetMapName(), carried, s.GetFloat( "dir_mastery" ), s.GetInt( "dir_wins" ),
		s.GetInt( "dir_clean" ), fatigue, rest, s.GetString( "dir_last_type", "-" ), s.GetInt( "dir_supply" ),
		chapter, s.GetInt( "dir_run" ), s.GetInt( "dir_seed" ) );
}
