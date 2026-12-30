//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_basecombatweapon_shared.h"
#ifndef CLIENT_DLL
#include "soundent.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef CLIENT_DLL
#define CWeaponGlock C_WeaponGlock
#endif

class CWeaponGlock : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponGlock, CBaseHL1CombatWeapon );
public:
	virtual float GetReloadTime( void ) const { return 1.5f; }
	virtual bool HasCodedShell( void ) const { return true; }

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CWeaponGlock( void );

	void	Precache( void );
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	bool	Reload( void );
	void	WeaponIdle( void );
	void	DryFire( void );

private:
	void	GlockFire( float flSpread, float flCycleTime, bool fUseAutoAim );
};

LINK_ENTITY_TO_CLASS( weapon_glock, CWeaponGlock );
#ifndef CLIENT_DLL
LINK_ENTITY_TO_CLASS( weapon_9mmhandgun, CWeaponGlock );
#endif

PRECACHE_WEAPON_REGISTER( weapon_glock );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponGlock, DT_WeaponGlock )

BEGIN_NETWORK_TABLE( CWeaponGlock, DT_WeaponGlock )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponGlock )
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponGlock )
END_DATADESC()
#endif

CWeaponGlock::CWeaponGlock( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= true;
	m_bAltFiresUnderwater	= true;
}

void CWeaponGlock::Precache( void )
{
	BaseClass::Precache();
}

void CWeaponGlock::DryFire( void )
{
	WeaponSound( EMPTY );
	SendWeaponAnim( ACT_VM_DRYFIRE );

	m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
}

void CWeaponGlock::PrimaryAttack( void )
{
	GlockFire( 0.01, 0.3, true );
}

void CWeaponGlock::SecondaryAttack( void )
{
	GlockFire( 0.1, 0.2, false );
}

void CWeaponGlock::GlockFire( float flSpread, float flCycleTime, bool fUseAutoAim )
{
	// Only the player fires this way so we can cast
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );

	if ( !pPlayer )
	{
		return;
	}

	if ( m_iClip1 <= 0 )
	{
		if ( !m_bFireOnEmpty )
		{
			Reload();
		}
		else
		{
			DryFire();
		}

		return;
	}

	WeaponSound( SINGLE );

	pPlayer->DoMuzzleFlash();

	m_iClip1--;

	if ( m_iClip1 == 0 )
		SendWeaponAnim( ACT_GLOCK_SHOOTEMPTY );
	else
		SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	m_flNextPrimaryAttack	= gpGlobals->curtime + flCycleTime;
	m_flNextSecondaryAttack	= gpGlobals->curtime + flCycleTime;

	Vector vecSrc = pPlayer->Weapon_ShootPosition();
	Vector vecAiming;

	if ( fUseAutoAim )
	{
		vecAiming = pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );
	}
	else
	{
		vecAiming = pPlayer->GetAutoaimVector( 0 );
	}

	FireBulletsInfo_t info( 1, vecSrc, vecAiming, Vector( flSpread, flSpread, flSpread ), MAX_TRACE_LENGTH, m_iPrimaryAmmoType );
	info.m_pAttacker = pPlayer;
	info.m_iTracerFreq = 0;
	pPlayer->FireBullets( info );

	EjectShell( pPlayer, 0 );

	pPlayer->ViewPunch( QAngle( -2, 0, 0 ) );

#ifndef CLIENT_DLL
	pPlayer->SetMuzzleFlashTime( gpGlobals->curtime + 0.5 );
#endif

	MakeWeaponNoise( 600 );

	if ( !m_iClip1 && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
	{
		// HEV suit - indicate out of ammo condition
		pPlayer->SetSuitUpdate( "!HEV_AMO0", false, 0 );
	}

	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "glock1", 10, 15 ) );
}

bool CWeaponGlock::Reload( void )
{
	bool iResult = false;

	if ( m_iClip1 == 0 )
		iResult = DefaultReload( GetMaxClip1(), GetMaxClip2(), ACT_GLOCK_SHOOT_RELOAD );
	else
		iResult = DefaultReload( GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD );

	if ( iResult )
	{
		SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "glock2", 10, 15 ) );
	}

	return iResult;
}

void CWeaponGlock::WeaponIdle( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	// only idle if the slide isn't back
	if ( m_iClip1 != 0 && HasWeaponIdleTimeElapsed() )
	{
		float flRand = SharedRandomFloat( "glock3", 0, 1 );
		float flHold = flRand <= 0.3f ? 49.0f / 16 : ( flRand <= 0.6f ? 60.0f / 16 : 40.0f / 16 );
		SendWeaponSequence( flRand <= 0.3f ? "idle3" : ( flRand <= 0.6f ? "idle1" : "idle2" ) );
		SetWeaponIdleTime( gpGlobals->curtime + flHold );
	}
}
