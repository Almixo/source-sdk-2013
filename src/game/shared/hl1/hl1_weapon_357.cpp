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
#define CWeapon357 C_Weapon357
#endif

class CWeapon357 : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeapon357, CBaseHL1CombatWeapon );
public:
	virtual float GetReloadTime( void ) const { return 2.0f; }

	CWeapon357( void );

	bool	Deploy( void );
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	bool	Reload( void );
	void	WeaponIdle( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	void	ToggleZoom( void );
	CNetworkVar( bool, m_bInZoom );
};

LINK_ENTITY_TO_CLASS( weapon_357, CWeapon357 );

PRECACHE_WEAPON_REGISTER( weapon_357 );

IMPLEMENT_NETWORKCLASS_ALIASED( Weapon357, DT_Weapon357 )

BEGIN_NETWORK_TABLE( CWeapon357, DT_Weapon357 )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_bInZoom ) ),
#else
	SendPropBool( SENDINFO( m_bInZoom ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeapon357 )
	DEFINE_PRED_FIELD( m_bInZoom, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeapon357 )
	DEFINE_FIELD( m_bInZoom, FIELD_BOOLEAN ),
END_DATADESC()
#endif

CWeapon357::CWeapon357( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= false;
	m_bAltFiresUnderwater	= true;	// the zoom works underwater
	m_bInZoom			= false;
}

bool CWeapon357::Deploy( void )
{
	// Bodygroup stuff not currently working correctly
	if ( g_pGameRules->IsMultiplayer() )
	{
		// enable laser sight geometry.
		SetBodygroup( 4, 1 );
	}
	else
	{
		SetBodygroup( 4, 0 );
	}

	return BaseClass::Deploy();
}

void CWeapon357::PrimaryAttack( void )
{
	// Only the player fires this way so we can cast
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( m_iClip1 <= 0 )
	{
		if ( !m_bFireOnEmpty )
		{
			Reload();
		}
		else
		{
			WeaponSound( EMPTY );
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.15;
		}

		return;
	}

	WeaponSound( SINGLE );
	pPlayer->DoMuzzleFlash();

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	m_flNextPrimaryAttack = gpGlobals->curtime + 0.75;
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.75;

	m_iClip1--;

	Vector vecSrc		= pPlayer->Weapon_ShootPosition();
	Vector vecAiming	= pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	FireBulletsInfo_t info( 1, vecSrc, vecAiming, VECTOR_CONE_1DEGREES, MAX_TRACE_LENGTH, m_iPrimaryAmmoType );
	info.m_pAttacker = pPlayer;

	pPlayer->FireBullets( info );

#ifndef CLIENT_DLL
	pPlayer->SetMuzzleFlashTime( gpGlobals->curtime + 0.5 );
#endif

	pPlayer->ViewPunch( QAngle( -10, 0, 0 ) );

	MakeWeaponNoise( 1000 );

	if ( !m_iClip1 && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
	{
		// HEV suit - indicate out of ammo condition
		pPlayer->SetSuitUpdate( "!HEV_AMO0", false, 0 );
	}

	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "3571", 10, 15 ) );
}

void CWeapon357::SecondaryAttack( void )
{
	if ( g_pGameRules->IsMultiplayer() || ConVarRef( "sv_cheats" ).GetBool() )
	{
		ToggleZoom();
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
	}
}

bool CWeapon357::Reload( void )
{
	bool fRet = DefaultReload( GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD );
	if ( fRet )
	{
		if ( m_bInZoom )
			ToggleZoom();
	}

	return fRet;
}

void CWeapon357::WeaponIdle( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	if ( !HasWeaponIdleTimeElapsed() )
		return;

	float flRand = SharedRandomFloat( "3572", 0, 1 );
	float flHold = flRand <= 0.5f ? 70.0f / 30 : ( flRand <= 0.7f ? 60.0f / 30 : ( flRand <= 0.9f ? 88.0f / 30 : 170.0f / 30 ) );

	SendWeaponSequence( flRand <= 0.5f ? "idle1" : ( flRand <= 0.7f ? "idle2" : ( flRand <= 0.9f ? "idle3" : "fidget1" ) ) );
	SetWeaponIdleTime( gpGlobals->curtime + flHold );
}

bool CWeapon357::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	if ( m_bInZoom )
		ToggleZoom();

	return BaseClass::Holster( pSwitchingTo );
}

void CWeapon357::ToggleZoom( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( m_bInZoom )
	{
		if ( pPlayer->SetFOV( this, 0 ) )
		{
			m_bInZoom = false;
			pPlayer->m_Local.m_bDrawViewmodel = true;
		}
	}
	else
	{
		if ( pPlayer->SetFOV( this, 40 ) )
		{
			m_bInZoom = true;
			pPlayer->m_Local.m_bDrawViewmodel = false;
		}
	}
}