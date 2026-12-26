// SPDX-License-Identifier: GPL-3.0-or-later
#include "atmosphere.h"

namespace director
{
namespace
{
constexpr char distantMetal[] = "ambient_events/metal/reverberant_metal_stresses_s1";
constexpr char distantMotion[] = "motion_thuds_01";
constexpr char electricalSpark[] = "electrical_sparks";
constexpr float lightSearchRadius = 256.0f;
constexpr float maxLightRadius = 512.0f;

idEntityPtr<idLight> pulsingLight;
int pulseStartTime = 0;
float pulseScale = 1.0f;

const idSoundShader* FindCueSound( const char* name )
{
	if( !name || !*name )
	{
		return nullptr;
	}
	const idSoundShader* shader = declManager->FindSound( name, false );
	if( !shader || shader->GetNumSounds() == 0 || shader->HasDefaultSound() )
	{
		return nullptr;
	}
	const soundShaderParms_t& parms = *shader->GetParms();
	const int unsuitableFlags = SSF_LOOPING | SSF_GLOBAL | SSF_OMNIDIRECTIONAL | SSF_NO_OCCLUSION | SSF_VO | SSF_MUSIC;
	return ( parms.soundShaderFlags & unsuitableFlags ) || parms.shakes != 0.0f ? nullptr : shader;
}

const idSoundShader* FindMonsterIdle( const char* monsterDef )
{
	if( !monsterDef || !*monsterDef )
	{
		return nullptr;
	}
	const idDict* def = gameLocal.FindEntityDefDict( monsterDef, false );
	if( !def )
	{
		return nullptr;
	}
	const char* const idleSounds[] = { "snd_idle", "snd_alert_idle", "snd_chatter", "snd_footstep" };
	for( const char* key : idleSounds )
	{
		if( const idSoundShader* shader = FindCueSound( def->GetString( key ) ) )
		{
			return shader;
		}
	}
	return nullptr;
}

bool PlayCueSound( const idSoundShader* shader, const idPlayer& player, const idVec3& origin, float volume )
{
	if( !shader || gameRenderWorld->PointInArea( origin ) < 0 )
	{
		return false;
	}
	const float distance = ( origin - player.GetEyePosition() ).LengthSqr();
	const float maxDistance = shader->GetMaxDistance() * METERS_TO_DOOM;
	if( distance > maxDistance * maxDistance )
	{
		return false;
	}

	// A standalone audio emitter has no corresponding entity or AI alert event.
	soundShaderParms_t parms = {};
	parms.volume = volume;
	idSoundEmitter* emitter = gameSoundWorld->AllocSoundEmitter();
	emitter->UpdateEmitter( origin, -1, &parms );
	const float diversity = ( gameLocal.time % 991 ) / 991.0f;
	const int duration = emitter->StartSound( shader, SCHANNEL_ONE, diversity );
	emitter->Free( duration <= 0 );
	return duration > 0;
}

void PlayMaggotArrivalCue( const idPlayer& player, const idVec3& source )
{
	if( !gameRenderWorld || !gameSoundWorld || gameLocal.inCinematic || gameLocal.GetCamera() )
	{
		return;
	}
	if( !PlayCueSound( FindCueSound( "monster_demon_maggot_idle" ), player, source, -3.0f ) )
	{
		PlayCueSound( FindCueSound( "monster_demon_maggot_footstep" ), player, source, -3.0f );
	}
}

bool IsSteadyLight( const idLight& light )
{
	const renderLight_t& renderLight = light.GetRenderLight();
	if( light.GetLightDefHandle() < 0 || light.IsHidden() || !renderLight.pointLight || renderLight.parallel ||
			renderLight.referenceSound || renderLight.allowLightInViewID || renderLight.suppressLightInViewID ||
			renderLight.lightRadius.x > maxLightRadius || renderLight.lightRadius.y > maxLightRadius ||
			renderLight.lightRadius.z > maxLightRadius )
	{
		return false;
	}
	idVec3 color;
	light.GetColor( color );
	if( color.LengthSqr() < 0.01f || !color.Compare( light.GetBaseColor(), 0.001f ) )
	{
		return false;
	}
	const char* material = renderLight.shader ? renderLight.shader->GetName() : "lights/defaultPointLight";
	return idStr::Icmp( material, "lights/defaultPointLight" ) == 0 ||
			idStr::Icmp( material, "lights/squarelight1" ) == 0 ||
			idStr::Icmp( material, "lights/biground1" ) == 0 ||
			idStr::Icmp( material, "lights/squareishlight" ) == 0;
}

bool IsScriptedLight( const idLight& light )
{
	const idDict& args = light.spawnArgs;
	if( light.scriptObject.HasObject() || light.GetBindMaster() || light.cinematic || light.fl.takedamage ||
			light.targets.Num() != 0 || args.GetBool( "start_off" ) || args.GetBool( "break" ) ||
			args.GetInt( "style", "-1" ) >= 0 || args.GetInt( "levels", "1" ) != 1 || args.FindKey( "mat_demonic" ) ||
			gameLocal.program.GetDef( &type_entity, va( "$%s", light.name.c_str() ), &def_namespace ) )
	{
		return true;
	}
	for( idEntity* entity = gameLocal.spawnedEntities.Next(); entity; entity = entity->spawnNode.Next() )
	{
		for( int i = 0; i < entity->targets.Num(); ++i )
		{
			if( entity->targets[i].GetEntity() == &light )
			{
				return true;
			}
		}
	}
	return false;
}

idLight* FindCueLight( const idPlayer& player )
{
	const idVec3 eye = player.GetEyePosition();
	const int area = gameRenderWorld->PointInArea( eye );
	if( area < 0 )
	{
		return nullptr;
	}
	float bestDistance = lightSearchRadius * lightSearchRadius;
	idLight* nearest = nullptr;
	for( idEntity* entity = gameLocal.spawnedEntities.Next(); entity; entity = entity->spawnNode.Next() )
	{
		if( !entity->IsType( idLight::Type ) )
		{
			continue;
		}
		idLight* light = static_cast<idLight*>( entity );
		const idVec3& origin = light->GetRenderLight().origin;
		const float distance = ( origin - eye ).LengthSqr();
		if( distance >= bestDistance || !IsSteadyLight( *light ) || gameRenderWorld->PointInArea( origin ) != area )
		{
			continue;
		}
		trace_t trace;
		gameLocal.clip.TracePoint( trace, eye, origin, MASK_OPAQUE, &player );
		if( trace.fraction >= 0.95f && !IsScriptedLight( *light ) )
		{
			nearest = light;
			bestDistance = distance;
		}
	}
	return nearest;
}
}

const renderLight_t* LightForPresentation( const idLight& light, renderLight_t& dimmed )
{
	const renderLight_t& original = light.GetRenderLight();
	if( pulseScale == 1.0f || pulsingLight.GetEntity() != &light || !IsSteadyLight( light ) )
	{
		return &original;
	}

	// Keep color, activation, reference sounds and save data owned by idLight.
	dimmed = original;
	dimmed.shaderParms[SHADERPARM_RED] *= pulseScale;
	dimmed.shaderParms[SHADERPARM_GREEN] *= pulseScale;
	dimmed.shaderParms[SHADERPARM_BLUE] *= pulseScale;
	return &dimmed;
}

void ClearLights()
{
	idLight* light = pulsingLight.GetEntity();
	pulsingLight = nullptr;
	pulseScale = 1.0f;
	if( gameRenderWorld && light && light->GetLightDefHandle() >= 0 )
	{
		gameRenderWorld->UpdateLightDef( light->GetLightDefHandle(), &light->GetRenderLight() );
	}
}

void UpdateLights()
{
	idLight* light = pulsingLight.GetEntity();
	if( !light )
	{
		return;
	}
	constexpr float pulse[] = { 0.56f, 0.92f, 0.47f, 0.76f, 0.91f };
	constexpr int pulseStepMs = 90;
	const int elapsed = gameLocal.time - pulseStartTime;
	const int step = elapsed / pulseStepMs;
	if( !gameRenderWorld || gameLocal.inCinematic || gameLocal.GetCamera() || elapsed < 0 ||
			step >= static_cast<int>( sizeof( pulse ) / sizeof( pulse[0] ) ) || !IsSteadyLight( *light ) )
	{
		ClearLights();
		return;
	}
	if( pulseScale != pulse[step] )
	{
		pulseScale = pulse[step];
		renderLight_t dimmed;
		gameRenderWorld->UpdateLightDef( light->GetLightDefHandle(), LightForPresentation( *light, dimmed ) );
	}
}

bool Cue( idPlayer* player, const idVec3& source, int variant, const char* monsterDef )
{
	if( !player || !gameRenderWorld || !gameSoundWorld || gameLocal.inCinematic || gameLocal.GetCamera() || variant < 0 )
	{
		return false;
	}
	switch( variant % 3 )
	{
		case 1:
			if( PlayCueSound( FindMonsterIdle( monsterDef ), *player, source, -9.0f ) )
			{
				return true;
			}
			return PlayCueSound( FindCueSound( distantMotion ), *player, source, -12.0f );
		case 2:
			if( idLight* light = FindCueLight( *player ) )
			{
				ClearLights();
				pulsingLight = light;
				pulseStartTime = gameLocal.time;
				UpdateLights();
				PlayCueSound( FindCueSound( electricalSpark ), *player, light->GetRenderLight().origin, -9.0f );
				return true;
			}
			break;
	}
	return PlayCueSound( FindCueSound( distantMetal ), *player, source, -12.0f );
}
}
