//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "basecombatweapon_shared.h"

#ifndef BASEHLCOMBATWEAPON_SHARED_H
#define BASEHLCOMBATWEAPON_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#if defined( CLIENT_DLL )
#define CBaseHL1CombatWeapon C_BaseHL1CombatWeapon
#endif

class CBaseHL1CombatWeapon : public CBaseCombatWeapon
{
	DECLARE_CLASS( CBaseHL1CombatWeapon, CBaseCombatWeapon );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
public:

    void Spawn( void );

	// which buttons get acted on, in the order Half-Life does it
	void ItemPostFrame( void ) override;

	// clicks once, then stays quiet until the fire buttons are let go
	bool PlayEmptySound( void );

	// like HL1, a weapon can fire this long after being drawn, even if the
	// draw animation is still playing
	virtual float GetDeployTime( void ) const { return 0.5f; }
	bool DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt ) override;

	// HL1 reloads also take a fixed time, 0 waits for the reload animation
	virtual float GetReloadTime( void ) const { return 0.0f; }
	bool DefaultReload( int iClipSize1, int iClipSize2, int iActivity );
	bool Reload( void ) override;
	const char *GetPModel( void ) const;

    void OnPickedUp( CBaseCombatCharacter *pNewOwner );
    void Detach( void ) override;

    int GetPlayerModelIndex( void ) const { return modelinfo->GetModelIndex( GetPModel() ); }
    int GetWorldModelIndex( void ) const { return modelinfo->GetModelIndex( GetWorldModel() ); }

// Server Only Methods
#if !defined( CLIENT_DLL )
	virtual void Precache();

	//int GetPModelIndex( void );

	void FallInit( void );						// prepare to fall to the ground
	void FallThink( void );						// make the weapon fall to the ground after spawning

	void EjectShell( CBaseEntity *pPlayer, int iType );
#else

	virtual void	AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles );
	virtual	float	CalcViewmodelBob( void );
        
#endif

private:
    CNetworkVar( int, m_iPlayerModelIndex );
	bool m_bEmptySoundPlayed;
};

#endif // BASEHLCOMBATWEAPON_SHARED_H
