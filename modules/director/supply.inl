// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside director. Only the residual supply credit crosses a chapter.
static supply::Account ReadAccount( const idDict& state )
{
	return { state.GetInt( "dir_supply" ), state.GetInt( "dir_offset" ) };
}

static void CreditOmission( idDict& state, int cost )
{
	supply::Account account = ReadAccount( state );
	account.Omit( cost );
	state.SetInt( "dir_offset", account.offset );
	state.SetInt( "dir_saved", state.GetInt( "dir_saved" ) + cost );
}

static void FundEncounter( idDict& state, const char* type )
{
	supply::Account account = ReadAccount( state );
	const int before = account.credit;
	const int cost = supply::EstimateCost( type );
	account.Deliver( cost );
	state.SetInt( "dir_supply", account.credit );
	state.SetInt( "dir_offset", account.offset );
	Log( "supply encounter=%s expected=%d earned=%d credit=%d offset=%d", type, cost,
		account.credit - before, account.credit, account.offset );
}

static void MarkBox( const idDict& raw, idEntity* ent, const char* type )
{
	if( idStr::Icmpn( type, "ammo_", 5 ) || !supply::FindBox( type ) ||
		!ent->IsType( idItem::Type ) ||
		idStr::Icmp( ent->GetEntityDefName(), type ) ) return;
	// Retail boxes have inv_item metadata. Only accept that key, never a
	// map-authored inv_ammo_* value or a compound inventory grant.
	for( const idKeyValue* kv = raw.MatchPrefix( "inv_" ); kv; kv = raw.MatchPrefix( "inv_", kv ) )
		if( kv->GetKey().Icmp( "inv_item" ) ) return;
	ent->spawnArgs.SetBool( "dir_box", true );
}

// The native pickup must already have passed BOTH GiveToPlayer calls. Charging
// in GiveItem itself would risk double counting the prediction and update.
void AmmoPickedUp( idPlayer* player, idItem* item )
{
	if( !Running() || !player || player != gameLocal.GetLocalPlayer() ||
			!item->spawnArgs.GetBool( "dir_box" ) || item->spawnArgs.GetBool( "dropped" ) ) return;
	idDict& state = gameLocal.world->spawnArgs;
	const supply::Box* box = supply::FindBox( item->GetEntityDefName() );
	if( !box || state.GetInt( "dir_mode" ) != 2 ) return;
	item->spawnArgs.Delete( "dir_box" );
	idInventory& inventory = player->inventory;
	const int index = inventory.AmmoIndexForAmmoClass( box->stat );
	if( index <= 0 || index >= AMMO_NUMTYPES ) return;
	const int reserve = inventory.GetInventoryAmmoForType( index );
	const int credit = state.GetInt( "dir_supply" );
	const int extra = supply::Extra( *box, credit, reserve, inventory.MaxAmmoForAmmoClass( player, box->stat ) );
	if( extra ) inventory.SetInventoryAmmoForType( index, reserve + extra );
	const int received = inventory.GetInventoryAmmoForType( index ) - reserve;
	state.SetInt( "dir_supply", credit - received * box->cost );
	Log( "supply pickup=%s actor=%d base_reserve=%d extra=%d credit=%d", box->type, item->entityNumber,
		reserve, received, state.GetInt( "dir_supply" ) );

	// The pre-pickup sample excludes a player who just escaped scarcity.
	// Any compensation in a cluster of pickups takes priority.
	if( credit || item->targets.Num() || Scripted( item->GetName() ) || item->GetBindMaster() )
	{
		if( state.FindKey( "dir_pickup_at" ) )
		{
			state.Delete( "dir_pickup_at" );
			Log( "pickup-response cancel reason=protected_box" );
		}
		state.SetBool( "dir_pickup_ready", false );
		return;
	}
	const int now = gameLocal.time;
	if( !supply::ResponseBox( *box, credit, state.GetBool( "dir_pickup_used" ) ) ||
		!state.GetBool( "dir_pickup_ready" ) || now - state.GetInt( "dir_sample", -1000 ) > 300 ||
		state.FindKey( "dir_pickup_at" ) || state.FindKey( "dir_lock_door" ) || state.FindKey( "dir_ambush_actor" ) ||
		( item->GetPhysics()->GetOrigin() - player->GetPhysics()->GetOrigin() ).LengthSqr() > Square( 128.0f ) ) return;
	state.SetInt( "dir_pickup_at", now );
	state.SetVector( "dir_pickup_origin", player->GetPhysics()->GetOrigin() );
	Log( "pickup-response armed actor=%d", item->entityNumber );
}
