// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the Director namespace after the shared resource estimate.

static const char* WeaponClass( idPlayer* player, int slot )
{
	return player->spawnArgs.GetString( va( "def_weapon%d", slot ) );
}

static bool OwnsWeapon( idPlayer* player, int slot )
{
	return slot >= 0 && slot < MAX_WEAPONS && ( player->inventory.weapons & ( 1u << slot ) );
}

static bool HasSaw( idPlayer* player )
{
	return OwnsWeapon( player, player->weapon_chainsaw );
}

static int BerserkLeft( idPlayer* player )
{
	return player->PowerUpActive( BERSERK ) ? Max( 0, player->inventory.powerupEndTime[BERSERK] - gameLocal.time ) : 0;
}

static float Arsenal( idPlayer* player, float supplies )
{
	// Roughly enough shots for several ordinary enemies, including misses. Limited or unsafe tools cap lower.
	static const struct
	{
		const char* weapon;
		int shots;
		float rating;
		int ammoMultiplier;
	} ranged[] = {
		{ "weapon_pistol", 30, 0.65f, 1 },
		{ "weapon_shotgun", 8, 0.95f, 1 },
		{ "weapon_shotgun_double", 5, 0.95f, 2 },
		{ "weapon_machinegun", 55, 0.85f, 1 },
		{ "weapon_chaingun", 42, 0.95f, 1 },
		{ "weapon_handgrenade", 5, 0.65f, 1 },
		{ "weapon_rocketlauncher", 5, 0.85f, 1 },
		{ "weapon_plasmagun", 42, 1.0f, 1 },
		{ "weapon_bfg", 4, 0.9f, 1 },
		{ "weapon_soulcube", 3, 0.75f, 1 }
	};
	float best = 0;
	for( int slot = 0; slot < MAX_WEAPONS; ++slot )
	{
		if( !OwnsWeapon( player, slot ) ) continue;
		const char* weapon = WeaponClass( player, slot );
		for( const auto& option : ranged )
		{
			if( idStr::Icmp( weapon, option.weapon ) ) continue;
			int cost = 0;
			const int ammo = player->inventory.AmmoIndexForWeaponClass( weapon, &cost );
			if( ammo <= 0 || ammo >= AMMO_NUMTYPES || cost <= 0 ) break;
			const int reserve = player->inventory.GetInventoryAmmoForType( ammo );
			const int loaded = player->inventory.GetClipAmmoForWeapon( slot );
			const int shots = reserve < 0 ? option.shots : ( reserve + Max( loaded, 0 ) ) / ( cost * option.ammoMultiplier );
			best = Max( best, option.rating * Unit( float( shots ) / option.shots ) );
			break;
		}
	}
	// Pool breadth can supplement a viable weapon. It cannot turn a single emergency shot into a full loadout.
	return Unit( best * ( 0.65f + 0.35f * supplies ) );
}

// Slots identify the equipped arsenal. Berserk blows occupy a separate bucket for the same weapon.
static int HitSource( idPlayer* player, idEntity* inflictor, const char* damageDef )
{
	if( !inflictor || !damageDef ) return -1;
	if( inflictor->IsType( idExplodingBarrel::Type ) ) return 2 * MAX_WEAPONS;
	if( inflictor == player )
	{
		const int slot = player->GetCurrentWeaponSlot();
		if( slot < 0 || slot >= MAX_WEAPONS ) return -1;
		const char* weapon = WeaponClass( player, slot );
		const idDict* definition = weapon[0] ? gameLocal.FindEntityDefDict( weapon, false ) : NULL;
		if( definition && !idStr::Icmp( damageDef, definition->GetString( "def_melee" ) ) )
		{
			return slot + ( player->PowerUpActive( BERSERK ) ? MAX_WEAPONS : 0 );
		}
		return -1;
	}
	if( !inflictor->IsType( idProjectile::Type ) || static_cast<idProjectile*>( inflictor )->GetLaunchedFromGrabber() ) return -1;
	// Compare the actual projectile declaration. The player can change weapons before it hits or explodes.
	const char* projectile = inflictor->GetEntityDefName();
	for( int slot = 0; slot < MAX_WEAPONS; ++slot )
	{
		const char* weapon = WeaponClass( player, slot );
		if( !weapon[0] ) continue;
		const idDict* definition = gameLocal.FindEntityDefDict( weapon, false );
		if( definition && !idStr::Icmp( projectile, definition->GetString( "def_projectile" ) ) ) return slot;
	}
	return -1;
}

void Damaged( idActor* victim, idEntity* inflictor, idEntity* attacker, const char* damageDef, int healthLost, bool lethal )
{
	if( !Running() || !victim->IsType( idAI::Type ) || !Weight( victim->GetEntityDefName() ) ) return;
	idPlayer* player = gameLocal.GetLocalPlayer();
	if( !player || attacker != player ) return;
	idDict& hit = victim->spawnArgs;
	if( hit.GetBool( "director_owned" ) ) hit.SetInt( "dir_hit_at", gameLocal.time );
	const int total = hit.GetInt( "dir_hitTotal" );
	if( !total )
	{
		hit.SetInt( "dir_hitStart", gameLocal.time );
		hit.SetInt( "dir_hitStartHealth", player->health );
		hit.SetInt( "dir_hitStartArmor", player->inventory.armor );
	}
	hit.SetInt( "dir_hitTotal", total + healthLost );
	const int source = HitSource( player, inflictor, damageDef );
	if( source == 2 * MAX_WEAPONS ) hit.SetInt( "dir_barrel", inflictor->entityNumber );
	if( lethal ) hit.SetInt( "dir_hitFinisher", source );
	if( source < 0 ) return;
	const idStr damageKey = va_str( "dir_hitDamage%d", source );
	hit.SetInt( damageKey, hit.GetInt( damageKey ) + healthLost );
	const idStr hitsKey = va_str( "dir_hitCount%d", source );
	hit.SetInt( hitsKey, hit.GetInt( hitsKey ) + 1 );
}

static idStr CombatKey( const char* type, const char* weapon, bool berserk, const char* field )
{
	return va_str( "dir_combat_%s_%s%s_%s", type, weapon, berserk ? "_berserk" : "", field );
}

static void AddCombatStat( idDict& state, const char* type, const char* weapon, bool berserk, const char* field, int value )
{
	const idStr key = CombatKey( type, weapon, berserk, field );
	state.SetInt( key, state.GetInt( key ) + value );
}

static void RecordKill( idAI* ai, idPlayer* player )
{
	if( !Running() ) return;
	const idDict& hit = ai->spawnArgs;
	const int total = hit.GetInt( "dir_hitTotal" );
	const int finisher = hit.GetInt( "dir_hitFinisher", -1 );
	const int elapsed = Max( 0, gameLocal.time - hit.GetInt( "dir_hitStart" ) );
	const int loss = Max( 0, hit.GetInt( "dir_hitStartHealth" ) - player->health ) +
		Max( 0, hit.GetInt( "dir_hitStartArmor" ) - player->inventory.armor );
	const int startingHealth = hit.GetInt( "health", 1 );
	const char* type = ai->GetEntityDefName();
	idDict& state = gameLocal.world->spawnArgs;
	if( finisher < 0 )
		Log( "combat enemy=%s weapon=unknown finished=1 total=%d ms=%d net_loss=%d actor=%d", type, total, elapsed, loss, ai->entityNumber );
	for( int source = 0; source <= 2 * MAX_WEAPONS; ++source )
	{
		const int damage = hit.GetInt( va( "dir_hitDamage%d", source ) );
		if( !damage ) continue;
		const bool barrel = source == 2 * MAX_WEAPONS;
		const char* weapon = barrel ? "environment_barrel" : WeaponClass( player, source % MAX_WEAPONS );
		const bool berserk = !barrel && source >= MAX_WEAPONS;
		const int hits = hit.GetInt( va( "dir_hitCount%d", source ) );
		const bool finished = source == finisher;
		// A finishing blow alone cannot establish effectiveness against a healthy enemy.
		const bool clean = finished && 4 * damage >= 3 * Max( startingHealth, total ) && elapsed <= 6000 && loss <= 12;
		if( barrel )
		{
			if( finished ) state.SetInt( "dir_barrel_kills", state.GetInt( "dir_barrel_kills" ) + 1 );
			Log( "environment source=barrel id=%d actor=%d finished=%d", hit.GetInt( "dir_barrel" ), ai->entityNumber, finished );
		}
		if( clean ) ai->spawnArgs.SetBool( "dir_finish_clean", true );
		AddCombatStat( state, type, weapon, berserk, "damage", damage );
		AddCombatStat( state, type, weapon, berserk, "hits", hits );
		AddCombatStat( state, type, weapon, berserk, "kills", finished );
		AddCombatStat( state, type, weapon, berserk, "ms", finished ? elapsed : 0 );
		AddCombatStat( state, type, weapon, berserk, "clean", clean );
		Log( "combat enemy=%s weapon=%s berserk=%d hits=%d damage=%d finished=%d ms=%d net_loss=%d clean=%d actor=%d",
			type, weapon, berserk, hits, damage, finished, elapsed, loss, clean, ai->entityNumber );
	}
}

static bool ProvenSaw( idPlayer* player, const char* monsterDef )
{
	if( !HasSaw( player ) ) return false;
	const idDict& state = gameLocal.world->spawnArgs;
	const int clean = state.GetInt( CombatKey( monsterDef, "weapon_chainsaw", false, "clean" ) );
	const int kills = state.GetInt( CombatKey( monsterDef, "weapon_chainsaw", false, "kills" ) );
	return clean >= 2 && 2 * clean > kills;
}
