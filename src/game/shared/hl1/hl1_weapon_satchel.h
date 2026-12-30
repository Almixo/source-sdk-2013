//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#ifndef HL1_WEAPON_SATCHEL_H
#define HL1_WEAPON_SATCHEL_H
#ifdef _WIN32
#pragma once
#endif

#ifndef CLIENT_DLL
#include "hl1_basegrenade.h"
#endif
#include "hl1_basecombatweapon_shared.h"
#ifdef CLIENT_DLL
#define CWeaponSatchel C_WeaponSatchel
#endif

// CWeaponSatchel

class CWeaponSatchel : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponSatchel, CBaseHL1CombatWeapon );
public:

	CWeaponSatchel( void );

#ifndef CLIENT_DLL
	void	Equip( CBaseCombatCharacter *pOwner );
#endif
	bool	HasAnyAmmo( void );
	bool	CanDeploy( void );
	void	Precache( void );
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	void	WeaponIdle( void );
	bool	Deploy( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	void		ItemPostFrame( void );
	const char	*GetViewModel( int viewmodelindex = 0 ) const;
	const char	*GetWorldModel( void ) const;
	const char	*GetHeldModel( char *pszBuffer, int nSize ) const;

	bool	HasChargeDeployed() { return ( m_iChargeReady != 0 ); }

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	void	Throw( void );
	void	ActivateSatchelModel( void );
	void	ActivateRadioModel( void );

	CNetworkVar( int, m_iChargeReady );
};

#ifndef CLIENT_DLL

// CSatchelCharge

class CSatchelCharge : public CHL1BaseGrenade
{
public:
	DECLARE_CLASS( CSatchelCharge, CHL1BaseGrenade );

	CSatchelCharge();

	void	Spawn( void );
	void	Precache( void );
	void	SatchelTouch( CBaseEntity *pOther );
	void	SatchelThink( void );
	void	SatchelUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	DECLARE_DATADESC();

private:
	Vector	m_vLastPosition;
	float	m_flNextBounceSoundTime;
	bool	m_bInAir;

	void	BounceSound( void );
	void	UpdateSlideSound( void );

public:
	void	Deactivate( void );
};
#endif // !CLIENT_DLL

#endif // HL1_WEAPON_SATCHEL_H
