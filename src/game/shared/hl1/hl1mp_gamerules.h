//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life 1 deathmatch rules
//
//=============================================================================//

#ifndef HL1MP_GAMERULES_H
#define HL1MP_GAMERULES_H
#pragma once

#include "multiplay_gamerules.h"

//-----------------------------------------------------------------------------
// Deathmatch, after CHalfLifeMultiplay in the original HL1
//-----------------------------------------------------------------------------
class CHL1MultiplayRules : public CMultiplayRules
{
public:

	DECLARE_CLASS( CHL1MultiplayRules, CMultiplayRules );

	virtual int		Damage_GetShowOnHud( void );
	virtual bool	ShouldCollide( int collisionGroup0, int collisionGroup1 );

	// network settings such as cl_updaterate may be changed mid-game, as in HL2:DM
	virtual bool	IsConnectedUserInfoChangeAllowed( CBasePlayer *pPlayer ) { return true; }

#ifndef CLIENT_DLL

	CHL1MultiplayRules();

	virtual void			Precache( void );
	virtual void			RefreshSkillData( bool forceUpdate );
	virtual const char *	GetGameDescription( void ) { return "Half-Life Deathmatch"; }
	virtual void			InitDefaultAIRelationships( void );
	virtual void			RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore );
	virtual void			PlayerSpawn( CBasePlayer *pPlayer );
	virtual bool			CanHavePlayerItem( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
	// how long until they come back, in seconds
	virtual float			FlWeaponRespawnTime( CBaseCombatWeapon *pWeapon );
	virtual float			FlItemRespawnTime( CItem *pItem );
	virtual void			DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	virtual bool			ClientCommand( CBaseEntity *pEdict, const CCommand &args );
	virtual int				DefaultFOV( void ) { return 90; }

	virtual void			ClientSettingsChanged( CBasePlayer *pPlayer );

	// the model to spawn with. Team play overrides this to give each team its own
	virtual const char *	SetupPlayerModel( CBasePlayer *pPlayer );

#endif
};

#ifndef CLIENT_DLL
// models/player/mp/<name>/<name>.mdl, or models/player.mdl if the game doesn't have it
const char *HL1_PlayerModelPath( const char *pszName );
// keeps the player's cl_playermodel matching what they are really using
void HL1_SetPlayerModelCvar( CBasePlayer *pPlayer, const char *pszName );

// how long between a player's team or model changes
#define HL1_CHANGE_INTERVAL		5.0f
// whether flNextTime has come. Tells the player how long to wait if not
bool HL1_CanChange( CBasePlayer *pPlayer, float flNextTime, const char *pszWhat );
#endif

#endif // HL1MP_GAMERULES_H
