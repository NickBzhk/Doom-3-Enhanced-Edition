// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace director
{
// The same version gate covers scheduling, imported worlds and retry memory.
constexpr int PilotVersion = 8;
constexpr char CampaignKey[] = "dir_v8_campaign";

// In base/def/maps.def order. Never enable a campaign by filename prefix alone.
constexpr const char* Chapters[] = {
	"mars_city1", "mc_underground", "mars_city2", "admin",
	"alphalabs1", "alphalabs2", "alphalabs3", "alphalabs4", "enpro",
	"commoutside", "comm1", "recycling1", "recycling2", "monorail",
	"delta1", "delta2a", "delta2b", "delta3", "delta4", "hell1",
	"delta5", "cpu", "cpuboss", "site3", "caverns1", "caverns2", "hellhole"
};
constexpr int ChapterCount = sizeof( Chapters ) / sizeof( Chapters[0] );

constexpr bool CurrentPilot( int version, int mode, int chapter )
{
	return version == PilotVersion && ( mode == 1 || mode == 2 ) && chapter > 0 && chapter <= ChapterCount;
}

constexpr bool CanImportDelta( int version, int mode, int chapter, int run )
{
	return version == 7 && mode == 2 && chapter == 18 && run > 0;
}

enum class Phase { Protected, Immersion, Invasion, Labs, Midgame, Survival };

inline Phase ChapterPhase( int chapter, int localWins )
{
	if( chapter < 1 || chapter > ChapterCount || chapter == 19 || chapter == 23 || chapter == 27 )
		return Phase::Protected;
	if( chapter == 1 || ( chapter == 2 && !localWins ) ) return Phase::Immersion;
	if( chapter <= 4 ) return Phase::Invasion;
	if( chapter <= 8 ) return Phase::Labs;
	return chapter <= 18 ? Phase::Midgame : Phase::Survival;
}

inline bool CombatChapter( Phase phase )
{
	return phase != Phase::Protected && phase != Phase::Immersion;
}

inline bool Adjacent( int chapter, int previous, int mode, int previousMode )
{
	return chapter > 1 && chapter <= ChapterCount && previous == chapter - 1 && mode > 0 && mode == previousMode;
}

// Preserve an independent sequence per chapter when reloading an earlier exit.
inline unsigned ChapterDraw( unsigned seed, unsigned chapter, unsigned portal = 0 )
{
	unsigned x = seed ^ ( chapter * 0x9e3779b9u ) ^ portal;
	x = ( x ^ ( x >> 16 ) ) * 0x7feb352du;
	x = ( x ^ ( x >> 15 ) ) * 0x846ca68bu;
	return x ^ ( x >> 16 );
}

inline int ChapterSeed( unsigned seed, unsigned chapter )
{
	return ChapterDraw( seed, chapter ) & 0x7fffffffu;
}
}
