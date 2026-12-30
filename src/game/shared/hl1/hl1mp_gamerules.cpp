//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life 1 deathmatch rules, after CHalfLifeMultiplay
//
//=============================================================================//

#include "cbase.h"
#include "hl1mp_gamerules.h"

#ifndef CLIENT_DLL
	#include "hl1_gamerules.h"
	#include "hl1_player.h"
	#include "game.h"
	#include "filesystem.h"
	#include "items.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

REGISTER_GAMERULES_CLASS( CHL1MultiplayRules );

// ------------------------------------------------------------------------------------- //
// CHL1MultiplayRules shared implementation.
// ------------------------------------------------------------------------------------- //

int CHL1MultiplayRules::Damage_GetShowOnHud( void )
{
	return DMG_POISON | DMG_ACID | DMG_DISSOLVE | DMG_DROWN | DMG_BURN | DMG_SLOWBURN | DMG_NERVEGAS | DMG_RADIATION | DMG_SHOCK;
}

bool CHL1MultiplayRules::ShouldCollide( int collisionGroup0, int collisionGroup1 )
{
	if ( collisionGroup0 == COLLISION_GROUP_PLAYER_MOVEMENT )
		collisionGroup0 = COLLISION_GROUP_PLAYER;
	if ( collisionGroup1 == COLLISION_GROUP_PLAYER_MOVEMENT )
		collisionGroup1 = COLLISION_GROUP_PLAYER;

	if ( collisionGroup0 > collisionGroup1 )
		V_swap( collisionGroup0, collisionGroup1 );

	return BaseClass::ShouldCollide( collisionGroup0, collisionGroup1 );
}

#ifndef CLIENT_DLL

//-----------------------------------------------------------------------------
// Deathmatch
//-----------------------------------------------------------------------------
// the models that come with Half-Life Deathmatch
static const char *s_pszPlayerModels[] =
{
	"barney", "gina", "gman", "gordon", "helmet",
	"hgrunt", "rfink", "robo", "scientist", "zombie",
};

// the listed name matching this one, which may also be a path; or NULL
static const char *HL1_FindPlayerModel( const char *pszName )
{
	char szBase[32];
	V_FileBase( pszName, szBase, sizeof( szBase ) );

	for ( int i = 0; i < ARRAYSIZE( s_pszPlayerModels ); i++ )
	{
		if ( !V_stricmp( szBase, s_pszPlayerModels[i] ) )
			return s_pszPlayerModels[i];
	}
	return NULL;
}

const char *HL1_PlayerModelPath( const char *pszName )
{
	static char szModel[MAX_PATH];
	Q_snprintf( szModel, sizeof( szModel ), "models/player/mp/%s/%s.mdl", pszName, pszName );
	return filesystem->FileExists( szModel, "GAME" ) ? szModel : "models/player.mdl";
}

void HL1_SetPlayerModelCvar( CBasePlayer *pPlayer, const char *pszName )
{
	if ( V_stricmp( engine->GetClientConVarValue( pPlayer->entindex(), "cl_playermodel" ), pszName ) )
		engine->ClientCommand( pPlayer->edict(), "cl_playermodel \"%s\"\n", pszName );
}

bool HL1_CanChange( CBasePlayer *pPlayer, float flNextTime, const char *pszWhat )
{
	if ( gpGlobals->curtime >= flNextTime )
		return true;

	ClientPrint( pPlayer, HUD_PRINTTALK, UTIL_VarArgs( "* Wait %d seconds before changing %s again\n",
		(int)ceil( flNextTime - gpGlobals->curtime ), pszWhat ) );
	return false;
}

const char *CHL1MultiplayRules::SetupPlayerModel( CBasePlayer *pPlayer )
{
	const char *pszName = HL1_FindPlayerModel( engine->GetClientConVarValue( pPlayer->entindex(), "cl_playermodel" ) );
	return HL1_PlayerModelPath( pszName ? pszName : "gordon" );
}

// called when any of the player's settings change, not only the model
void CHL1MultiplayRules::ClientSettingsChanged( CBasePlayer *pPlayer )
{
	BaseClass::ClientSettingsChanged( pPlayer );

	// not spawned yet: Spawn() will pick it up
	if ( !pPlayer->GetModelPtr() || !pPlayer->IsAlive() )
		return;

	const char *pszModel = SetupPlayerModel( pPlayer );
	if ( !V_stricmp( STRING( pPlayer->GetModelName() ), pszModel ) )
		return;

	CHL1_Player *pHL1Player = ToHL1Player( pPlayer );
	if ( !HL1_CanChange( pPlayer, pHL1Player->m_flNextModelChangeTime, "model" ) )
	{
		// put their setting back to what they are wearing
		const char *pszCurrent = HL1_FindPlayerModel( STRING( pPlayer->GetModelName() ) );
		if ( pszCurrent )
		{
			HL1_SetPlayerModelCvar( pPlayer, pszCurrent );
		}
		return;
	}

	pHL1Player->m_flNextModelChangeTime = gpGlobals->curtime + HL1_CHANGE_INTERVAL;
	pPlayer->SetModel( pszModel );

	// setting a model resets the player's size
	if ( pPlayer->GetFlags() & FL_DUCKING )
		UTIL_SetSize( pPlayer, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	else
		UTIL_SetSize( pPlayer, VEC_HULL_MIN, VEC_HULL_MAX );
}

CHL1MultiplayRules::CHL1MultiplayRules()
{
	// the base constructor can only reach the base version
	RefreshSkillData( true );
}

// Not in the constructor, which runs before precaching is allowed
void CHL1MultiplayRules::Precache( void )
{
	BaseClass::Precache();

	// anyone may switch to any of these at any time, so load them with the map
	CBaseEntity::PrecacheModel( "models/player.mdl" );
	for ( int i = 0; i < ARRAYSIZE( s_pszPlayerModels ); i++ )
	{
		CBaseEntity::PrecacheModel( HL1_PlayerModelPath( s_pszPlayerModels[i] ) );
	}
}

static void HL1_SetSkillValue( const char *pszName, float flValue )
{
	ConVarRef var( pszName );
	var.SetValue( flValue );
}

// Damage values the original hard-codes over skill.cfg in multiplayer
void CHL1MultiplayRules::RefreshSkillData( bool forceUpdate )
{
	BaseClass::RefreshSkillData( forceUpdate );

	HL1_SetSkillValue( "sk_suitcharger", 30 );
	HL1_SetSkillValue( "sk_plr_dmg_crowbar", 25 );
	HL1_SetSkillValue( "sk_plr_dmg_9mm_bullet", 12 );
	HL1_SetSkillValue( "sk_plr_dmg_357_bullet", 50 );
	HL1_SetSkillValue( "sk_plr_dmg_mp5_grenade", 100 );
	HL1_SetSkillValue( "sk_plr_dmg_buckshot", 20 );
	HL1_SetSkillValue( "sk_plr_dmg_xbow_bolt_plr", 20 );
	HL1_SetSkillValue( "sk_plr_dmg_rpg", 120 );
	HL1_SetSkillValue( "sk_plr_dmg_egon_wide", 20 );
	HL1_SetSkillValue( "sk_plr_dmg_egon_narrow", 10 );
	HL1_SetSkillValue( "sk_plr_dmg_grenade", 100 );
	HL1_SetSkillValue( "sk_plr_dmg_satchel", 120 );
	HL1_SetSkillValue( "sk_plr_dmg_tripmine", 150 );
	HL1_SetSkillValue( "sk_plr_dmg_hornet", 10 );
}

bool CHL1MultiplayRules::ClientCommand( CBaseEntity *pEdict, const CCommand &args )
{
	if ( BaseClass::ClientCommand( pEdict, args ) )
		return true;

	CBasePlayer *pPlayer = ToBasePlayer( pEdict );
	return pPlayer && pPlayer->ClientCommand( args );
}

void CHL1MultiplayRules::InitDefaultAIRelationships( void )
{
	HL1_InitDefaultAIRelationships();
}

void CHL1MultiplayRules::RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore )
{
	HL1_RadiusDamage( info, vecSrc, flRadius, iClassIgnore );
}

void CHL1MultiplayRules::PlayerSpawn( CBasePlayer *pPlayer )
{
	pPlayer->EquipSuit();

	// a map's game_player_equip replaces the default loadout
	bool bAddDefault = true;
	CBaseEntity *pEquip = NULL;
	while ( ( pEquip = gEntList.FindEntityByClassname( pEquip, "game_player_equip" ) ) != NULL )
	{
		pEquip->Touch( pPlayer );
		bAddDefault = false;
	}

	if ( bAddDefault )
	{
		pPlayer->GiveNamedItem( "weapon_crowbar" );
		pPlayer->GiveNamedItem( "weapon_glock" );
		pPlayer->GiveAmmo( 68, "9mmRound" );
	}
}

bool CHL1MultiplayRules::CanHavePlayerItem( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon )
{
	// with mp_weaponstay, a weapon you already carry gives you nothing
	if ( weaponstay.GetInt() > 0 && !( pWeapon->GetWeaponFlags() & ITEM_FLAG_LIMITINWORLD ) &&
			pPlayer->Weapon_OwnsThisType( pWeapon->GetClassname(), pWeapon->GetSubType() ) )
	{
		return false;
	}

	return HL1_CanHaveSatchel( pPlayer, pWeapon ) && BaseClass::CanHavePlayerItem( pPlayer, pWeapon );
}

//-----------------------------------------------------------------------------
// Purpose: The callers add the current time themselves, so these mustn't, as
//			CMultiplayRules' own do
//-----------------------------------------------------------------------------
float CHL1MultiplayRules::FlWeaponRespawnTime( CBaseCombatWeapon *pWeapon )
{
	// with mp_weaponstay only the limited weapons make anyone wait
	if ( weaponstay.GetInt() > 0 && !( pWeapon->GetWeaponFlags() & ITEM_FLAG_LIMITINWORLD ) )
		return 0.0f;

	return 20.0f;
}

float CHL1MultiplayRules::FlItemRespawnTime( CItem *pItem )
{
	// ammo comes back sooner than the other items
	if ( !Q_strncmp( pItem->GetClassname(), "ammo_", 5 ) )
		return 20.0f;

	return 30.0f;
}

void CHL1MultiplayRules::DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info )
{
	CBaseEntity *pInflictor = info.GetInflictor();
	CBasePlayer *pScorer = GetDeathScorer( info.GetAttacker(), pInflictor, pVictim );

	const char *pszWeapon = "world";
	if ( pScorer && pInflictor == pScorer )
	{
		if ( pScorer->GetActiveWeapon() )
			pszWeapon = pScorer->GetActiveWeapon()->GetClassname();
	}
	else if ( pInflictor )
	{
		pszWeapon = pInflictor->GetClassname();
	}

	const char *rgPrefixes[] = { "weapon_", "monster_", "func_" };
	for ( int i = 0; i < ARRAYSIZE( rgPrefixes ); i++ )
	{
		int iLen = Q_strlen( rgPrefixes[i] );
		if ( !Q_strncmp( pszWeapon, rgPrefixes[i], iLen ) )
		{
			pszWeapon += iLen;
			break;
		}
	}

	int iAttackerID = 0;
	if ( pScorer )
	{
		iAttackerID = pScorer->GetUserID();
	}

	IGameEvent *event = gameeventmanager->CreateEvent( "player_death" );
	if ( event )
	{
		event->SetInt( "userid", pVictim->GetUserID() );
		event->SetInt( "attacker", iAttackerID );
		event->SetString( "weapon", pszWeapon );
		event->SetInt( "priority", 7 );
		gameeventmanager->FireEvent( event );
	}
}

#endif // !CLIENT_DLL
