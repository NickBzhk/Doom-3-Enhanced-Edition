/*
===========================================================================

Doom 3 BFG Edition GPL Source Code
Copyright (C) 1993-2012 id Software LLC, a ZeniMax Media company.

This file is part of the Doom 3 BFG Edition GPL Source Code ("Doom 3 BFG Edition Source Code").

Doom 3 BFG Edition Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 BFG Edition Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 BFG Edition Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 BFG Edition Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 BFG Edition Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/
#include "precompiled.h"
#pragma hdrstop
#include "../Game_local.h"
#ifdef RBDOOM_DIRECTOR
#include "../../../modules/director/menu.h"
#endif

const static int NUM_SETTING_OPTIONS = 8;
extern idCVar g_nightmare;
extern idCVar g_roeNightmare;
extern idCVar g_leNightmare;
extern idCVar g_skill;
/*
========================
idMenuScreen_Shell_Difficulty::Initialize
========================
*/
void idMenuScreen_Shell_Difficulty::Initialize( idMenuHandler* data )
{
	idMenuScreen::Initialize( data );

	if( data != NULL )
	{
		menuGUI = data->GetGUI();
	}

	SetSpritePath( "menuDifficulty" );

	options = new( TAG_SWF ) idMenuWidget_DynamicList();
	options->SetNumVisibleOptions( NUM_SETTING_OPTIONS );
	options->SetSpritePath( GetSpritePath(), "info", "options" );
	options->SetWrappingAllowed( true );
	AddChild( options );

	idMenuWidget_Help* const helpWidget = new( TAG_SWF ) idMenuWidget_Help();
	helpWidget->SetSpritePath( GetSpritePath(), "info",  "helpTooltip" );
	AddChild( helpWidget );


	while( options->GetChildren().Num() < NUM_SETTING_OPTIONS )
	{
		idMenuWidget_Button* const buttonWidget = new( TAG_SWF ) idMenuWidget_Button();
		buttonWidget->AddEventAction( WIDGET_EVENT_PRESS ).Set( WIDGET_ACTION_PRESS_FOCUSED, options->GetChildren().Num() );
		buttonWidget->Initialize( data );

		buttonWidget->RegisterEventObserver( helpWidget );
		options->AddChild( buttonWidget );
	}
	options->Initialize( data );

	btnBack = new( TAG_SWF ) idMenuWidget_Button();
	btnBack->Initialize( data );
	btnBack->SetLabel( "#str_02207" );
	btnBack->SetSpritePath( GetSpritePath(), "info", "btnBack" );
	btnBack->AddEventAction( WIDGET_EVENT_PRESS ).Set( WIDGET_ACTION_GO_BACK );

	AddChild( btnBack );

	options->AddEventAction( WIDGET_EVENT_SCROLL_DOWN ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_SCROLL_DOWN_START_REPEATER_VARIABLE, WIDGET_EVENT_SCROLL_DOWN ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_UP ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_SCROLL_UP_START_REPEATER_VARIABLE, WIDGET_EVENT_SCROLL_UP ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_DOWN_RELEASE ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_STOP_REPEATER, WIDGET_EVENT_SCROLL_DOWN_RELEASE ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_UP_RELEASE ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_STOP_REPEATER, WIDGET_EVENT_SCROLL_UP_RELEASE ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_DOWN_LSTICK ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_SCROLL_DOWN_START_REPEATER_VARIABLE, WIDGET_EVENT_SCROLL_DOWN_LSTICK ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_UP_LSTICK ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_SCROLL_UP_START_REPEATER_VARIABLE, WIDGET_EVENT_SCROLL_UP_LSTICK ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_DOWN_LSTICK_RELEASE ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_STOP_REPEATER, WIDGET_EVENT_SCROLL_DOWN_LSTICK_RELEASE ) );
	options->AddEventAction( WIDGET_EVENT_SCROLL_UP_LSTICK_RELEASE ).Set( new( TAG_SWF ) idWidgetActionHandler( options, WIDGET_ACTION_EVENT_STOP_REPEATER, WIDGET_EVENT_SCROLL_UP_LSTICK_RELEASE ) );
}

void idMenuScreen_Shell_Difficulty::SetOptions( bool campaignModes )
{
	const char* const difficulties[] = { "#str_04089", "#str_04091", "#str_04093", "#str_02357" };
	const char* const difficultyTips[] = { "#str_02358", "#str_02360", "#str_02362", "#str_02364" };
	const char* const modes[] = { "CLASSIC", "DIRECTOR" };
	const char* const* labels = campaignModes ? modes : difficulties;
	const char* const* tips = difficultyTips;
	const int count = campaignModes ? ARRAY_COUNT( modes ) : ARRAY_COUNT( difficulties );
	idList< idList< idStr, TAG_IDLIB_LIST_MENU >, TAG_IDLIB_LIST_MENU > entries;
	for( int i = 0; i < count; ++i )
	{
		entries.Alloc().Append( labels[i] );
		static_cast< idMenuWidget_Button& >( options->GetChildByIndex( i ) ).SetDescription( campaignModes ? "" : tips[i] );
	}
	options->SetListData( entries );
	options->SetViewOffset( 0 );
#ifdef RBDOOM_DIRECTOR
	btnBack->SetLabel( campaignModes ? "#str_00395" : "#str_02207" );
#endif
}

#ifdef RBDOOM_DIRECTOR
void idMenuScreen_Shell_Difficulty::ShowCampaignOptions()
{
	selectingCampaignMode = true;
	SetOptions( true );
	const auto* shell = static_cast< const idMenuHandler_Shell* >( menuData );
	const int index = shell->GetCampaignMode() == 2 ? 1 : 0;
	options->SetViewIndex( index );
	options->SetFocusIndex( index, true );
}

void idMenuScreen_Shell_Difficulty::UpdateModeDescriptions()
{
	auto* list = options->GetSprite();
	if( list == NULL ) return;
	auto* item0 = list->GetScriptObject()->GetSprite( "item0" );
	auto* item1 = list->GetScriptObject()->GetSprite( "item1" );
	if( item0 == NULL || item1 == NULL ) return;

	constexpr int descriptionDepth = 16000;
	const bool laidOut = list->FindDisplayEntry( descriptionDepth ) != NULL;
	if( !selectingCampaignMode )
	{
		if( laidOut )
		{
			list->RemoveDisplayEntry( descriptionDepth );
			list->RemoveDisplayEntry( descriptionDepth + 1 );
			item1->SetYPos( secondOptionY );
		}
		return;
	}

	if( modeDescriptionCharacter == -1 )
	{
		const auto* label = item0->GetScriptObject()->GetNestedText( "label0", "txtVal" );
		if( label == NULL ) return;

		// Add text to this SWF instance using the native button font. No asset
		// override is needed and the original difficulty views share no copy.
		const idSWFEditText style = *label->GetEditText();
		auto* gui = GetSWFObject();
		const int id = gui->GetNumDictionaryEntry();
		auto* def = gui->AddDictionaryEntry( id, SWF_DICT_EDITTEXT )->edittext;
		*def = style;
		def->bounds = swfRect_t( 0.0f, 0.0f, 420.0f, 152.0f );
		def->fontHeight = static_cast< uint16 >( style.fontHeight * 0.62f );
		def->align = SWF_ET_ALIGN_LEFT;
		def->flags = SWF_ET_WORDWRAP | SWF_ET_MULTILINE | SWF_ET_READONLY;
		def->variable.Clear();
		def->initialText.Clear();
		modeDescriptionCharacter = id;
	}

	if( !laidOut )
	{
		secondOptionY = item1->GetYPos();
		const char* descriptions[] = {
			"Experience the original campaign with its handcrafted enemy encounters.",
			"A more challenging and unpredictable campaign. An adaptive Director creates additional encounters, ambushes and reinforcements based on your performance.\n\nRecommended for experienced players."
		};
		for( int i = 0; i < ARRAY_COUNT( descriptions ); ++i )
		{
			auto* entry = list->AddDisplayEntry( descriptionDepth + i, modeDescriptionCharacter );
			entry->textInstance->SetText( descriptions[i] );
			entry->textInstance->SetStrokeInfo( true );
		}
	}
	item1->SetYPos( item0->GetYPos() + 110.0f );
	for( int i = 0; i < 2; ++i )
	{
		auto* row = i == 0 ? item0 : item1;
		auto* description = list->FindDisplayEntry( descriptionDepth + i );
		description->matrix.tx = row->GetXPos() + 18.0f;
		description->matrix.ty = row->GetYPos() + 38.0f;
	}
}
#endif

/*
========================
idMenuScreen_Shell_Difficulty::Update
========================
*/
void idMenuScreen_Shell_Difficulty::Update()
{

	if( menuData != NULL )
	{
		idMenuWidget_CommandBar* cmdBar = menuData->GetCmdBar();
		if( cmdBar != NULL )
		{
			cmdBar->ClearAllButtons();
			idMenuWidget_CommandBar::buttonInfo_t* buttonInfo;
			buttonInfo = cmdBar->GetButton( idMenuWidget_CommandBar::BUTTON_JOY2 );
			if( menuData->GetPlatform() != 2 )
			{
				buttonInfo->label = "#str_00395";
			}
			buttonInfo->action.Set( WIDGET_ACTION_GO_BACK );

			buttonInfo = cmdBar->GetButton( idMenuWidget_CommandBar::BUTTON_JOY1 );
			if( menuData->GetPlatform() != 2 )
			{
				buttonInfo->label = "#str_SWF_SELECT";
			}
			buttonInfo->action.Set( WIDGET_ACTION_PRESS_FOCUSED );
		}
	}

	idSWFScriptObject& root = GetSWFObject()->GetRootObject();
	if( BindSprite( root ) )
	{
		idSWFTextInstance* heading = GetSprite()->GetScriptObject()->GetNestedText( "info", "txtHeading" );
		if( heading != NULL )
		{
#ifdef RBDOOM_DIRECTOR
			heading->SetText( selectingCampaignMode ? "SELECT CAMPAIGN MODE" : "#str_04088" );
#else
			heading->SetText( "#str_04088" );
#endif
			heading->SetStrokeInfo( true, 0.75f, 1.75f );
		}

		idSWFSpriteInstance* gradient = GetSprite()->GetScriptObject()->GetNestedSprite( "info", "gradient" );
		if( gradient != NULL && heading != NULL )
		{
			gradient->SetXPos( heading->GetTextLength() );
		}
	}

	if( btnBack != NULL )
	{
		btnBack->BindSprite( root );
	}

	idMenuScreen::Update();
#ifdef RBDOOM_DIRECTOR
	UpdateModeDescriptions();
	if( selectingCampaignMode ) return;
#endif
	if( !nightmareUnlocked && options )
		options->GetChildByIndex( 3 ).SetState( WIDGET_STATE_DISABLED );
}

/*
========================
idMenuScreen_Shell_Difficulty::ShowScreen
========================
*/
void idMenuScreen_Shell_Difficulty::ShowScreen( const mainMenuTransition_t transitionType )
{
#ifdef RBDOOM_DIRECTOR
	auto* shell = dynamic_cast< idMenuHandler_Shell* >( menuData );
	if( shell && shell->GetCampaignMode() >= 0 )
	{
		ShowCampaignOptions();
	}
	else
	{
		selectingCampaignMode = false;
		SelectInitialDifficulty();
	}
#else
	SelectInitialDifficulty();
#endif
	idMenuScreen::ShowScreen( transitionType );
}

void idMenuScreen_Shell_Difficulty::SelectInitialDifficulty()
{
	SetOptions( false );
	nightmareUnlocked = false;

	idMenuHandler_Shell* shell = dynamic_cast< idMenuHandler_Shell* >( menuData );
	int type = 0;
	if( shell != NULL )
	{
		type = shell->GetNewGameType();
	}

	if( type == 0 )
	{
		nightmareUnlocked = g_nightmare.GetBool();
	}
	else if( type == 1 )
	{
		nightmareUnlocked = g_roeNightmare.GetBool();
	}
	else if( type == 2 )
	{
		nightmareUnlocked = g_leNightmare.GetBool();
	}

	int skill = Max( 0, g_skill.GetInteger() );
	if( !nightmareUnlocked )
	{
		skill = Min( skill, 2 );
	}
	else
	{
		skill = Min( skill, 3 );
	}
	options->SetFocusIndex( skill );
	options->SetViewIndex( options->GetViewOffset() + skill );
}

/*
========================
idMenuScreen_Shell_Difficulty::HideScreen
========================
*/
void idMenuScreen_Shell_Difficulty::HideScreen( const mainMenuTransition_t transitionType )
{
	idMenuScreen::HideScreen( transitionType );
}

static void StartCampaignIntro( idMenuHandler_Shell& shell, int skill )
{
	g_skill.SetInteger( skill );
	switch( shell.GetNewGameType() )
	{
		case 0: shell.ShowDoomIntro(); break;
		case 1: shell.ShowROEIntro(); break;
		case 2: shell.ShowLEIntro(); break;
	}
}

#ifdef RBDOOM_DIRECTOR
class ConfirmCampaignStart : public idSWFScriptFunction_RefCounted
{
public:
	ConfirmCampaignStart( idMenuHandler_Shell& shell, int skill ) : shell( shell ), skill( skill ) {}
	idSWFScriptVar Call( idSWFScriptObject*, const idSWFParmList& ) override
	{
		common->Dialog().ClearDialog( GDM_DELETE_AUTOSAVE );
		if( skill >= 0 ) StartCampaignIntro( shell, skill );
		return idSWFScriptVar();
	}
private:
	idMenuHandler_Shell& shell;
	const int skill;
};

static bool ConfirmCampaignAutosave( idMenuHandler_Shell& shell, int skill )
{
	if( !director::CampaignMenuAvailable() ) return false;
	const char* name = shell.GetCampaignMode() == 2 ? director::MenuAutosave : "autosave";
	const auto& saves = session->GetSaveGameManager().GetEnumeratedSavegames();
	for( int i = 0; i < saves.Num(); ++i )
	{
		if( saves[i].slotName.Icmp( name ) ) continue;
		common->Dialog().AddDialog( GDM_DELETE_AUTOSAVE, DIALOG_ACCEPT_CANCEL,
			new( TAG_SWF ) ConfirmCampaignStart( shell, skill ), new( TAG_SWF ) ConfirmCampaignStart( shell, -1 ), true );
		return true;
	}
	return false;
}
#endif

/*
========================
idMenuScreen_Shell_Difficulty::HandleAction h
========================
*/
bool idMenuScreen_Shell_Difficulty::HandleAction( idWidgetAction& action, const idWidgetEvent& event, idMenuWidget* widget, bool forceHandled )
{

	if( menuData == NULL )
	{
		return true;
	}

	if( menuData->ActiveScreen() != SHELL_AREA_DIFFICULTY )
	{
		return false;
	}

	widgetAction_t actionType = action.GetType();
	const idSWFParmList& parms = action.GetParms();

	switch( actionType )
	{
		case WIDGET_ACTION_SCROLL_VERTICAL_VARIABLE:
		{

			if( parms.Num() == 0 )
			{
				return true;
			}

			if( options == NULL )
			{
				return true;
			}

			int dir = parms[ 0 ].ToInteger();
			int scroll = dir;

			bool nightmareEnabled = nightmareUnlocked;
			int curIndex = options->GetFocusIndex();

			if( ( curIndex + scroll < 0 && !nightmareEnabled ) || ( curIndex + scroll == 3 && !nightmareEnabled ) )
			{
				scroll *= 2;
				options->Scroll( scroll, true );
			}
			else
			{
				options->Scroll( scroll );
			}

			return true;
		}
		case WIDGET_ACTION_GO_BACK:
		{
#ifdef RBDOOM_DIRECTOR
			auto* shell = static_cast< idMenuHandler_Shell* >( menuData );
			if( shell->GetCampaignMode() >= 0 )
			{
				if( selectingCampaignMode )
				{
					shell->SetCampaignMode( -1 );
					menuData->SetNextScreen( SHELL_AREA_CAMPAIGN, MENU_TRANSITION_SIMPLE );
				}
				else
				{
					ShowCampaignOptions();
					Update();
				}
				return true;
			}
#endif
			menuData->SetNextScreen( SHELL_AREA_NEW_GAME, MENU_TRANSITION_SIMPLE );
			return true;
		}
		case WIDGET_ACTION_PRESS_FOCUSED:
		{
			if( options == NULL )
			{
				return true;
			}

			int selectionIndex = options->GetViewIndex();
			if( parms.Num() == 1 )
			{
				selectionIndex = parms[0].ToInteger();
			}

#ifdef RBDOOM_DIRECTOR
			if( selectingCampaignMode )
			{
				if( selectionIndex == 0 || selectionIndex == 1 )
				{
					static_cast< idMenuHandler_Shell* >( menuData )->SetCampaignMode( selectionIndex == 1 ? 2 : 0 );
					selectingCampaignMode = false;
					SelectInitialDifficulty();
					Update();
				}
				return true;
			}
#endif
			if( selectionIndex < 0 || selectionIndex > 3 || ( selectionIndex == 3 && !nightmareUnlocked ) )
			{
				return true;
			}

			if( options->GetFocusIndex() != selectionIndex )
			{
				options->SetFocusIndex( selectionIndex );
				options->SetViewIndex( options->GetViewOffset() + selectionIndex );
			}

			auto* shell = dynamic_cast< idMenuHandler_Shell* >( menuData );
			if( shell != NULL )
			{
#ifdef RBDOOM_DIRECTOR
				if( ConfirmCampaignAutosave( *shell, selectionIndex ) ) return true;
#endif
				StartCampaignIntro( *shell, selectionIndex );
			}

			return true;
		}
	}

	return idMenuWidget::HandleAction( action, event, widget, forceHandled );
}