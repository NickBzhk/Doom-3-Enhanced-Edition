// SPDX-License-Identifier: GPL-3.0-or-later
#include "campaign_content.h"

#include <cassert>
#include <fstream>

int main( int argc, char** argv )
{
	namespace fs = std::filesystem;
	using director::OriginalCampaignContent;
	using director::SetupVisualMod;
	assert( argc == 2 );
	const auto profile = fs::path( argv[1] ) / "content-fixture";
	assert( fs::create_directory( profile ) );
	const auto runtime = profile / "HD Runtime";
	fs::create_directories( runtime / SetupVisualMod / "generated" );
	const auto overlay = profile / SetupVisualMod;
	for( const char* layer : { "textures", "materials", "models", "skins", "env", "savegame" } )
		fs::create_directories( overlay / layer );
	std::ofstream( overlay / "D3BFGConfig.cfg" ).put( '\n' );

	assert( OriginalCampaignContent( "", "", runtime, profile ) );
	assert( OriginalCampaignContent( SetupVisualMod, "", runtime, profile ) );
	assert( !OriginalCampaignContent( SetupVisualMod, "", profile, profile ) );
	assert( !OriginalCampaignContent( "different_mod", "", runtime, profile ) );
	assert( !OriginalCampaignContent( SetupVisualMod, "different_mod", runtime, profile ) );

	for( const auto& root : { overlay, runtime / SetupVisualMod } )
	{
		for( const char* layer : { "maps", "def", "script" } )
		{
			fs::create_directory( root / layer );
			assert( !OriginalCampaignContent( SetupVisualMod, "", runtime, profile ) );
			fs::remove( root / layer );
		}
		std::ofstream( root / "override.pk4" ).put( '\n' );
		assert( !OriginalCampaignContent( SetupVisualMod, "", runtime, profile ) );
		fs::remove( root / "override.pk4" );
	}
	assert( OriginalCampaignContent( SetupVisualMod, "", runtime, profile ) );
}
