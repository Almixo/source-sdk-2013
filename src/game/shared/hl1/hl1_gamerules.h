//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//
//
//=============================================================================//

#ifndef HL1_GAMERULES_H
#define HL1_GAMERULES_H
#pragma once

#include "gamerules.h"
#include "singleplay_gamerules.h"

#ifdef CLIENT_DLL
	#define CHalfLife1 C_HalfLife1
#endif

class CHalfLife1 : public CSingleplayRules
{
public:

	DECLARE_CLASS( CHalfLife1, CSingleplayRules );

	// Damage Queries.
	virtual int		Damage_GetShowOnHud( void );

	// Client/server shared implementation.
	virtual bool ShouldCollide( int collisionGroup0, int collisionGroup1 );

#ifndef CLIENT_DLL

	CHalfLife1();
	virtual ~CHalfLife1() {}

	virtual bool			ClientCommand( CBaseEntity *pEdict, const CCommand &args );
	virtual void			PlayerSpawn( CBasePlayer *pPlayer );

	virtual void			InitDefaultAIRelationships( void );
	virtual const char *	AIClassText( int classType );
	virtual const char *	GetGameDescription( void );
	virtual float			FlPlayerFallDamage( CBasePlayer *pPlayer );

	// Ammo
	virtual void			PlayerThink( CBasePlayer *pPlayer );
	bool					CanHavePlayerItem( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );

	// Original HL1 single player weapon switching
	virtual bool			FShouldSwitchWeapon( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
	virtual bool			SwitchToNextBestWeapon( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon );

	void					RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore );

	int						DefaultFOV( void ) { return 90; }

#endif
};

#ifndef CLIENT_DLL
// shared with the deathmatch rules
void HL1_InitDefaultAIRelationships( void );
bool HL1_CanHaveSatchel( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
void HL1_RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrcIn, float flRadius, int iClassIgnore );
#endif

#endif // HL1_GAMERULES_H
