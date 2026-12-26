// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#ifdef RBDOOM_DIRECTOR
#include "campaign_content.h"
#endif

namespace director
{
inline constexpr const char* MenuModeKey = "dir_menu_mode";
inline constexpr const char* MenuAutosave = "director_autosave";
inline constexpr const char* MenuQuickSave = "director_quick";

#ifdef RBDOOM_DIRECTOR
inline bool CampaignDataAvailable()
{
	const idStr game = cvarSystem->GetCVarString( "fs_game" );
	const idStr gameBase = cvarSystem->GetCVarString( "fs_game_base" );
	return OriginalCampaignContent( !game.Icmp( "base" ) ? "base" : game.c_str(),
		!gameBase.Icmp( "base" ) ? "base" : gameBase.c_str(),
		std::filesystem::u8path( cvarSystem->GetCVarString( "fs_basepath" ) ),
		std::filesystem::u8path( cvarSystem->GetCVarString( "fs_savepath" ) ) );
}

inline bool CampaignMenuAvailable()
{
	return !common->IsMultiplayer() && CampaignDataAvailable();
}

#endif

inline bool IsAutosave( const idStr& slot )
{
#ifdef RBDOOM_DIRECTOR
	if( !slot.Icmp( MenuAutosave ) ) return true;
#endif
	return !slot.Icmp( "autosave" );
}

inline bool IsQuickSave( const idStr& slot )
{
#ifdef RBDOOM_DIRECTOR
	if( !slot.Icmp( MenuQuickSave ) ) return true;
#endif
	return !slot.Icmp( "quick" );
}

inline bool HasRoomForManualSave( const saveGameDetailsList_t& saves )
{
	bool classicAuto = false;
#ifdef RBDOOM_DIRECTOR
	bool directorAuto = false;
#endif
	for( int i = 0; i < saves.Num(); ++i )
	{
		classicAuto |= !saves[i].slotName.Icmp( "autosave" );
#ifdef RBDOOM_DIRECTOR
		directorAuto |= !saves[i].slotName.Icmp( MenuAutosave );
#endif
	}
	int reserved = classicAuto ? 0 : 1;
#ifdef RBDOOM_DIRECTOR
	if( CampaignMenuAvailable() && !directorAuto ) ++reserved;
#endif
	return saves.Num() + reserved < MAX_SAVEGAMES;
}
}
