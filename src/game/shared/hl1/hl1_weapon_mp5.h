//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//
//
//=============================================================================//

#ifndef WEAPONMP5_H
#define WEAPONMP5_H

#include "hl1_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CWeaponMP5 C_WeaponMP5
#endif

class CWeaponMP5 : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponMP5, CBaseHL1CombatWeapon );
public:
	virtual float GetReloadTime( void ) const { return 1.5f; }
	virtual bool HasCodedShell( void ) const { return true; }

	CWeaponMP5();

	void	Precache( void );
	virtual int	GetDefaultClip1( void ) const;
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	void	DryFire( void );
	void	WeaponIdle( void );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif
};

#endif	// WEAPONMP5_H
