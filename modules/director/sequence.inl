// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the Director namespace.

static constexpr int MaxSequenceLength = 32;
static constexpr int MaxSequenceTail = 3;
static constexpr const char* SequenceMonster = "monster_demon_cherub";

static bool SequenceTargetKey( const char* key )
{
	if( idStr::Icmpn( key, "target", 6 ) ) return false;
	key += 6;
	return key[strspn( key, "0123456789" )] == '\0';
}

static bool SequenceKeys( const idDict& args, std::initializer_list<const char*> allowed, bool allowNumberedTargets )
{
	for( int i = 0; i < args.GetNumKeyVals(); ++i )
	{
		const idStr& key = args.GetKeyVal( i )->GetKey();
		if( key == "classname" || key == "name" || key == "origin" || key == "target" ) continue;
		if( allowNumberedTargets && SequenceTargetKey( key ) ) continue;
		if( std::none_of( allowed.begin(), allowed.end(), [&key]( const char* other ) { return key == other; } ) ) return false;
	}
	return true;
}

static idEntity* SequenceEntity( const char* name, const char* definition, const idTypeInfo& type )
{
	idEntity* ent = name[0] ? gameLocal.FindEntity( name ) : NULL;
	if( !ent || ent->GetType() != &type || idStr::Icmp( ent->GetEntityDefName(), definition ) ||
		ent->HasSignal( SIG_TRIGGER ) || Scripted( name ) ) return NULL;
	return ent;
}

static idEntity* SequenceRelay( const char* name )
{
	idEntity* relay = SequenceEntity( name, "trigger_relay", idTrigger_Multi::Type );
	if( !relay ) return NULL;
	const idDict& args = relay->spawnArgs;
	return args.GetBool( "noTouch" ) && !args.GetString( "call" )[0] && !args.GetBool( "triggerWithSelf" )
		? relay : NULL;
}

static idAI* DormantSequenceActor( const char* name )
{
	idAI* actor = static_cast<idAI*>( SequenceEntity( name, SequenceMonster, idAI::Type ) );
	if( !actor || actor->health <= 0 || !actor->IsHidden() || actor->fl.takedamage || actor->GetEnemy() ||
		actor->GetPhysics()->GetContents() || actor->spawnArgs.GetInt( "hide" ) != 2 ||
		actor->spawnArgs.GetString( "on_activate" )[0] ||
		idStr::Icmp( actor->scriptObject.GetTypeName(), SequenceMonster ) ) return NULL;
	const int* activated = reinterpret_cast<const int*>( actor->scriptObject.GetVariable( "AI_ACTIVATED", ev_boolean ) );
	return activated && !*activated ? actor : NULL;
}

struct SequenceLink
{
	const char* relay;
	const char* actor;
};

// A removal-only target is safe if it points to every death relay in this chain and nothing else.
static bool SequenceCleanup( idMapFile* map, const idDict& refs,
	const char* name, const SequenceLink* links, int count )
{
	if( !name[0] ) return true;
	idMapEntity* removal = map->FindEntity( name );
	if( !removal || refs.GetInt( name ) != 1 ||
		!SequenceEntity( name, "func_remove", idTarget_Remove::Type ) ||
		!SequenceKeys( removal->epairs, { "noflood" }, true ) ) return false;
	int targets = 0;
	for( int i = 0; i < removal->epairs.GetNumKeyVals(); ++i )
	{
		const idKeyValue* kv = removal->epairs.GetKeyVal( i );
		if( !SequenceTargetKey( kv->GetKey() ) ) continue;
		int link = 1;
		while( link < count && kv->GetValue().Icmp( links[link].relay ) ) ++link;
		if( link == count ) return false;
		++targets;
	}
	return targets == count - 1;
}

static int ReadSequence( idMapFile* map, const idDict& refs, const idDict& removals,
	const char* head, SequenceLink* links )
{
	const char* relayName = head;
	const char* cleanupName = "";
	for( int count = 0; count < MaxSequenceLength; ++count )
	{
		const idMapEntity* relay = map->FindEntity( relayName );
		if( !relay || !SequenceRelay( relayName ) || !SequenceKeys( relay->epairs, { "delay", "noflood" }, false ) ) return 0;
		if( count == 1 ) cleanupName = removals.GetString( relayName );
		if( refs.GetInt( relayName ) != ( cleanupName[0] ? 2 : 1 ) ||
			idStr::Icmp( cleanupName, removals.GetString( relayName ) ) ||
			( count && relay->epairs.GetFloat( "delay" ) != 0.0f ) ) return 0;

		const char* actorName = relay->epairs.GetString( "target" );
		if( !actorName[0] ) return 0;
		const idMapEntity* actor = map->FindEntity( actorName );
		if( !actor || refs.GetInt( actorName ) != 1 || !DormantSequenceActor( actorName ) ||
			!SequenceKeys( actor->epairs,
				{ "anim", "angle", "hide", "not_easy", "not_medium", "not_hard", "not_nightmare", "on_activate" }, false ) ) return 0;

		links[count] = { relayName, actorName };
		relayName = actor->epairs.GetString( "target" );
		if( !relayName[0] )
			return SequenceCleanup( map, refs, cleanupName, links, count + 1 ) ? count + 1 : 0;
	}
	return 0;
}

static void MarkSequences( idMapFile* map, const idDict& refs )
{
	if( !CampaignDataAvailable() ) return;
	idDict starters;
	idDict removals;
	for( int i = 0; i < map->GetNumEntities(); ++i )
	{
		const idDict& args = map->GetEntity( i )->epairs;
		const char* name = args.GetString( "name" );
		if( !name[0] ) continue;
		const char* type = args.GetString( "classname" );
		const bool starter = !idStr::Icmp( type, "trigger_once" ) && !refs.GetInt( name ) &&
			SequenceKeys( args, { "model" }, true ) && SequenceEntity( name, type, idTrigger_Multi::Type );
		const bool removal = !idStr::Icmp( type, "func_remove" ) && SequenceKeys( args, { "noflood" }, true ) &&
			SequenceEntity( name, type, idTarget_Remove::Type );
		if( !starter && !removal ) continue;
		idDict& incoming = starter ? starters : removals;
		for( int k = 0; k < args.GetNumKeyVals(); ++k )
		{
			const idKeyValue* kv = args.GetKeyVal( k );
			if( SequenceTargetKey( kv->GetKey() ) && kv->GetValue().Length() ) incoming.Set( kv->GetValue(), name );
		}
	}

	idDict& state = gameLocal.world->spawnArgs;
	for( int i = 0; i < starters.GetNumKeyVals(); ++i )
	{
		SequenceLink links[MaxSequenceLength];
		const int count = ReadSequence( map, refs, removals, starters.GetKeyVal( i )->GetKey(), links );
		if( count < 2 ) continue;
		for( int link = Max( 1, count - MaxSequenceTail ); link < count; ++link )
		{
			const char* name = links[link].relay;
			state.Set( va( "dir_seq_actor_%s", name ), links[link].actor );
			state.Set( va( "dir_seq_previous_%s", name ), links[link - 1].actor );
			state.Set( va( "dir_seq_next_%s", name ), link + 1 < count ? links[link + 1].relay : "" );
		}
		Log( "sequence head=%s length=%d", links[0].relay, count );
	}
}

static bool SequenceOnlyTarget( const idEntity* source, const idEntity* target )
{
	return target ? source->targets.Num() == 1 && source->targets[0].GetEntity() == target : !source->targets.Num();
}

static bool RestSequence( idEntity* trigger, idEntity* activator )
{
	if( !Running() ) return false;
	idDict& state = gameLocal.world->spawnArgs;
	const char* name = trigger->GetName();
	const char* previous = state.GetString( va( "dir_seq_previous_%s", name ) );
	if( !previous[0] ) return false;
	idPlayer* player = gameLocal.GetLocalPlayer();
	if( !player || activator != player || player->health <= 0 || player->noclip || player->spectating ||
		player->GetExpansionType() != GAME_BASE || !CampaignDataAvailable() || gameLocal.inCinematic ||
		gameLocal.GetCamera() || player->GetPrivateCameraView() || player->IsHidden() || player->IsInTeleport() ) return false;

	// The AI forwards its attacker and its health is already zero or below during the death event.
	idEntity* predecessor = SequenceEntity( previous, SequenceMonster, idAI::Type );
	if( !predecessor || predecessor->health > 0 || !SequenceOnlyTarget( predecessor, trigger ) ) return false;

	idEntity* relay = trigger;
	int cost = 0;
	for( int count = 1; count <= MaxSequenceTail; ++count )
	{
		const char* relayName = relay->GetName();
		if( SequenceRelay( relayName ) != relay ) return false;
		idAI* actor = DormantSequenceActor( state.GetString( va( "dir_seq_actor_%s", relayName ) ) );
		if( !actor || !SequenceOnlyTarget( relay, actor ) ) return false;
		cost += Weight( actor->GetEntityDefName() );
		const char* next = state.GetString( va( "dir_seq_next_%s", relayName ) );
		if( next[0] )
		{
			relay = SequenceRelay( next );
			if( !relay || !SequenceOnlyTarget( actor, relay ) ) return false;
			continue;
		}
		if( !SequenceOnlyTarget( actor, NULL ) ) return false;

		const idStr usedKey = va_str( "dir_seq_cut_%s", relayName );
		const char* cutoff = state.GetString( usedKey );
		const int activeMode = state.GetInt( "dir_mode" );
		if( cutoff[0] ) return activeMode == 2 && !idStr::Icmp( cutoff, name );
		if( !cost || ( state.GetInt( "dir_saved" ) + cost ) * 10 > state.GetInt( "dir_base" ) ) return false;
		const float supplies = Supplies( player );
		const float arsenal = Arsenal( player, supplies );
		if( supplies >= ThinReserve && arsenal >= 0.25f ) return false;
		Log( "sequence_rest relay=%s count=%d cost=%d pool=%.2f ammo=%.2f mode=%d", name, count, cost,
			supplies, arsenal, activeMode );
		if( activeMode != 2 ) return false;
		state.Set( usedKey, name );
		CreditOmission( state, cost );
		return true;
	}
	return false;
}
