//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_basecombatweapon_shared.h"
#include "ammodef.h"
#ifndef CLIENT_DLL
#include "hl1_npc_hornet.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef CLIENT_DLL
#define CWeaponHgun C_WeaponHgun
#endif

class CWeaponHgun : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponHgun, CBaseHL1CombatWeapon );
public:

	CWeaponHgun( void );

	void	Precache( void );
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	void	WeaponIdle( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	bool	Reload( void );

	virtual void ItemPostFrame( void );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	CNetworkVar( float, m_flRechargeTime );
	CNetworkVar( int, m_iFirePhase );
};

LINK_ENTITY_TO_CLASS( weapon_hornetgun, CWeaponHgun );

PRECACHE_WEAPON_REGISTER( weapon_hornetgun );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponHgun, DT_WeaponHgun )

BEGIN_NETWORK_TABLE( CWeaponHgun, DT_WeaponHgun )
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_flRechargeTime ) ),
	RecvPropInt( RECVINFO( m_iFirePhase ) ),
#else
	SendPropFloat( SENDINFO( m_flRechargeTime ), 0, SPROP_NOSCALE ),
	SendPropInt( SENDINFO( m_iFirePhase ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponHgun )
	DEFINE_PRED_FIELD_TOL( m_flRechargeTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD( m_iFirePhase, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponHgun )
	DEFINE_FIELD( m_flRechargeTime,	FIELD_TIME ),
	DEFINE_FIELD( m_iFirePhase,		FIELD_INTEGER ),
END_DATADESC()
#endif

CWeaponHgun::CWeaponHgun( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= true;
	m_bAltFiresUnderwater	= true;

	m_flRechargeTime = 0.0;
	m_iFirePhase = 0;
}

void CWeaponHgun::Precache( void )
{
#ifndef CLIENT_DLL
	UTIL_PrecacheOther( "hornet" );
#endif

	BaseClass::Precache();
}

static float GetRechargeTime( void )
{
	return g_pGameRules->IsMultiplayer() ? 0.3f : 0.5f;
}

void CWeaponHgun::PrimaryAttack( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 ) return;

	WeaponSound( SINGLE );
	MakeWeaponNoise( 200 );
	pPlayer->DoMuzzleFlash();

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	Vector	vForward, vRight, vUp;
	QAngle	vecAngles;

	pPlayer->EyeVectors( &vForward, &vRight, &vUp );
	VectorAngles( vForward, vecAngles );

#ifndef CLIENT_DLL
	CBaseEntity *pHornet = Create( "hornet", pPlayer->Weapon_ShootPosition() + vForward * 16 + vRight * 8 + vUp * -12, vecAngles, pPlayer );
	pHornet->SetAbsVelocity( vForward * 300 );
#endif

	m_flRechargeTime = gpGlobals->curtime + GetRechargeTime();

	pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );

	pPlayer->ViewPunch( QAngle( SharedRandomInt( "hgun1", 0, 2 ), 0, 0 ) );

	m_flNextPrimaryAttack = m_flNextPrimaryAttack + 0.25;

	if ( m_flNextPrimaryAttack < gpGlobals->curtime )
	{
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.25;
	}

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) == 0 )
	{
		m_flNextPrimaryAttack += GetRechargeTime();
	}

	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "hgun2", 10, 15 ) );
}

void CWeaponHgun::SecondaryAttack( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 ) return;

	WeaponSound( SINGLE );
	MakeWeaponNoise( 600 );
	pPlayer->DoMuzzleFlash();

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

#ifndef CLIENT_DLL
	CBaseEntity *pHornet;
#endif
	Vector vecSrc;

	Vector	vForward, vRight, vUp;
	QAngle	vecAngles;

	pPlayer->EyeVectors( &vForward, &vRight, &vUp );
	VectorAngles( vForward, vecAngles );

	vecSrc = pPlayer->Weapon_ShootPosition() + vForward * 16 + vRight * 8 + vUp * -12;

	m_iFirePhase++;
	switch ( m_iFirePhase )
	{
	case 1:
		vecSrc = vecSrc + vUp * 8;
		break;
	case 2:
		vecSrc = vecSrc + vUp * 8;
		vecSrc = vecSrc + vRight * 8;
		break;
	case 3:
		vecSrc = vecSrc + vRight * 8;
		break;
	case 4:
		vecSrc = vecSrc + vUp * -8;
		vecSrc = vecSrc + vRight * 8;
		break;
	case 5:
		vecSrc = vecSrc + vUp * -8;
		break;
	case 6:
		vecSrc = vecSrc + vUp * -8;
		vecSrc = vecSrc + vRight * -8;
		break;
	case 7:
		vecSrc = vecSrc + vRight * -8;
		break;
	case 8:
		vecSrc = vecSrc + vUp * 8;
		vecSrc = vecSrc + vRight * -8;
		m_iFirePhase = 0;
		break;
	}

#ifndef CLIENT_DLL
	pHornet = Create( "hornet", vecSrc, vecAngles, pPlayer );
	pHornet->SetAbsVelocity( vForward * 1200 );
	pHornet->SetThink( &CNPC_Hornet::StartDart );
#endif

	m_flRechargeTime = gpGlobals->curtime + GetRechargeTime();

	pPlayer->ViewPunch( QAngle( SharedRandomInt( "hgun3", 0, 2 ), 0, 0 ) );
	pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );

	m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime + 0.1;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) == 0 )
	{
		m_flRechargeTime = gpGlobals->curtime + 0.5;
		m_flNextSecondaryAttack += 0.5;
		m_flNextPrimaryAttack += 0.5;
	}
	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "hgun4", 10, 15 ) );
}

void CWeaponHgun::WeaponIdle( void )
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	float flRand = SharedRandomFloat( "hgun5", 0, 1 );
	SendWeaponSequence( flRand <= 0.75f ? "idle1" : ( flRand <= 0.875f ? "fidgetSway" : "fidgetShake" ) );

	float flHold = flRand <= 0.75f ? 30.0f / 16 * 2 : ( flRand <= 0.875f ? 40.0f / 16 : 35.0f / 16 );
	SetWeaponIdleTime( gpGlobals->curtime + flHold );
}

bool CWeaponHgun::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	bool bRet;

	bRet = BaseClass::Holster( pSwitchingTo );

	if ( bRet )
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( pPlayer != NULL )
		{
			//!!!HACKHACK - can't select hornetgun if it's empty! no way to get ammo for it, either.
			int iCount = pPlayer->GetAmmoCount( m_iPrimaryAmmoType );
			if ( iCount <= 0 )
			{
#ifndef CLIENT_DLL
				pPlayer->GiveAmmo( iCount + 1, m_iPrimaryAmmoType, true );
#endif
			}
		}
	}

	return bRet;
}

bool CWeaponHgun::Reload( void )
{
	if ( m_flRechargeTime >= gpGlobals->curtime )
	{
		return true;
	}

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL )
	{
		return true;
	}

	// recharge on the client too, or the server has to correct it every time
	const int iMaxCarry = GetAmmoDef()->MaxCarry( m_iPrimaryAmmoType );

	while ( ( m_flRechargeTime < gpGlobals->curtime ) && pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) < iMaxCarry )
	{
		pPlayer->SetAmmoCount( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) + 1, m_iPrimaryAmmoType );
		m_flRechargeTime += GetRechargeTime();
	}

	return true;
}

void CWeaponHgun::ItemPostFrame( void )
{
	Reload();

	BaseClass::ItemPostFrame();
}
