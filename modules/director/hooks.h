// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class idPlayer;
class idItem;
class idActor;
class idEntity;
class idAI;

namespace director
{
void LoadingSlot( const char* slot );
void AmmoPickedUp( idPlayer* player, idItem* item );
void Damaged( idActor* victim, idEntity* inflictor, idEntity* attacker, const char* damageDef, int healthLost, bool lethal );
void Killed( idAI* ai, idEntity* attacker );
bool Rest( idEntity* trigger, idEntity* activator );
}
