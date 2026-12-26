// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>

namespace director
{
inline constexpr char SetupVisualMod[] = "mod_D3HDP_Lite";

inline bool BaseGameDirectory( const std::string& name )
{
	return name.empty() || name == "base";
}

inline bool SetupVisualDirectory( const std::filesystem::path& directory, bool writableProfile )
{
	std::error_code error;
	std::filesystem::directory_iterator item( directory, error );
	if( error == std::errc::no_such_file_or_directory ) return !writableProfile;
	if( error ) return false;

	for( const std::filesystem::directory_iterator end; item != end; item.increment( error ) )
	{
		const auto name = item->path().filename().u8string();
		const bool directoryEntry = item->is_directory( error );
		if( error ) return false;
		if( directoryEntry )
		{
			if( name == "generated" ) continue;
			if( writableProfile &&
				( name == "textures" || name == "materials" || name == "models" ||
				  name == "env" || name == "skins" || name == "savegame" ||
				  name == "screenshots" || name == "demos" ) ) continue;
		}
		else if( writableProfile &&
			( name == "D3BFGConfig.cfg" || name == "consoleHistory.txt" ||
			  name == "qconsole.log" || name == "director.log" || name == "director-retry.bin" ||
			  name == "director-retry.bin.tmp" || name == ".DS_Store" ) ) continue;
		return false;
	}
	return !error;
}

inline bool OriginalCampaignContent( const std::string& game, const std::string& gameBase,
	const std::filesystem::path& basePath, const std::filesystem::path& savePath )
{
	if( !BaseGameDirectory( gameBase ) ) return false;
	if( BaseGameDirectory( game ) ) return true;
	if( game != SetupVisualMod ) return false;

	// Setup mounts visual layers in the game profile and keeps the engine's
	// generated textures in its own resource view. An arbitrary mod with the
	// same name can still replace gameplay data, so check both search roots.
	std::error_code error;
	if( !std::filesystem::equivalent( basePath, savePath / "HD Runtime", error ) ) return false;
	return SetupVisualDirectory( basePath / game, false ) && SetupVisualDirectory( savePath / game, true );
}
}
