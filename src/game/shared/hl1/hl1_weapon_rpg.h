//========= Copyright © 1996-2003, Valve LLC, All rights reserved. ============
//
//
//=============================================================================

#ifndef WEAPON_RPG_H
#define WEAPON_RPG_H
#ifdef _WIN32
#pragma once
#endif

#include "hl1_basecombatweapon_shared.h"
#include "Sprite.h"
#ifndef CLIENT_DLL
#include "npcevent.h"
#include "smoke_trail.h"
#include "hl1_basegrenade.h"
#endif

#ifdef CLIENT_DLL
#define CWeaponRPG C_WeaponRPG
#define CLaserDot C_LaserDot
#endif

class CWeaponRPG;

#ifndef CLIENT_DLL

//###########################################################################
//	CRpgRocket
//###########################################################################
class CRpgRocket : public CHL1BaseGrenade
{
	DECLARE_CLASS( CRpgRocket, CHL1BaseGrenade );
	DECLARE_SERVERCLASS();

public:
	CRpgRocket();

	Class_T Classify( void ) { return CLASS_NONE; }

	void Spawn( void );
	void Precache( void );
	void RocketTouch( CBaseEntity *pOther );
	void IgniteThink( void );
	void SeekThink( void );

	static CRpgRocket *Create( const Vector &vecOrigin, const QAngle &angAngles, CBasePlayer *pentOwner = NULL );

	CHandle<CWeaponRPG>		m_hOwner;
	float					m_flIgniteTime;
	int						m_iTrail;

	DECLARE_DATADESC();
};
#endif // !CLIENT_DLL

//###########################################################################
//	Laser Dot
//
//	The dot is the sprite itself, so that the client of the player aiming it
//	can put it where they are looking without waiting for the server.
//###########################################################################
class CLaserDot : public CSprite
{
	DECLARE_CLASS( CLaserDot, CSprite );
public:
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	virtual void ClientThink( void );
#else
	static CLaserDot *Create( const Vector &origin, CBaseEntity *pOwner = NULL );

	void	Precache( void );
	void	SetLaserPosition( const Vector &origin, const Vector &normal );
	Vector	GetChasePosition();
	bool	IsActive( void );

	int		ObjectCaps() { return (BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION) | FCAP_DONT_SAVE; }

private:
	Vector	m_vecSurfaceNormal;
#endif
};

// CWeaponRPG
class CWeaponRPG : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponRPG, CBaseHL1CombatWeapon );
public:
	virtual float GetReloadTime( void ) const { return 2.0f; }

	CWeaponRPG( void );

	void	ItemPostFrame( void );
	void	Precache( void );
	bool	Deploy( void );
	void	PrimaryAttack( void );
	void	WeaponIdle( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
#ifndef CLIENT_DLL
	void	NotifyRocketDied( CRpgRocket *pRocket );
	virtual void	Drop( const Vector &vecVelocity );
	virtual void	Detach( void );
	virtual void	UpdateOnRemove( void );
#endif
	bool	Reload( void );
	bool	AllowsAutoSwitchTo( void ) const { return false; }

	// Everything this reads is predicted, so the client knows before the server's dot does
	bool	IsDotShown( void ) const { return m_bGuiding && !m_bLaserDotSuspended && !m_bIntialStateUpdate; }

	virtual int	GetDefaultClip1( void ) const;

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	void	CreateLaserPointer( void );
	void	RemoveLaserDot( void );
	void	UpdateSpot( void );
	bool	IsGuiding( void );
	void	StartGuiding( void );
	void	StopGuiding( void );

	CNetworkVar( bool, m_bGuiding );
#ifndef CLIENT_DLL
	CHandle<CLaserDot>	m_hLaserDot;
	CUtlVector< CHandle<CRpgRocket> >	m_hMissiles;
#endif
	CNetworkVar( int, m_cActiveRockets );	// networked stand-in for m_hMissiles
	CNetworkVar( bool, m_bReloading );		// networked stand-in for m_bInReload
	CNetworkVar( bool, m_bIntialStateUpdate );
	CNetworkVar( bool, m_bLaserDotSuspended );
	CNetworkVar( float, m_flLaserDotReviveTime );
};

#endif	// WEAPON_RPG_H