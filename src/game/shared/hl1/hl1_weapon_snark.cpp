//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#ifndef CLIENT_DLL
#include "hl1_npc_snark.h"
#endif
#include "hl1_basecombatweapon_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define SNARK_NEST_MODEL	"models/w_sqknest.mdl"

#ifdef CLIENT_DLL
#define CWeaponSnark C_WeaponSnark
#endif

class CWeaponSnark : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponSnark, CBaseHL1CombatWeapon );
public:

	CWeaponSnark( void );

	void	Precache( void );
	void	PrimaryAttack( void );
	void	WeaponIdle( void );
	bool	Deploy( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	CNetworkVar( bool, m_bJustThrown );
};

LINK_ENTITY_TO_CLASS( weapon_snark, CWeaponSnark );

PRECACHE_WEAPON_REGISTER( weapon_snark );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponSnark, DT_WeaponSnark )

BEGIN_NETWORK_TABLE( CWeaponSnark, DT_WeaponSnark )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_bJustThrown ) ),
#else
	SendPropBool( SENDINFO( m_bJustThrown ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponSnark )
	DEFINE_PRED_FIELD( m_bJustThrown, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponSnark )
	DEFINE_FIELD( m_bJustThrown, FIELD_BOOLEAN ),
END_DATADESC()
#endif

CWeaponSnark::CWeaponSnark( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= true;
	m_bJustThrown		= false;
}

void CWeaponSnark::Precache( void )
{
	BaseClass::Precache();

	PrecacheModel( SNARK_NEST_MODEL );

	PrecacheScriptSound( "WpnSnark.PrimaryAttack" );
	PrecacheScriptSound( "WpnSnark.Deploy" );

#ifndef CLIENT_DLL
	UTIL_PrecacheOther( "monster_snark" );
#endif
}

void CWeaponSnark::PrimaryAttack( void )
{
	// Only the player fires this way so we can cast
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return;

	Vector vecForward, vecFlat;
	QAngle angEyes = pPlayer->EyeAngles();
	AngleVectors( angEyes, &vecForward );
	AngleVectors( QAngle( 0, angEyes.y, angEyes.z ), &vecFlat );

	// how far down the player is aiming, 0 to 1
	float flAimDown = angEyes.x > 0 ? angEyes.x / 90.0f : 0.0f;

	// find place to toss monster
	Vector vecOrigin = pPlayer->WorldSpaceCenter();
	if ( pPlayer->GetFlags() & FL_DUCKING )
	{
		vecOrigin.z += ( flAimDown + 1.0f ) * ( VEC_DUCK_HULL_MAX.z / 2 );
	}

	Vector vecThrowDir = vecFlat * flAimDown + vecForward * ( 1.0f - flAimDown );

	trace_t tr;
	UTIL_TraceLine( vecOrigin + vecThrowDir * 24, vecOrigin + vecForward * 60, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr );
	if ( tr.allsolid || tr.startsolid || tr.fraction <= 0 )
		return;

	// player "shoot" animation
	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

#ifndef CLIENT_DLL
	CSnark *pSnark = (CSnark*)Create( "monster_snark", tr.endpos, pPlayer->EyeAngles(), GetOwner() );
	if ( pSnark )
	{
		pSnark->SetAbsVelocity( vecThrowDir * 200 + pPlayer->GetAbsVelocity() );
	}

	// play hunt sound
	CPASAttenuationFilter filter( this );
	EmitSound( filter, entindex(), "WpnSnark.PrimaryAttack" );

	CSoundEnt::InsertSound( SOUND_DANGER, GetAbsOrigin(), 200, 0.2 );
#endif

	pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );

	m_bJustThrown = true;

	m_flNextPrimaryAttack = gpGlobals->curtime + 0.3;
	SetWeaponIdleTime( gpGlobals->curtime + 1.0 );
}

void CWeaponSnark::WeaponIdle( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( !HasWeaponIdleTimeElapsed() )
		return;

	if ( m_bJustThrown )
	{
		m_bJustThrown = false;

		if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		{
#ifndef CLIENT_DLL
			if ( !pPlayer->SwitchToNextBestWeapon( pPlayer->GetActiveWeapon() ) )
				Holster();
#endif
		}
		else
		{
			SendWeaponAnim( ACT_VM_DRAW );
			SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "snark1", 10, 15 ) );
		}
	}
	else
	{
		float flRand = SharedRandomFloat( "snark2", 0, 1 );
		float flHold = flRand <= 0.75f ? 30.0f / 16 * 2 : ( flRand <= 0.875f ? 70.0f / 16 : 80.0f / 16 );

		SendWeaponSequence( flRand <= 0.75f ? "idle1" : ( flRand <= 0.875f ? "fidgetfit" : "fidgetnip" ) );

		SetWeaponIdleTime( gpGlobals->curtime + flHold );
	}
}

bool CWeaponSnark::Deploy( void )
{
	CPASAttenuationFilter filter( this );

	// the client plays this itself while predicting
	if ( IsPredicted() && GetPredictionPlayer() )
	{
		filter.UsePredictionRules();
	}

	EmitSound( filter, entindex(), "WpnSnark.Deploy" );

	return BaseClass::Deploy();
}

bool CWeaponSnark::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return false;

	if ( BaseClass::Holster( pSwitchingTo ) == false ) return false;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
	{
#ifndef CLIENT_DLL
		SetThink( &CWeaponSnark::DestroyItem );
		SetNextThink( gpGlobals->curtime + 0.1 );
#endif
	}

	pPlayer->SetNextAttack( gpGlobals->curtime + 0.5 );

	return true;
}
