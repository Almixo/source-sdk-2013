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

#define SHOTGUN_RANGE	2048
#define SHOTGUN_SHELL_DELAY	0.6f	// when the view model throws a single shot's shell

// special deathmatch shotgun spreads
#define VECTOR_CONE_DM_SHOTGUN	Vector( 0.08716, 0.04362, 0.00 )	// 10 degrees by 5 degrees
#define VECTOR_CONE_DM_DOUBLESHOTGUN Vector( 0.17365, 0.04362, 0.00 ) // 20 degrees by 5 degrees

#ifdef CLIENT_DLL
#define CWeaponShotgun C_WeaponShotgun
#endif

class CWeaponShotgun : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponShotgun, CBaseHL1CombatWeapon );
private:
	CNetworkVar( float, m_flPumpTime );
	CNetworkVar( float, m_flShellTime );
	CNetworkVar( int, m_fInSpecialReload );
public:
	virtual bool HasCodedShell( void ) const { return true; }
	void	Precache( void );

	bool	Reload( void );
	void	FillClip( void );
	void	WeaponIdle( void );
	void	ItemPostFrame( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	void	DryFire( void );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CWeaponShotgun( void );
};

LINK_ENTITY_TO_CLASS( weapon_shotgun, CWeaponShotgun );
PRECACHE_WEAPON_REGISTER( weapon_shotgun );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponShotgun, DT_WeaponShotgun )

BEGIN_NETWORK_TABLE( CWeaponShotgun, DT_WeaponShotgun )
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_flPumpTime ) ),
	RecvPropFloat( RECVINFO( m_flShellTime ) ),
	RecvPropInt( RECVINFO( m_fInSpecialReload ) ),
#else
	SendPropFloat( SENDINFO( m_flPumpTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flShellTime ), 0, SPROP_NOSCALE ),
	SendPropInt( SENDINFO( m_fInSpecialReload ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponShotgun )
	DEFINE_PRED_FIELD_TOL( m_flPumpTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flShellTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD( m_fInSpecialReload, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponShotgun )
END_DATADESC()
#endif

CWeaponShotgun::CWeaponShotgun( void )
{
	m_bReloadsSingly	= true;
	m_bFiresUnderwater	= false;
	m_flPumpTime		= 0.0;
	m_flShellTime		= 0.0;
	m_fInSpecialReload	= 0;
}

void CWeaponShotgun::Precache( void )
{
	BaseClass::Precache();
}

void CWeaponShotgun::PrimaryAttack( void )
{
	// Only the player fires this way so we can cast
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == 3 )
	{
		WeaponSound( EMPTY );
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15;
		return;
	}

	if ( m_iClip1 <= 0 )
	{
		Reload();
		if ( m_iClip1 <= 0 )
			DryFire( );

		return;
	}

	// MUST call sound before removing a round from the clip of a CMachineGun
	WeaponSound( SINGLE );

	pPlayer->DoMuzzleFlash();

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	// Don't fire again until fire animation has completed
	m_flNextPrimaryAttack = gpGlobals->curtime + 0.75;
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.75;
	m_iClip1 -= 1;

	Vector vecSrc		= pPlayer->Weapon_ShootPosition();
	Vector vecAiming	= pPlayer->GetAutoaimVector( AUTOAIM_5DEGREES );

	if ( g_pGameRules->IsMultiplayer() )
	{
		FireBulletsInfo_t info( 4, vecSrc, vecAiming, VECTOR_CONE_DM_SHOTGUN, SHOTGUN_RANGE, m_iPrimaryAmmoType );
		info.m_pAttacker = pPlayer;

		info.m_iTracerFreq = 0;
		pPlayer->FireBullets( info );
	}
	else
	{
		FireBulletsInfo_t info( 6, vecSrc, vecAiming, VECTOR_CONE_10DEGREES, SHOTGUN_RANGE, m_iPrimaryAmmoType );
		info.m_pAttacker = pPlayer;

		info.m_iTracerFreq = 0;
		pPlayer->FireBullets( info );
	}

#ifndef CLIENT_DLL
	pPlayer->SetMuzzleFlashTime( gpGlobals->curtime + 1.0 );
#endif

	pPlayer->ViewPunch( QAngle( -5, 0, 0 ) );

	MakeWeaponNoise( 1000 );

	if ( !m_iClip1 && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
	{
		// HEV suit - indicate out of ammo condition
		pPlayer->SetSuitUpdate( "!HEV_AMO0", false, 0 );
	}

	m_flPumpTime = gpGlobals->curtime + 0.5;
	m_flShellTime = gpGlobals->curtime + SHOTGUN_SHELL_DELAY;

	m_fInSpecialReload = 0;

	SetWeaponIdleTime( gpGlobals->curtime + ( m_iClip1 ? 5.0f : 0.75f ) );
}

void CWeaponShotgun::SecondaryAttack( void )
{
	// Only the player fires this way so we can cast
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( m_iClip1 <= 1 )
	{
		Reload();
		if ( m_iClip1 <= 0 )
			DryFire( );

		return;
	}

	if ( pPlayer->GetWaterLevel() == 3 )
	{
		// This weapon doesn't fire underwater
		WeaponSound( EMPTY );
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15;
		m_flNextSecondaryAttack	= gpGlobals->curtime + 0.15;
		return;
	}

	// MUST call sound before removing a round from the clip of a CMachineGun
	WeaponSound( WPN_DOUBLE );

	pPlayer->DoMuzzleFlash();

	SendWeaponAnim( ACT_VM_SECONDARYATTACK );
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	// Don't fire again until fire animation has completed
	m_flNextPrimaryAttack	= gpGlobals->curtime + 1.5;
	m_flNextSecondaryAttack	= gpGlobals->curtime + 1.5;

	m_iClip1 -= 2;	// Shotgun uses same clip for primary and secondary attacks

	Vector vecSrc	 = pPlayer->Weapon_ShootPosition();
	Vector vecAiming = pPlayer->GetAutoaimVector( AUTOAIM_5DEGREES );

	// Fire the bullets
	if ( g_pGameRules->IsMultiplayer() )
	{
		FireBulletsInfo_t info( 8, vecSrc, vecAiming, VECTOR_CONE_DM_DOUBLESHOTGUN, SHOTGUN_RANGE, m_iPrimaryAmmoType );
		info.m_pAttacker = pPlayer;

		info.m_iTracerFreq = 0;
		pPlayer->FireBullets( info );
	}
	else
	{
		FireBulletsInfo_t info( 12, vecSrc, vecAiming, VECTOR_CONE_10DEGREES, SHOTGUN_RANGE, m_iPrimaryAmmoType );

		info.m_iTracerFreq = 0;
		pPlayer->FireBullets( info );
	}

	EjectShell( pPlayer, 1 );
	EjectShell( pPlayer, 1 );

	pPlayer->ViewPunch( QAngle( -10, 0, 0 ) );

#ifndef CLIENT_DLL
	pPlayer->SetMuzzleFlashTime( gpGlobals->curtime + 1.0 );
#endif

	MakeWeaponNoise( 1000 );

	if ( !m_iClip1 && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
	{
		// HEV suit - indicate out of ammo condition
		pPlayer->SetSuitUpdate( "!HEV_AMO0", false, 0 );
	}

	m_flPumpTime = gpGlobals->curtime + 0.95;

	m_fInSpecialReload = 0;

	SetWeaponIdleTime( gpGlobals->curtime + ( m_iClip1 ? 6.0f : 1.5f ) );
}

bool CWeaponShotgun::Reload( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();

	if ( pOwner == NULL )
		return false;

	if ( pOwner->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return false;

	if ( m_iClip1 >= GetMaxClip1() )
		return false;

	// don't reload until recoil is done
	if ( m_flNextPrimaryAttack > gpGlobals->curtime )
		return false;

	// check to see if we're ready to reload
	if ( m_fInSpecialReload == 0 )
	{
		SendWeaponAnim( ACT_SHOTGUN_RELOAD_START );
		m_fInSpecialReload = 1;

		pOwner->SetNextAttack( gpGlobals->curtime + 0.6 );
		SetWeaponIdleTime( gpGlobals->curtime + 0.6 );
		m_flNextPrimaryAttack	= gpGlobals->curtime + 1.0;
		m_flNextSecondaryAttack	= gpGlobals->curtime + 1.0;

		return true;
	}
	else if ( m_fInSpecialReload == 1 )
	{
		if ( !HasWeaponIdleTimeElapsed() )
			return false;

		// was waiting for gun to move to side
		m_fInSpecialReload = 2;

		// Play reload on different channel as otherwise steals channel away from fire sound
		WeaponSound( RELOAD );
		SendWeaponAnim( ACT_VM_RELOAD );

		SetWeaponIdleTime( gpGlobals->curtime + 0.5 );
	}
	else
	{
		FillClip();
		m_fInSpecialReload = 1;
	}

	return true;
}

void CWeaponShotgun::FillClip( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();

	if ( pOwner == NULL )
		return;

	// Add them to the clip
	m_iClip1++;
	pOwner->RemoveAmmo( 1, m_iPrimaryAmmoType );
}

void CWeaponShotgun::ItemPostFrame( void )
{
	if ( m_flPumpTime && m_flPumpTime < gpGlobals->curtime )
	{
		// play pumping sound
		WeaponSound( SPECIAL1 );
		m_flPumpTime = 0;
	}

	// the shell comes out with the pump, not with the shot
	if ( m_flShellTime && m_flShellTime < gpGlobals->curtime )
	{
		EjectShell( GetOwner(), 1 );
		m_flShellTime = 0;
	}

	BaseClass::ItemPostFrame();
}

bool CWeaponShotgun::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	// put away before the pump, so no shell, as with the view model's own
	m_flShellTime = 0;

	return BaseClass::Holster( pSwitchingTo );
}

void CWeaponShotgun::DryFire( void )
{
	WeaponSound( EMPTY );
	m_flNextPrimaryAttack	= gpGlobals->curtime + 0.75;
	m_flNextSecondaryAttack	= gpGlobals->curtime + 0.75;
}

void CWeaponShotgun::WeaponIdle( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	if ( HasWeaponIdleTimeElapsed() )
	{
		if ( m_iClip1 == 0 && m_fInSpecialReload == 0 && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) > 0 )
		{
			Reload();
		}
		else if ( m_fInSpecialReload != 0 )
		{
			if ( m_iClip1 != 8 && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) > 0 )
			{
				Reload( );
			}
			else
			{
				// reload debounce has timed out
				SendWeaponAnim( ACT_SHOTGUN_PUMP );

				// play cocking sound
				WeaponSound( SPECIAL1 );
				m_fInSpecialReload = 0;
				SetWeaponIdleTime( gpGlobals->curtime + 1.5 );
			}
		}
		else
		{
			float	flRand = SharedRandomFloat( "shotgun1", 0, 1 );

			SendWeaponSequence( flRand <= 0.8 ? "deepidle" : ( flRand <= 0.95 ? "sm_idle" : "idle4" ) );
			SetWeaponIdleTime( gpGlobals->curtime + ( flRand <= 0.8 ? 60.0f / 12 : 20.0f / 9 ) );
		}
	}
}
