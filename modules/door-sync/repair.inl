// SPDX-License-Identifier: GPL-3.0-or-later

// Called after the frame's physics and events. A restored door may be asleep
// indefinitely, so neither leaf can rely on Think() to notice the mismatch.
void idDoor::RepairSplitDoors()
{
	for( idEntity* ent = gameLocal.spawnedEntities.Next(); ent; ent = ent->spawnNode.Next() )
	{
		if( ent->GetType() != &idDoor::Type )
		{
			continue;
		}

		idDoor* master = static_cast<idDoor*>( ent );
		if( master->moveMaster != master || !master->trigger || !master->activateChain ||
				master->activateChain->GetType() != &idDoor::Type )
		{
			continue;
		}

		idDoor* slave = static_cast<idDoor*>( master->activateChain );
		if( slave->moveMaster != master || slave->activateChain || !master->pos1.Compare( slave->pos1, 0.1f ) )
		{
			continue;
		}

		idDoor* closed = master->moverState == MOVER_POS1 ? master : slave;
		idDoor* open = closed == master ? slave : master;
		if( closed->moverState != MOVER_POS1 || open->moverState != MOVER_POS2 )
		{
			continue;
		}

		auto automatic = []( idDoor* door )
		{
			return door->enabled && !door->IsHidden() && !door->IsLocked() && !door->noTouch &&
				   !door->syncLock.Length() && !door->requires.Length() && !door->companionDoor &&
				   !door->GetBindMaster() && !door->move_thread && !door->blocked && !door->crusher &&
				   door->duration > 0 && door->wait > 0 && !door->spawnArgs.GetBool( "toggle" ) &&
				   !door->spawnArgs.GetBool( "continuous" );
		};
		if( !automatic( master ) || !automatic( slave ) || closed->targets.Num() ||
				closed->HasSignal( SIG_MOVER_1TO2 ) || closed->HasSignal( SIG_MOVER_POS2 ) )
		{
			continue;
		}

		// GotoPosition2 delegates to the master and can ignore a closed slave.
		// Only move the closed leaf. Give the master a return event if it was
		// already open, since the slave's own return cannot close its master.
		open->CancelEvents( &EV_Mover_ReturnToPos1 );
		closed->CancelEvents( &EV_Mover_ReturnToPos1 );
		closed->SetMoverState( MOVER_1TO2, gameLocal.slow.time );
		master->Event_OpenPortal();
		if( open == master )
		{
			master->PostEventMS( &EV_Mover_ReturnToPos1, closed->duration + SEC2MS( master->wait ) );
		}
		gameLocal.DPrintf( "Synchronizing split door %s with %s\n", closed->name.c_str(), open->name.c_str() );
	}
}
