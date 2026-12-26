// SPDX-License-Identifier: GPL-3.0-or-later
// Included by Game_local.cpp. Decisions live in saved spawn dictionaries.
// The retry record and transient geometry hints have separate lifetimes.
#include "pursuit.h"
#include "retry.h"
#include "hooks.h"
#include "schedule.h"
#include "supply.h"
#include "placement.inl"
#include "atmosphere.inl"

namespace director
{
static idCVar mode( "g_director", "0", CVAR_GAME | CVAR_INTEGER, "Campaign pilot: 0 classic, 1 observe, 2 direct", 0, 2 );
static idCVar trace( "g_directorLog", "0", CVAR_GAME | CVAR_BOOL, "Append local encounter decisions to director.log" );
static idCVar starter( "g_directorEnproKit", "0", CVAR_GAME | CVAR_BOOL, "Arm the next direct EnPro pilot start" );
static idCVar importDelta( "g_directorImportDelta", "0", CVAR_GAME | CVAR_BOOL, "Adopt a copied Director 7 Delta Labs Sector 3 checkpoint once" );
static idCVar seed( "g_directorSeed", "0", CVAR_GAME | CVAR_INTEGER, "Pilot seed (zero selects a new seed)" );

static void Log( const char* format, ... )
{
	if( !trace.GetBool() ) return;
	char message[1024];
	va_list args;
	va_start( args, format );
	idStr::vsnPrintf( message, sizeof( message ), format, args );
	va_end( args );
	idFile* file = fileSystem->OpenFileAppend( "director.log", false, "fs_savepath" );
	if( file )
	{
		file->Printf( "%d %s\n", gameLocal.time, message );
		fileSystem->CloseFile( file );
	}
}

static bool Running();
#include "campaign.inl"

static bool Running()
{
	if( !gameLocal.world || common->IsMultiplayer() ) return false;
	const idDict& s = gameLocal.world->spawnArgs;
	return CurrentPilot( s.GetInt( "dir_version" ), s.GetInt( "dir_mode" ), s.GetInt( CampaignKey ) );
}

#include "retry.inl"

static void ResetScouting();

static int Weight( const char* type )
{
	if( idStr::Icmpn( type, "monster_", 8 ) ) return 0;
	if( !idStr::Icmp( type, "monster_demon_trite" ) ) return 1;
	if( !idStr::Icmp( type, "monster_demon_wraith" ) || !idStr::Icmp( type, "monster_flying_cacodemon" ) ) return 4;
	if( !idStr::Icmp( type, "monster_demon_pinky" ) ) return 5;
	return 3;
}

// Preserve the original chapter denominator when extending the roster.
static int RoleCost( const char* type )
{
	if( !idStr::Icmp( type, "monster_demon_revenant" ) ) return 6;
	if( !idStr::Icmp( type, "monster_demon_mancubus" ) ) return 9;
	if( !idStr::Icmp( type, "monster_zombie_commando" ) ) return 4;
	return Weight( type );
}

static bool Scripted( const char* name )
{
	return !name[0] || gameLocal.program.GetDef( &type_entity, va( "$%s", name ), &def_namespace ) != NULL;
}

// Accept only one-shot volumes with one private, dormant teleport target.
// Check raw epairs before inheritance so any new behavior defaults to protected.
static bool Plain( const idDict& args, bool trigger )
{
	for( int i = 0; i < args.GetNumKeyVals(); ++i )
	{
		const idStr& key = args.GetKeyVal( i )->GetKey();
		if( key == "name" || key == "origin" || key == "classname" ) continue;
		if( trigger && ( key == "target" || key == "model" ) ) continue;
		if( !trigger && ( key == "angle" || key == "teleport" || key == "hide" ) ) continue;
		return false;
	}
	return true;
}

#include "supply.inl"
#include "lockdown.inl"
#include "roster.inl"

static float Supplies( idPlayer* player, float* firepower = NULL );
static float Arsenal( idPlayer* player, float supplies );
#include "sequence.inl"

static void Start( idMapFile* map, const idDict& info )
{
	ResetScouting();
	ResetRetryAttempt();
	const bool kit = starter.GetBool();
	starter.SetBool( false );
	if( !map || common->IsMultiplayer() || !gameLocal.world || !Chapter() || !CampaignDataAvailable() ) return;
	idDict& state = gameLocal.world->spawnArgs;
	const int selected = info.GetInt( MenuModeKey, -1 );
	if( selected == 0 || selected == 2 ) state.SetInt( MenuModeKey, selected );
	const int activeMode = selected >= 0 ? selected : mode.GetInteger();
	if( !activeMode ) return;
	state.SetInt( "dir_mode", activeMode );
	state.SetInt( "dir_version", PilotVersion );
	BeginChapter( state, info );
	if( kit && Chapter() == 9 && activeMode == 2 && g_skill.GetInteger() == 2 && info.GetInt( "dir_previous" ) == 0 )
		state.SetBool( "dir_enpro_kit", true );
	int base = 0;
	idDict refs;
	for( int i = 0; i < map->GetNumEntities(); ++i )
	{
		const idDict& a = map->GetEntity( i )->epairs;
		for( int k = 0; k < a.GetNumKeyVals(); ++k )
		{
			const idKeyValue* kv = a.GetKeyVal( k );
			if( kv->GetKey() == "name" || kv->GetKey() == "model" || !kv->GetValue().Length() ) continue;
			refs.SetInt( kv->GetValue(), refs.GetInt( kv->GetValue() ) + 1 );
		}
	}
	MarkLockdownDoors( map, refs );
	MarkSequences( map, refs );
	int optional = 0;
	for( int i = 0; i < map->GetNumEntities(); ++i )
	{
		const idDict& a = map->GetEntity( i )->epairs;
		const char* name = a.GetString( "name" );
		const char* type = a.GetString( "classname" );
		idEntity* ent = name[0] ? gameLocal.FindEntity( name ) : NULL;
		if( !ent ) continue;
		MarkBox( a, ent, type );
		base += Weight( type );
		if( idStr::Icmp( type, "trigger_once" ) || !Plain( a, true ) || refs.GetInt( name ) || Scripted( name ) ) continue;
		const char* target = a.GetString( "target" );
		if( refs.GetInt( target ) != 1 || Scripted( target ) ) continue;
		idMapEntity* actor = map->FindEntity( target );
		if( !actor || !Plain( actor->epairs, false ) || !actor->epairs.GetBool( "teleport" ) ||
			!Weight( actor->epairs.GetString( "classname" ) ) ) continue;
		ent->spawnArgs.Set( "dir_optional", target );
		++optional;
	}
	state.SetInt( "dir_base", base );
	Log( "start mode=%d skill=%d seed=%d weight=%d optional=%d version=%d", activeMode, g_skill.GetInteger(),
		state.GetInt( "dir_random" ), base, optional, PilotVersion );
}

static float Unit( float value ) { return idMath::ClampFloat( 0, 1, value ); }

static float Supplies( idPlayer* player, float* firepower )
{
	idInventory& inv = player->inventory;
	int rounds[AMMO_NUMTYPES] = {};
	int capacity[AMMO_NUMTYPES] = {};
	for( int slot = 0; slot < MAX_WEAPONS; ++slot )
	{
		if( !( inv.weapons & ( 1u << slot ) ) ) continue;
		const char* weapon = player->spawnArgs.GetString( va( "def_weapon%d", slot ) );
		if( !weapon[0] ) continue;
		int amount = 0;
		int ammo = inv.AmmoIndexForWeaponClass( weapon, &amount );
		if( ammo <= 0 || ammo >= AMMO_NUMTYPES || amount <= 0 ) continue;
		if( !capacity[ammo] )
		{
			capacity[ammo] = inv.MaxAmmoForAmmoClass( player, idWeapon::GetAmmoNameForNum( (ammo_t)ammo ) );
			rounds[ammo] = Max( 0, inv.GetInventoryAmmoForType( ammo ) );
		}
		rounds[ammo] += Max( 0, inv.GetClipAmmoForWeapon( slot ) );
	}
	float supplies = 0;
	if( firepower ) *firepower = 0;
	int pools = 0;
	for( int i = 1; i < AMMO_NUMTYPES; ++i )
	{
		if( capacity[i] <= 0 ) continue;
		if( firepower ) *firepower += rounds[i] * supply::DamagePerRound( idWeapon::GetAmmoNameForNum( (ammo_t)i ) );
		supplies += Unit( float( rounds[i] ) / capacity[i] );
		++pools;
	}
	return AmmoReadiness( supplies, pools );
}

#include "combat.inl"

static History ReadHistory( const idDict& s )
{
	History h;
	for( int i = 0; i < 4; ++i ) h.kills[i] = s.GetInt( va( "dir_kill%d", i ), -60000 );
	h.combat = s.GetInt( "dir_combat", -1 );
	h.follow = s.GetBool( "dir_follow" );
	h.mastery = s.GetFloat( "dir_mastery" );
	h.authored = s.GetInt( "dir_authored" );
	return h;
}

void Killed( idAI* ai, idEntity* attacker )
{
	if( !Running() || !attacker || attacker != gameLocal.GetLocalPlayer() || !Weight( ai->GetEntityDefName() ) ) return;
	idDict& s = gameLocal.world->spawnArgs;
	const int now = gameLocal.time;
	bool owned = ai->spawnArgs.GetBool( "director_owned" );
	History h = ReadHistory( s );
	idPlayer* player = gameLocal.GetLocalPlayer();
	RecordKill( ai, player );
	h.Kill( now, owned, BerserkLeft( player ) > 0, s.GetFloat( "dir_damage" ) );
	if( !owned )
	{
		s.SetBool( va( "dir_seen_type_%s", ai->GetEntityDefName() ), true );
		if( !BerserkLeft( player ) )
		{
			const bool clean = ai->spawnArgs.GetBool( "dir_finish_clean" );
			const float experience = s.GetFloat( "dir_experience" );
			const float rating = s.GetFloat( "dir_damage" ) >= 0.20f ? 0.0f : clean ? 1.0f : 0.45f;
			s.SetFloat( "dir_experience", experience + 0.06f * ( rating - experience ) );
			s.SetInt( "dir_wins", s.GetInt( "dir_wins" ) + 1 );
			s.SetInt( "dir_clean", s.GetInt( "dir_clean" ) + int( clean ) );
		}
	}
	s.SetFloat( "dir_mastery", h.mastery );
	s.SetInt( "dir_authored", h.authored );
	if( owned && ai->spawnArgs.GetInt( "dir_group", -1 ) == s.GetInt( "dir_group" ) &&
		now - ai->spawnArgs.GetInt( "dir_birth" ) <= 6500 ) s.SetBool( "dir_fast_clear", true );
	for( int i = 0; i < 4; ++i ) s.SetInt( va( "dir_kill%d", i ), h.kills[i] );
	s.SetInt( "dir_combat", h.combat );
	s.SetBool( "dir_follow", h.follow );
	Log( "kill owned=%d elapsed_since_spawn=%d actor=%d boost=%d", owned,
		owned ? now - ai->spawnArgs.GetInt( "dir_birth" ) : -1, ai->entityNumber, BerserkLeft( player ) );
}

static bool ReplaceOptional( idPlayer* player, idEntity* target, int cost );

bool Rest( idEntity* trigger, idEntity* activator )
{
	if( !Running() || !CombatChapter( CurrentPhase( gameLocal.world->spawnArgs ) ) ) return false;
	if( RestSequence( trigger, activator ) ) return true;
	const char* name = trigger->spawnArgs.GetString( "dir_optional" );
	if( !name[0] || !activator || activator != gameLocal.GetLocalPlayer() ||
		trigger->targets.Num() != 1 || gameLocal.inCinematic ) return false;
	idEntity* target = trigger->targets[0].GetEntity();
	if( !target || idStr::Icmp( name, target->GetName() ) || !target->IsType( idAI::Type ) ||
		!target->IsHidden() || target->targets.Num() || Scripted( name ) || Scripted( trigger->GetName() ) ) return false;
	idDict& s = gameLocal.world->spawnArgs;
	// Keep the authored introduction even if this activation is technically optional.
	if( !s.GetBool( va( "dir_seen_type_%s", target->GetEntityDefName() ) ) ) return false;
	const int cost = Weight( target->GetEntityDefName() );
	idPlayer* player = gameLocal.GetLocalPlayer();
	if( player->health <= 0 || !cost || ( s.GetInt( "dir_saved" ) + cost ) * 10 > s.GetInt( "dir_base" ) ) return false;
	const float supplies = Supplies( player );
	if( player->health >= 40 && s.GetFloat( "dir_damage" ) < 0.45f &&
		( ( supplies >= ThinReserve && Arsenal( player, supplies ) >= 0.25f ) || BerserkLeft( player ) > 0 ) )
		return ReplaceOptional( player, target, cost );
	Log( "rest trigger=%s cost=%d mode=%d", trigger->GetName(), cost, s.GetInt( "dir_mode" ) );
	if( s.GetInt( "dir_mode" ) != 2 ) return false;
	CreditOmission( s, cost );
	// Leave the hidden actor intact. The trigger still runs its own one-shot cleanup.
	return true;
}

static const char* Label( Event event )
{
	switch( event )
	{
		case Event::BuildUp: return "cue";
		case Event::Presence: return "presence";
		case Event::Wanderer: return "wanderer";
		case Event::Reinforcement: return "reinforcement";
		default: return "quiet";
	}
}

static const char* const Kit[] = { "weapon_shotgun", "weapon_machinegun", "weapon_chaingun" };

static void ReportInventory( idPlayer* player )
{
	if( !player || !trace.GetBool() ) return;
	for( const char* weapon : Kit )
	{
		const int slot = player->SlotForWeapon( weapon );
		const bool equipped = OwnsWeapon( player, slot );
		int cost = 0;
		const int ammo = equipped ? player->inventory.AmmoIndexForWeaponClass( weapon, &cost ) : -1;
		Log( "inventory type=%s owned=%d reserve=%d clip=%d", weapon, equipped,
			ammo > 0 ? player->inventory.GetInventoryAmmoForType( ammo ) : 0,
			equipped ? player->inventory.GetClipAmmoForWeapon( slot ) : 0 );
	}
}

static void Restored( idMapFile* map )
{
	ResetScouting();
	const char* slot = loadingSlot;
	loadingSlot = "unknown";
	starter.SetBool( false );
	const bool adopt = importDelta.GetBool() && loadingDelta;
	importDelta.SetBool( false );
	loadingDelta = false;
	if( adopt && map && gameLocal.world && !common->IsMultiplayer() && CampaignDataAvailable() &&
		mode.GetInteger() == 2 && g_skill.GetInteger() == 2 && Chapter() == 18 )
	{
		idDict& prior = gameLocal.world->spawnArgs;
		if( CanImportDelta( prior.GetInt( "dir_version" ), prior.GetInt( "dir_mode" ),
			prior.GetInt( "dir_v7_campaign" ), prior.GetInt( "dir_run" ) ) )
		{
			prior.Delete( "dir_v7_campaign" );
			prior.SetInt( "dir_version", PilotVersion );
			prior.SetInt( CampaignKey, Chapter() );
			Log( "import source=7 chapter=18 run=%d wins=%d clean=%d mastery=%.2f credit=%d", prior.GetInt( "dir_run" ),
				prior.GetInt( "dir_wins" ), prior.GetInt( "dir_clean" ), prior.GetFloat( "dir_mastery" ), prior.GetInt( "dir_supply" ) );
		}
	}
	if( !map || !Running() || Chapter() != gameLocal.world->spawnArgs.GetInt( CampaignKey ) ) return;
	idPlayer* player = gameLocal.GetLocalPlayer();
	ReportInventory( player );
	ResetRetryAttempt( player );
	UpdateLockdown( NULL, false );
	const idDict& s = gameLocal.world->spawnArgs;
	Log( "restore mode=%d skill=%d random=%d spent=%d saved=%d plan=%s version=%d slot=%s run=%d chapter=%d relief=%d", s.GetInt( "dir_mode" ),
		g_skill.GetInteger(), s.GetInt( "dir_random" ), s.GetInt( "dir_spent" ), s.GetInt( "dir_saved" ),
		Label( static_cast<Event>( s.GetInt( "dir_plan" ) ) ), s.GetInt( "dir_version" ), slot,
		s.GetInt( "dir_run" ), Chapter(), player && RetryRelief( s, player->GetPhysics()->GetOrigin() ) );
}

static bool SafePlayer( idPlayer* player, int area )
{
	if( area < 0 || gameLocal.inCinematic || gameLocal.GetCamera() || gameLocal.sessionCommand.Length() ||
		player->health <= 0 || player->noclip || player->spectating || player->GetPrivateCameraView() ||
		player->GetInfluenceLevel() || player->GetPDAOpen() || player->IsInTeleport() ||
		player->IsHidden() || player->AI_ONLADDER ) return false;
	return true;
}

static bool Vacuum( int area )
{
	return area >= 0 && gameLocal.vacuumAreaNum >= 0 &&
		gameRenderWorld->AreasAreConnected( gameLocal.vacuumAreaNum, area, PS_BLOCK_AIR );
}

static bool Safe( idPlayer* player, int area )
{
	return SafePlayer( player, area ) && !Vacuum( area );
}

static bool OpenSpace( idPlayer* player )
{
	// Require width on more than one axis. A long straight hall is not an arena.
	const idVec3 eye = player->GetEyePosition();
	int open = 0;
	for( int i = 0; i < 8; ++i )
	{
		float sine, cosine;
		idMath::SinCos( DEG2RAD( i * 45.0f ), sine, cosine );
		trace_t ray;
		if( !gameLocal.clip.TracePoint( ray, eye, eye + idVec3( cosine, sine, 0 ) * 360.0f, MASK_SOLID, player ) ) ++open;
	}
	return open >= 4;
}

static float Smooth( idDict& s, const char* key, float sample, float fraction, float initial = 0 )
{
	float value = s.FindKey( key ) ? s.GetFloat( key ) : initial;
	value += ( sample - value ) * fraction;
	s.SetFloat( key, value );
	return value;
}

// An AI picking a target does not imply that it entered the player's view.
static bool InView( idPlayer* player, idAI* actor )
{
	const renderView_t* view = player->GetRenderView();
	if( !view || actor->IsHidden() || gameLocal.inCinematic || gameLocal.GetCamera() || player->GetPDAOpen() ) return false;
	const idVec3 offset = actor->GetEyePosition() - view->vieworg;
	const float depth = offset * view->viewaxis[0];
	return depth > 0 && idMath::Fabs( offset * view->viewaxis[1] ) < depth * idMath::Tan( DEG2RAD( view->fov_x * 0.5f ) ) &&
		idMath::Fabs( offset * view->viewaxis[2] ) < depth * idMath::Tan( DEG2RAD( view->fov_y * 0.5f ) ) &&
		player->CanSee( actor, false );
}

static bool VoicePlaying( const idEntity* actor )
{
	idSoundEmitter* emitter = actor ? actor->GetSoundEmitter() : NULL;
	return emitter && ( emitter->CurrentlyPlaying( SND_CHANNEL_VOICE ) || emitter->CurrentlyPlaying( SND_CHANNEL_VOICE2 ) );
}

static bool DistantSurvivor( idPlayer* player, idAI* ai, const idVec3& origin )
{
	idDict& a = ai->spawnArgs;
	const int now = gameLocal.time;
	const float range = ( ai->GetPhysics()->GetOrigin() - origin ).Length();
	const bool hidden = a.GetBool( "dir_ambush_armed" ) || ai->IsHidden();
	const bool combat = ( ai->LastAttackTime() > 0 && now - ai->LastAttackTime() < 1000 ) ||
		now - a.GetInt( "dir_hit_at", -10000 ) < 1000;
	const bool sight = !hidden && range >= 512.0f && ( player->CanSee( ai, false ) || ai->CanSee( player, false ) );
	const bool wasRemote = a.GetBool( "dir_remote" );
	Pursuit tracking{ a.GetInt( "dir_evidence", a.GetInt( "dir_birth", now ) ), a.GetFloat( "dir_range", range ), wasRemote };
	const idVec3 position = ai->GetPhysics()->GetOrigin();
	const float approach = a.FindKey( "dir_track_pos" ) ? ( a.GetVector( "dir_track_pos" ) - origin ).Length() - range : 0;
	tracking.Sample( now, range, hidden || sight || combat, Max( 0.0f, approach ) );
	if( tracking.lastEvidence == now || !a.FindKey( "dir_track_pos" ) || approach < -64 ) a.SetVector( "dir_track_pos", position );
	a.SetInt( "dir_evidence", tracking.lastEvidence );
	a.SetFloat( "dir_range", tracking.distance );
	if( wasRemote != tracking.remote )
	{
		a.SetBool( "dir_remote", tracking.remote );
		Log( "pursuit actor=%d remote=%d distance=%.0f silent=%d sight=%d attack=%d", ai->entityNumber,
			tracking.remote, range, now - tracking.lastEvidence, sight, combat );
	}
	return tracking.remote;
}

static Inputs Observe( idPlayer* player, idDict& s, int area, const idVec3& origin, float dt )
{
	Inputs in;
	const int now = gameLocal.time;
	const float distance = s.FindKey( "dir_pos" ) ? ( origin - s.GetVector( "dir_pos" ) ).Length() : 0;
	s.SetVector( "dir_pos", origin );
	const float speed = distance / dt;
	const bool allowed = SafePlayer( player, area );
	in.outdoor = Vacuum( area );
	in.airMs = player->DirectorAirMsec();
	// Integrate actual travel, including bends. An unknown entry cannot be
	// priced as a short retreat after a restore in the middle of a crossing.
	if( !in.outdoor && area >= 0 ) s.SetFloat( "dir_return_length", 0 );
	if( in.outdoor )
	{
		const float traveled = Min( 100000.0f, s.GetFloat( "dir_return_length", 100000.0f ) + distance );
		s.SetFloat( "dir_return_length", traveled );
		in.airTravelMs = 1500 + int( traveled * ( 1000.0f / 160.0f ) );
	}
	if( allowed && now >= s.GetInt( "dir_space_check" ) )
	{
		s.SetBool( "dir_arena", OpenSpace( player ) );
		s.SetInt( "dir_space_check", now + 750 );
	}
	in.arena = s.GetBool( "dir_arena" );
	in.holding = s.FindKey( "dir_lock_door" ) != NULL;
	in.phase = CurrentPhase( s );
	in.retryRelief = RetryRelief( s, origin );
	bool dialogue = player->IsSoundChannelPlaying( SND_CHANNEL_RADIO ) ||
		player->IsSoundChannelPlaying( SND_CHANNEL_PDA_AUDIO ) || player->IsSoundChannelPlaying( SND_CHANNEL_PDA_VIDEO );
	in.safe = allowed && player->AI_ONGROUND && speed < 500;
	in.transient = allowed && !in.safe;
	in.health = Unit( player->health / 100.0f );
	in.armor = Unit( player->inventory.armor / 100.0f );
	in.pooled = Supplies( player, &in.firepower );
	in.usableAmmo = Arsenal( player, in.pooled );
	in.berserkMs = BerserkLeft( player );
	in.waveKill = s.GetBool( "dir_fast_clear" );
	const int lost = Max( 0, s.GetInt( "dir_hp", player->health ) - player->health );
	s.SetInt( "dir_hp", player->health );
	in.recentDamage = Unit( s.GetFloat( "dir_damage" ) * ( 1 - dt / 18 ) + lost / 60.0f );
	s.SetFloat( "dir_damage", in.recentDamage );
	int owned = 0;
	int engaged = 0;
	for( int i = 0; i < gameLocal.num_entities; ++i )
	{
		idEntity* entity = gameLocal.entities[i];
		if( !entity ) continue;
		if( !in.healing && entity->IsType( idItem::Type ) && !entity->IsHidden() &&
			( entity->GetPhysics()->GetOrigin() - origin ).LengthSqr() <= Square( 384.0f ) &&
			( !idStr::Icmp( entity->GetEntityDefName(), "item_medkit" ) || !idStr::Icmp( entity->GetEntityDefName(), "item_medkit_small" ) ) &&
			player->CanSee( entity, false ) ) in.healing = true;
		if( entity->health <= 0 || !entity->IsType( idAI::Type ) ) continue;
		idAI* ai = static_cast<idAI*>( entity );
		if( !idStr::Icmp( ai->GetEntityDefName(), "char_sentry" ) && ai->IsActive() && !ai->IsHidden() &&
			ai->GetEnemy() != player && ( ai->GetPhysics()->GetOrigin() - origin ).LengthSqr() < Square( 720.0f ) &&
			player->CanSee( ai, false ) ) in.escort = true;
		if( ai->spawnArgs.GetBool( "director_owned" ) )
		{
			++owned;
			if( trace.GetBool() && !ai->spawnArgs.GetBool( "dir_inview" ) && InView( player, ai ) )
			{
				ai->spawnArgs.SetBool( "dir_inview", true );
				Log( "in-view age=%d hp=%d actor=%d", now - ai->spawnArgs.GetInt( "dir_birth" ), player->health, ai->entityNumber );
			}
			if( !ai->spawnArgs.GetBool( "dir_detected" ) && ai->GetEnemy() == player )
			{
				ai->spawnArgs.SetBool( "dir_detected", true );
				Log( "contact age=%d hp=%d actor=%d", now - ai->spawnArgs.GetInt( "dir_birth" ), player->health, ai->entityNumber );
			}
			if( DistantSurvivor( player, ai, origin ) )
			{
				++in.remote;
				continue;
			}
			if( ai->spawnArgs.GetInt( "dir_group", -1 ) == s.GetInt( "dir_group" ) ) ++in.localWave;
		}
		else if( !dialogue && !ai->IsHidden() && !Weight( ai->GetEntityDefName() ) &&
			( ai->GetPhysics()->GetOrigin() - origin ).LengthSqr() < Square( 768.0f ) &&
			( VoicePlaying( ai ) || VoicePlaying( ai->GetHeadEntity() ) ) ) dialogue = true;
		else if( ai->GetEnemy() == player && ai->IsActive() && !ai->IsHidden() &&
			!s.GetBool( va( "dir_seen_type_%s", ai->GetEntityDefName() ) ) && InView( player, ai ) )
			s.SetBool( va( "dir_seen_type_%s", ai->GetEntityDefName() ), true );
		if( ai->GetEnemy() == player && !ai->IsHidden() && ai->IsActive() &&
			( ai->GetPhysics()->GetOrigin() - origin ).LengthSqr() < 1300 * 1300 )
		{
			++engaged;
			const char* type = ai->GetEntityDefName();
			const bool close = !idStr::Icmpn( type, "monster_zombie_", 15 ) ||
				!idStr::Icmp( type, "monster_demon_maggot" ) || !idStr::Icmp( type, "monster_demon_wraith" );
			if( !close || !ProvenSaw( player, type ) ) in.rangedNeed += ai->health;
			if( !idStr::Icmp( type, "monster_demon_mancubus" ) || !idStr::Icmp( type, "monster_demon_revenant" ) ||
				!idStr::Icmp( type, "monster_flying_cacodemon" ) || ai->health >= 400 ) in.heavy = true;
		}
	}
	if( dialogue || gameLocal.inCinematic || gameLocal.GetCamera() ) s.SetInt( "dir_dialogue_until", now + 2500 );
	in.dialogue = now < s.GetInt( "dir_dialogue_until" );
	in.live = owned;
	in.engaged = engaged;
	in.melee = engaged > 0 && !in.rangedNeed;
	in.activeCombat = engaged || lost ||
		( player->lastDmgTime > 0 && now - player->lastDmgTime < 1000 );
	History h = ReadHistory( s );
	h.Observe( in, now );
	if( in.activeCombat ) s.SetInt( "dir_combat", h.combat );
	in.recentCombat = Smooth( s, "dir_heat", in.activeCombat ? 1.0f : 0.0f, dt / ( in.activeCombat ? 5 : 20 ) );
	in.recentSpeed = Smooth( s, "dir_speed", Min( speed, 350.0f ), dt / 3 );
	in.baselineSpeed = Smooth( s, "dir_baseline", idMath::ClampFloat( 65, 280, speed ), dt / 60, 140 );
	in.sprintFraction = Smooth( s, "dir_sprint", ( player->usercmd.buttons & BUTTON_RUN ) && speed > 150 ? 1.0f : 0.0f, dt / 4 );
	in.retreating = in.recentDamage > 0.15f && ( player->usercmd.forwardmove < 0 || in.sprintFraction > 0.45f );
	if( in.safe && area != s.GetInt( "dir_area", -1 ) )
	{
		const idStr key = va( "dir_seen_%d", area );
		s.SetBool( "dir_return", s.GetBool( key ) );
		const idLocationEntity* location = gameLocal.LocationForPoint( player->GetEyePosition() );
		Log( "area=%d location=%s revisit=%d", area, location ? location->GetName() : "-", s.GetBool( key ) );
		s.SetBool( key, true );
		s.SetInt( "dir_area", area );
	}
	in.backtracking = s.GetBool( "dir_return" );
	in.advancing = ( origin - s.GetVector( "dir_anchor" ) ).LengthSqr() >= Square( 400.0f );
	in.exploring = !in.backtracking && in.recentSpeed < 0.75f * in.baselineSpeed;
	in.cooldownReady = !in.Full() && ( in.outdoor || now >= s.GetInt( "dir_opening" ) );
	in.originalWeight = s.GetInt( "dir_base" );
	in.addedWeight = s.GetInt( "dir_spent" ) - s.GetInt( "dir_saved" );
	if( in.berserkMs && !s.GetBool( "dir_power" ) ) s.SetInt( "dir_surge_spent", 0 );
	in.surgeSpent = s.GetInt( "dir_surge_spent" );
	in.reservedWeight = h.Reserve( in.originalWeight, !in.outdoor && s.GetInt( "dir_crossings" ) == 1 );
	const bool pendingWave = s.GetInt( "dir_plan" ) == int( Event::Reinforcement ) && now < s.GetInt( "dir_expires" );
	UpdateLockdown( player, ( in.localWave || pendingWave ) && !in.outdoor && !in.berserkMs && in.safe && !in.Protected() && !Distressed( in ) && in.health >= 0.65f &&
		in.recentDamage < 0.18f && s.GetInt( "dir_mode" ) == 2 );
	return in;
}

#include "ambush.inl"

static void Atmosphere( idPlayer* player, idDict& s, unsigned draw, const char* type )
{
	const idVec3 eye = player->GetEyePosition();
	trace_t wall;
	const idVec3 side = player->viewAngles.ToMat3()[1] * ( ( draw & 1 ) ? 192.0f : -192.0f );
	gameLocal.clip.TracePoint( wall, eye, eye + side, MASK_OPAQUE, player );
	const idVec3 source = eye + side * ( 0.88f * wall.fraction );
	const bool peaceful = CurrentPhase( s ) == Phase::Immersion;
	if( peaceful || !s.GetBool( va( "dir_seen_type_%s", type ) ) ) type = NULL;
	const int variants = peaceful ? 2 : 3;
	int variant = ( draw >> 7 ) % variants;
	if( variant == s.GetInt( "dir_variant", -1 ) ) variant = ( variant + 1 ) % variants;
	const bool played = Cue( player, source, variant, type );
	if( played ) s.SetInt( "dir_variant", variant );
	Log( "atmosphere variant=%d played=%d", variant, played );
}

static Schedule ReadPlan( const idDict& s )
{
	Schedule plan;
	plan.random = s.GetInt( "dir_random" );
	plan.ready = s.GetInt( "dir_ready" );
	plan.expires = s.GetInt( "dir_expires" );
	plan.attempts = s.GetInt( "dir_attempts" );
	plan.pending = static_cast<Event>( s.GetInt( "dir_plan" ) );
	plan.previous = static_cast<Event>( s.GetInt( "dir_last" ) );
	plan.intent = static_cast<Intent>( s.GetInt( "dir_v3_intent" ) );
	plan.delivered = s.GetInt( "dir_stage" );
	plan.unsafeSince = s.GetInt( "dir_unsafe", -1 );
	plan.lastDelivery = s.GetInt( "dir_spawned", -60000 );
	plan.retryAfter = s.GetInt( "dir_retry_after" );
	plan.nextFlow = s.GetBool( "dir_next_flow" );
	plan.boosted = s.GetBool( "dir_boost" );
	plan.exterior = s.GetBool( "dir_exterior" );
	plan.exteriorUsed = s.GetBool( "dir_crossed" );
	plan.crossings = s.GetInt( "dir_crossings" );
	plan.surgeUsed = s.GetBool( "dir_surged" );
	plan.target = s.GetInt( "dir_target", 3 );
	return plan;
}

static void StorePlan( idDict& s, const Schedule& plan )
{
	s.SetInt( "dir_random", plan.random );
	s.SetInt( "dir_ready", plan.ready );
	s.SetInt( "dir_expires", plan.expires );
	s.SetInt( "dir_attempts", plan.attempts );
	s.SetInt( "dir_plan", static_cast<int>( plan.pending ) );
	s.SetInt( "dir_last", static_cast<int>( plan.previous ) );
	s.SetInt( "dir_v3_intent", static_cast<int>( plan.intent ) );
	s.SetInt( "dir_stage", plan.delivered );
	s.SetInt( "dir_unsafe", plan.unsafeSince );
	s.SetInt( "dir_spawned", plan.lastDelivery );
	s.SetInt( "dir_retry_after", plan.retryAfter );
	s.SetBool( "dir_next_flow", plan.nextFlow );
	s.SetBool( "dir_boost", plan.boosted );
	s.SetBool( "dir_exterior", plan.exterior );
	s.SetBool( "dir_crossed", plan.exteriorUsed );
	s.SetInt( "dir_crossings", plan.crossings );
	s.SetBool( "dir_surged", plan.surgeUsed );
	s.SetInt( "dir_target", plan.target );
}

static const char* Purpose( Intent intent )
{
	switch( intent )
	{
		case Intent::Immersion: return "immersion";
		case Intent::Challenge: return "challenge";
		case Intent::PowerFantasy: return "power";
		case Intent::Horror: return "horror";
		case Intent::Pressure: return "pressure";
		case Intent::Recovery: return "recovery";
		default: return "exploration";
	}
}

// A screened door is a short-lived opportunity. An idle scheduler can use it
// immediately, without replacing a pending decision or skipping a recovery.
static const char* DoorRole( const idDict& s, const Inputs& in, unsigned draw )
{
	if( in.BlockingActor() || in.activeCombat || in.berserkMs || in.Protected() ||
		s.FindKey( "dir_ambush_actor" ) || s.FindKey( "dir_lock_door" ) ||
		s.GetInt( "dir_ambush_count" ) >= 2 || gameLocal.time < s.GetInt( "dir_ambush_ready" ) ) return NULL;
	const char* repeat = NULL;
	for( unsigned i = 0; i < ARRAY_COUNT( AMBUSH_TYPES ); ++i )
	{
		const char* type = AMBUSH_TYPES[( i + ( draw >> 16 ) ) % ARRAY_COUNT( AMBUSH_TYPES )];
		if( !s.GetBool( va( "dir_seen_type_%s", type ) ) || !AmbushScouted( type ) ||
			!detail::FitsBudget( in, Weight( type ) ) ||
			( Weight( type ) > 3 && ( in.health < 0.75f || in.usableAmmo < 0.40f || !ActorAas( type ) ) ) ) continue;
		if( idStr::Icmp( s.GetString( "dir_last_type" ), type ) ) return type;
		repeat = type;
	}
	return repeat;
}

static void Decide( idPlayer* player, idDict& s, Inputs in, const idVec3& origin )
{
	const int now = gameLocal.time;
	const bool observe = s.GetInt( "dir_mode" ) == 1;
	Schedule plan = ReadPlan( s );
	if( !observe && plan.Wave() && !s.FindKey( "dir_ambush_actor" ) && !s.GetBool( "dir_lock_used" ) )
	{
		const int checks = s.GetInt( "dir_lock_checks" );
		const bool moved = ( origin - s.GetVector( "dir_lock_checked_origin" ) ).LengthSqr() >= Square( 64.0f );
		if( plan.CanTryHold( now, in, checks, s.GetInt( "dir_lock_checked_at" ), moved ) )
		{
			s.SetInt( "dir_lock_checks", checks + 1 );
			s.SetInt( "dir_lock_checked_at", now );
			s.SetVector( "dir_lock_checked_origin", origin );
			if( TryLockdown( player ) )
			{
				s.SetBool( "dir_lock_used", true );
				in.holding = true;
			}
		}
	}
	bool response = false;
	if( !observe && s.FindKey( "dir_pickup_at" ) )
	{
		const int age = now - s.GetInt( "dir_pickup_at" );
		const bool nearby = ( origin - s.GetVector( "dir_pickup_origin" ) ).LengthSqr() <= Square( 480.0f );
		const Step reaction = plan.PickupStep( now, in, age, nearby );
		if( reaction == Step::Wait ) return;
		s.Delete( "dir_pickup_at" );
		response = reaction == Step::Attempt;
		if( response )
		{
			// Trial on a local plan. Commit the draw and cooldown only on delivery.
			plan.pending = Event::Presence;
			plan.intent = Intent::Pressure;
		}
		else Log( "pickup-response cancel age=%d nearby=%d safe=%d combat=%d", age, nearby, in.safe, in.activeCombat );
	}
	const char* doorRole = NULL;
	if( !observe && !response && plan.CanStageDoor( now, in ) )
	{
		doorRole = DoorRole( s, in, plan.random );
		if( doorRole )
		{
			plan.pending = Event::Presence;
			plan.intent = Intent::Pressure;
		}
	}
	const Event pending = plan.pending;
	const int oldUnsafe = plan.unsafeSince;
	const bool oldSurge = plan.surgeUsed, oldCrossing = plan.exteriorUsed;
	in.wandererWeight = plan.Cost( in );
	const Step step = response || doorRole ? Step::Attempt : plan.Tick( now, in );
	if( step == Step::Wait )
	{
		if( oldSurge != plan.surgeUsed || oldCrossing != plan.exteriorUsed ) StorePlan( s, plan );
		if( oldUnsafe != plan.unsafeSince )
		{
			s.SetInt( "dir_unsafe", plan.unsafeSince );
			Log( "hold active=%d", plan.unsafeSince >= 0 );
		}
		return;
	}
	const char* type = in.wandererWeight == 4 ? "monster_demon_wraith" : "monster_demon_imp";
	if( step == Step::Plan || step == Step::Quiet )
	{
		s.SetInt( "dir_group", now );
		if( plan.Wave() )
		{
			s.SetBool( "dir_fast_clear", false );
			s.SetBool( "dir_lock_used", false );
			s.SetInt( "dir_lock_checks", 0 );
		}
		Log( "choice=%s intent=%s combat=%d quick=%d mastery=%.2f boost=%d remaining=%d reserved=%d target=%d exterior=%d",
			Label( plan.pending ), Purpose( plan.intent ), in.activeCombat, in.quickKills, in.mastery,
			in.berserkMs, int( detail::Allowance( in.originalWeight ) - in.addedWeight ), int( in.reservedWeight ), plan.Wave() ? plan.target : 1, plan.exterior );
	}
	else if( step == Step::Cancel )
	{
		Log( "cancel %s reason=%s", Label( pending ), now >= plan.expires ? "expired" :
			!in.safe ? "unsafe" : Distressed( in ) ? "recovery" : in.outdoor && !ExteriorReady( in ) ? "crossing" :
			!detail::FitsBudget( in, 3 ) ? "budget" : "state" );
	}
	else if( step == Step::Cue )
	{
		const unsigned draw = plan.Draw();
		if( !observe ) Atmosphere( player, s, draw, type );
	}
	else if( step == Step::Attempt )
	{
		const unsigned draw = plan.Draw();
		const int stage = plan.delivered;
		const bool wave = plan.Wave();
		const bool boosted = plan.boosted;
		const bool exterior = plan.exterior;
		const int target = plan.target;
		idVec3 point;
		const char* selected = doorRole ? doorRole : PickType( s, in, plan, response );
		if( selected ) type = selected;
		idAI* actor = NULL;
		if( doorRole )
		{
			actor = TryAmbush( player, doorRole, draw );
			if( !actor ) return; // A stale hint has no cost or fallback.
		}
		bool summon = !actor && selected && ( response || plan.Summon( in ) ) && CanSummon( type );
		int depth = 0;
		if( !actor && selected && !response && !boosted && !exterior && !in.outdoor && !in.berserkMs &&
			!plan.attempts && ( wave || !in.BlockingActor() ) && !IsFlyingActor( type ) &&
			!s.FindKey( "dir_ambush_actor" ) && !s.FindKey( "dir_lock_door" ) )
		{
			depth = FindApproach( player, type, draw, point );
			if( depth ) summon = false; // Recheck static cover and projected eyes in Spawn.
			Log( "approach depth=%d type=%s wave=%d stage=%d", depth, type, wave, stage + 1 );
		}
		const int window = boosted ? in.berserkMs : exterior ? in.airMs - in.airTravelMs : 0;
		bool found = depth || ( !actor && selected && FindSpot( player, type, draw, wave || pending == Event::Presence, point, summon, exterior, window ) );
		if( summon && !found && !response )
		{
			summon = false;
			found = FindSpot( player, type, draw, true, point, false, exterior, window );
		}
		if( found && !observe ) actor = Spawn( player, type, point, summon, pending == Event::Wanderer, depth > 0, exterior );
		if( depth && actor ) Log( "approach delivered depth=%d actor=%d", depth, actor->entityNumber );
		if( response )
		{
			if( !actor )
			{
				Log( "pickup-response skip reason=%s", selected ? PlacementReason() : "roster" );
				return;
			}
			s.SetBool( "dir_pickup_used", true );
			Log( "pickup-response delivered actor=%d", actor->entityNumber );
		}
		const Step result = plan.Result( now, actor || ( found && observe ) );
		if( actor )
		{
			actor->spawnArgs.SetInt( "dir_birth", now );
			s.Set( "dir_last_type", type );
			const char* ledger = boosted ? "dir_surge_spent" : "dir_spent";
			s.SetInt( ledger, s.GetInt( ledger ) + RoleCost( type ) );
			if( !boosted && !actor->spawnArgs.GetBool( "dir_ambush_armed" ) ) FundEncounter( s, type );
			if( wave )
			{
				actor->spawnArgs.SetInt( "dir_group", s.GetInt( "dir_group" ) );
				if( !summon && !actor->GetEnemy() ) actor->ProcessEvent( &EV_Activate, player );
			}
			Log( "spawn %s type=%s intent=%s stage=%d spent=%d age=%.2f speed=%.0f actor=%d summon=%d target=%d exterior=%d surge=%d surgeSpent=%d",
				Label( pending ), type, Purpose( plan.intent ), stage + 1, s.GetInt( "dir_spent" ),
				in.secondsSinceCombat, in.recentSpeed, actor->entityNumber, summon, target, exterior, boosted, s.GetInt( "dir_surge_spent" ) );
		}
		else if( observe && found ) Log( "observe %s valid=1", Label( pending ) );
		else
		{
			Log( "%s %s reason=%s type=%s stage=%d", result == Step::Retry ? "retry" : "fallback", Label( pending ),
				selected ? PlacementReason() : "roster", selected ? selected : "-", stage + 1 );
			if( result == Step::Fallback && !observe && !wave && EventAllowed( Event::BuildUp, in ) )
				Atmosphere( player, s, draw, type );
		}
	}
	if( plan.pending == Event::Quiet && step != Step::Cancel )
	{
		s.SetVector( "dir_anchor", origin );
		s.SetBool( "dir_follow", false );
	}
	StorePlan( s, plan );
}

// Only suppress a private, otherwise optional trigger after the substitute
// already exists. A rejected candidate leaves the original activation intact.
static bool ReplaceOptional( idPlayer* player, idEntity* target, int cost )
{
	idDict& s = gameLocal.world->spawnArgs;
	const int now = gameLocal.time;
	const float supplies = Supplies( player );
	if( s.GetInt( "dir_mode" ) != 2 || RetryRelief( s, player->GetPhysics()->GetOrigin() ) ||
		now < s.GetInt( "dir_dialogue_until" ) || s.GetInt( "dir_plan" ) || now < s.GetInt( "dir_ready" ) ||
		s.GetFloat( "dir_mastery" ) < 0.50f || s.GetFloat( "dir_damage" ) >= 0.12f ||
		player->health < 75 || !player->AI_ONGROUND || BerserkLeft( player ) ||
		supplies < ThinReserve || Arsenal( player, supplies ) < 0.30f || !gameRenderWorld ||
		!Safe( player, gameRenderWorld->PointInArea( player->GetEyePosition() ) ) ||
		now - s.GetInt( "dir_sample", -1000 ) > 300 || s.GetBool( "dir_fight" ) ||
		now - s.GetInt( "dir_combat", -10000 ) < 3000 ||
		s.GetInt( "dir_local", s.GetInt( "dir_live" ) ) || s.GetInt( "dir_live" ) >= 8 ) return false;
	Schedule plan = ReadPlan( s );
	Inputs in;
	in.originalWeight = s.GetInt( "dir_base" );
	in.reservedWeight = ReadHistory( s ).Reserve( in.originalWeight, s.GetInt( "dir_crossings" ) == 1 );
	in.addedWeight = s.GetInt( "dir_spent" ) - s.GetInt( "dir_saved" ) - cost;
	in.health = Unit( player->health / 100.0f );
	in.pooled = Supplies( player, &in.firepower );
	in.usableAmmo = Arsenal( player, in.pooled );
	in.wandererWeight = plan.Cost( in );
	plan.Draw();
	const char* type = PickType( s, in, plan, true, target->GetEntityDefName() );
	idVec3 spot;
	if( !type || !FindSpot( player, type, plan.random, true, spot, true ) ) return false;
	idAI* actor = Spawn( player, type, spot, true, false );
	if( !actor ) return false;
	actor->spawnArgs.SetInt( "dir_birth", now );
	s.Set( "dir_last_type", type );
	s.SetInt( "dir_spent", s.GetInt( "dir_spent" ) + RoleCost( type ) );
	CreditOmission( s, cost );
	FundEncounter( s, type );
	s.SetBool( "dir_follow", false );
	s.SetVector( "dir_anchor", player->GetPhysics()->GetOrigin() );
	plan.lastDelivery = now;
	plan.Finish( now, 38000, Event::Presence );
	StorePlan( s, plan );
	Log( "replace from=%s type=%s spent=%d actor=%d", target->GetEntityDefName(), type, s.GetInt( "dir_spent" ), actor->entityNumber );
	return true;
}

static void Frame()
{
	if( !Running() ) return;
	UpdateLights();
	idDict& s = gameLocal.world->spawnArgs;
	const int now = gameLocal.time;
	idPlayer* player = gameLocal.GetLocalPlayer();
	if( !player || !gameRenderWorld ) return;
	const idVec3 origin = player->GetPhysics()->GetOrigin();
	// Run during the initial settle frames, before the engine takes its autosave.
	if( s.GetBool( "dir_enpro_kit" ) )
	{
		s.Delete( "dir_enpro_kit" );
		for( const char* weapon : Kit )
			if( !OwnsWeapon( player, player->SlotForWeapon( weapon ) ) ) player->GiveItem( weapon );
		s.SetBool( "dir_check_kit", true );
	}
	else if( s.GetBool( "dir_check_kit" ) )
	{
		s.Delete( "dir_check_kit" );
		ReportInventory( player );
	}
	UpdateRetryAttempt( player, s, origin );
	// Scouting runs on its own cadence, including cooldown, combat and recovery.
	// It may update hints but has no authority to spawn or spend.
	if( s.GetInt( "dir_mode" ) == 2 && CombatChapter( CurrentPhase( s ) ) ) ScoutOpportunities( player );
	UpdateAmbush( player );
	const int elapsed = now - s.GetInt( "dir_sample", -250 );
	if( elapsed < 250 ) return;
	const uint64 started = Sys_Microseconds();
	s.SetInt( "dir_sample", now );
	if( !s.FindKey( "dir_anchor" ) ) s.SetVector( "dir_anchor", origin );
	const int area = gameRenderWorld->PointInArea( player->GetEyePosition() );
	const Inputs in = Observe( player, s, area, origin, Min( 1.0f, elapsed * 0.001f ) );
	UpdateRetryProgress( s, origin, in.safe && !in.activeCombat && !in.engaged );
	const Estimate rating = Assess( in );
	const float strain = Smooth( s, "dir_strain", Unit( rating.load + 0.45f * in.recentDamage ), elapsed / 60000.0f );
	s.SetInt( "dir_live", in.live );
	s.SetInt( "dir_local", in.Local() );
	if( s.GetBool( "dir_relief" ) != in.retryRelief || now >= s.GetInt( "dir_report" ) || s.GetBool( "dir_fight" ) != in.activeCombat || s.GetBool( "dir_safe" ) != in.safe ||
		s.GetBool( "dir_outdoor" ) != in.outdoor || s.GetBool( "dir_power" ) != ( in.berserkMs > 0 ) )
	{
		Log( "sample area=%d hp=%d armor=%d ammo=%.2f pressure=%.2f readiness=%.2f tempo=%d speed=%.0f sprint=%.2f combat=%d safe=%d ready=%d quick=%d rest=%.0f damage=%.2f progress=%d load=%.2f vulnerability=%.2f mastery=%.2f boost=%d saw=%d melee=%d live=%d engaged=%d pool=%.2f experience=%.2f strain=%.2f stress=%.2f firepower=%.0f need=%.0f heavy=%d crisis=%d credit=%d intent=%s remote=%d dialogue=%d relief=%d phase=%d arena=%d escort=%d healing=%d outdoor=%d air=%d retreatMs=%d airReady=%d local=%d surgeSpent=%d",
			area, player->health, player->inventory.armor, in.usableAmmo, rating.pressure, rating.readiness,
			static_cast<int>( rating.tempo ), in.recentSpeed, in.sprintFraction, in.activeCombat, in.safe, in.cooldownReady && now >= s.GetInt( "dir_ready" ),
			in.quickKills, RecoverySeconds( in ), in.recentDamage, in.advancing, rating.load, rating.vulnerability,
			in.mastery, in.berserkMs, HasSaw( player ), in.melee, in.live, in.engaged, in.pooled, s.GetFloat( "dir_experience" ), strain,
			ResourceStress( in ), in.firepower, in.rangedNeed, in.heavy, ResourceCrisis( in ), s.GetInt( "dir_supply" ),
			Purpose( s.GetInt( "dir_plan" ) ? static_cast<Intent>( s.GetInt( "dir_v3_intent" ) ) :
				in.phase == Phase::Immersion ? Intent::Immersion : Distressed( in ) ? Intent::Recovery : Intent::Exploration ),
			in.remote, in.dialogue, in.retryRelief, static_cast<int>( in.phase ), in.arena, in.escort, in.healing,
			in.outdoor, in.airMs, in.airTravelMs, ExteriorReady( in ), in.Local(), in.surgeSpent );
		s.SetBool( "dir_outdoor", in.outdoor );
		s.SetBool( "dir_relief", in.retryRelief );
		s.SetBool( "dir_power", in.berserkMs > 0 );
		s.SetBool( "dir_safe", in.safe );
		s.SetInt( "dir_report", now + 5000 );
		s.SetBool( "dir_fight", in.activeCombat );
	}
	Decide( player, s, in, origin );
	if( s.GetInt( "dir_mode" ) == 2 && !s.GetBool( "dir_pickup_used" ) )
		s.SetBool( "dir_pickup_ready", ReadPlan( s ).AcceptPickup( now, in ) );
	if( trace.GetBool() )
	{
		const uint64 end = Sys_Microseconds();
		const int peak = Max( s.GetInt( "dir_peak_us" ), int( end - started ) );
		const bool report = now >= s.GetInt( "dir_timing" );
		if( report )
		{
			Log( "timing sample_peak_us=%d", peak );
			s.SetInt( "dir_timing", now + 5000 );
		}
		s.SetInt( "dir_peak_us", report ? 0 : peak );
	}
}
}
