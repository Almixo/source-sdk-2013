//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
//
//=============================================================================

#include "cbase.h"
#ifndef CLIENT_DLL
#include "filesystem.h"
#endif
#include "hl1_weapon_satchel.h"
#include "in_buttons.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// CWeaponSatchel

#define SATCHEL_VIEW_MODEL			"models/v_satchel.mdl"
#define SATCHEL_WORLD_MODEL			"models/w_satchel.mdl"
#define SATCHELRADIO_VIEW_MODEL		"models/v_satchel_radio.mdl"
#define SATCHELRADIO_WORLD_MODEL	"models/w_satchel.mdl"
#define SATCHELRADIO_HELD_MODEL		"models/p_satchel_radio.mdl"

LINK_ENTITY_TO_CLASS( weapon_satchel, CWeaponSatchel );

PRECACHE_WEAPON_REGISTER( weapon_satchel );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponSatchel, DT_WeaponSatchel )

BEGIN_NETWORK_TABLE( CWeaponSatchel, DT_WeaponSatchel )
#ifdef CLIENT_DLL
	RecvPropInt( RECVINFO( m_iChargeReady ) ),
#else
	SendPropInt( SENDINFO( m_iChargeReady ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponSatchel )
	DEFINE_PRED_FIELD( m_iChargeReady, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponSatchel )
	DEFINE_FIELD( m_iChargeReady, FIELD_INTEGER ),
END_DATADESC()
#endif

CWeaponSatchel::CWeaponSatchel( void )
{
	m_iChargeReady		= 0;
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= true;
	m_bAltFiresUnderwater	= true;
}

#ifndef CLIENT_DLL
void CWeaponSatchel::Equip( CBaseCombatCharacter *pOwner )
{
	BaseClass::Equip( pOwner );

	m_iChargeReady = 0;	// this satchel charge weapon now forgets that any satchels are deployed by it.
}
#endif

bool CWeaponSatchel::HasAnyAmmo( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
	{
		return false;
	}

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) > 0 )
	{
		// player is carrying some satchels
		return true;
	}

	if ( HasChargeDeployed() )
	{
		// player isn't carrying any satchels, but has some out
		return true;
	}

	return BaseClass::HasAnyAmmo();
}

bool CWeaponSatchel::CanDeploy( void )
{
	if ( HasAnyAmmo() )
	{
		return true;
	}
	else
	{
		return false;
	}
}

void CWeaponSatchel::Precache( void )
{
	PrecacheModel( SATCHEL_VIEW_MODEL );
	PrecacheModel( SATCHEL_WORLD_MODEL );
	PrecacheModel( SATCHELRADIO_VIEW_MODEL );
	PrecacheModel( SATCHELRADIO_WORLD_MODEL );
#ifndef CLIENT_DLL
	if ( filesystem->FileExists( SATCHELRADIO_HELD_MODEL, "GAME" ) )
	{
		PrecacheModel( SATCHELRADIO_HELD_MODEL );
	}

	UTIL_PrecacheOther( "monster_satchel" );
#endif

	BaseClass::Precache();
}

void CWeaponSatchel::ItemPostFrame( void )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
	{
		return;
	}

	if ( ( pOwner->m_nButtons & IN_ATTACK ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) )
	{
		PrimaryAttack();
	}

	BaseClass::ItemPostFrame();
}

void CWeaponSatchel::PrimaryAttack( void )
{
	// we're reloading, don't allow fire
	if ( m_iChargeReady != 2 )
	{
		Throw();
	}
}

void CWeaponSatchel::SecondaryAttack( void )
{
	if ( m_iChargeReady != 1 )
		return;

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
		return;

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

#ifndef CLIENT_DLL
	CBaseEntity *pSatchel = NULL;

	while ( ( pSatchel = gEntList.FindEntityByClassname( pSatchel, "monster_satchel" ) ) != NULL )
	{
		if ( pSatchel->GetOwnerEntity() == pPlayer )
		{
			pSatchel->Use( pPlayer, pPlayer, USE_ON, 0 );
		}
	}
#endif

	m_iChargeReady = 2;
	m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
	m_flTimeWeaponIdle = gpGlobals->curtime + 0.5;
}

void CWeaponSatchel::Throw( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) > 0 )
	{
		Vector vecForward;
		pPlayer->EyeVectors( &vecForward );

		Vector vecSrc	= pPlayer->WorldSpaceCenter();
		Vector vecThrow	= vecForward * 274 + pPlayer->GetAbsVelocity();

#ifndef CLIENT_DLL
		CBaseEntity *pSatchel = Create( "monster_satchel", vecSrc, vec3_angle, pPlayer );

		if ( pSatchel )
		{
			pSatchel->SetAbsVelocity( vecThrow );
			QAngle angVel = pSatchel->GetLocalAngularVelocity();
			angVel.y = 400;
			pSatchel->SetLocalAngularVelocity( angVel );
		}
#endif

		m_iChargeReady = 1;		// before the model switch: GetViewModel() depends on it
		ActivateRadioModel();

		SendWeaponAnim( ACT_VM_DRAW );
		pPlayer->SetAnimation( PLAYER_ATTACK1 );

		pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );

		m_flNextPrimaryAttack = gpGlobals->curtime + 1.0;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
	}
}

void CWeaponSatchel::WeaponIdle( void )
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	switch ( m_iChargeReady )
	{
		case 0:
		case 1:
			SendWeaponAnim( ACT_VM_FIDGET );
			break;
		case 2:
		{
			CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );

			if ( pPlayer && ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 ) )
			{
				m_iChargeReady = 0;
#ifndef CLIENT_DLL
				if ( !pPlayer->SwitchToNextBestWeapon( pPlayer->GetActiveWeapon() ) )
				{
					Holster();
				}
#endif

				return;
			}

			m_iChargeReady = 0;		// before the model switch: GetViewModel() depends on it
			ActivateSatchelModel();

			SendWeaponAnim( ACT_VM_DRAW );

			m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
			m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
			break;
		}
	}

	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "satchel1", 10, 15 ) );	// how long till we do this again.
}

bool CWeaponSatchel::Deploy( void )
{
	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "satchel2", 10, 15 ) );

	if ( HasChargeDeployed() )
	{
		ActivateRadioModel();
	}
	else
	{
		ActivateSatchelModel();
	}

	bool bRet = BaseClass::Deploy();
	if ( bRet )
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( pPlayer )
		{
			pPlayer->SetNextAttack( gpGlobals->curtime + 1.0 );
		}
	}

	return bRet;
}

bool CWeaponSatchel::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	if ( !BaseClass::Holster( pSwitchingTo ) )
	{
		return false;
	}

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer )
	{
		pPlayer->SetNextAttack( gpGlobals->curtime + 0.5 );

		if ( ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 ) && !HasChargeDeployed() )
		{
#ifndef CLIENT_DLL
			SetThink( &CWeaponSatchel::DestroyItem );
			SetNextThink( gpGlobals->curtime + 0.1 );
#endif
		}
	}

	return true;
}

void CWeaponSatchel::ActivateSatchelModel( void )
{
	m_iViewModelIndex	= modelinfo->GetModelIndex( SATCHEL_VIEW_MODEL );
	m_iWorldModelIndex	= modelinfo->GetModelIndex( SATCHEL_WORLD_MODEL );
	SetModel( GetViewModel() );
}

void CWeaponSatchel::ActivateRadioModel( void )
{
	m_iViewModelIndex	= modelinfo->GetModelIndex( SATCHELRADIO_VIEW_MODEL );
	m_iWorldModelIndex	= modelinfo->GetModelIndex( SATCHELRADIO_WORLD_MODEL );
	SetModel( GetViewModel() );
}

const char *CWeaponSatchel::GetViewModel( int ) const
{
	if ( m_iChargeReady == 0 )
	{
		return SATCHEL_VIEW_MODEL;
	}
	else
	{
		return SATCHELRADIO_VIEW_MODEL;
	}
}

// the radio is its own model in the player's hands
const char *CWeaponSatchel::GetHeldModel( char *pszBuffer, int nSize ) const
{
	if ( m_iChargeReady == 0 )
		return BaseClass::GetHeldModel( pszBuffer, nSize );

	V_strncpy( pszBuffer, SATCHELRADIO_HELD_MODEL, nSize );
	return pszBuffer;
}

const char *CWeaponSatchel::GetWorldModel( void ) const
{
	if ( m_iChargeReady == 0 )
	{
		return SATCHEL_WORLD_MODEL;
	}
	else
	{
		return SATCHELRADIO_WORLD_MODEL;
	}
}

// CSatchelCharge

#ifndef CLIENT_DLL

#define SATCHEL_CHARGE_MODEL "models/w_satchel.mdl"

extern ConVar sk_plr_dmg_satchel;

BEGIN_DATADESC( CSatchelCharge )
	DEFINE_FIELD( m_flNextBounceSoundTime, FIELD_TIME ),
	DEFINE_FIELD( m_bInAir, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_vLastPosition, FIELD_POSITION_VECTOR ),

	// Function Pointers
	DEFINE_ENTITYFUNC( SatchelTouch ),
	DEFINE_THINKFUNC( SatchelThink ),
	DEFINE_USEFUNC( SatchelUse ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( monster_satchel, CSatchelCharge );

//=========================================================
// remove every charge this player has out, as when they die
//=========================================================
void HL1_DeactivateSatchels( CBasePlayer *pOwner )
{
	CBaseEntity *pEntity = NULL;

	while ( ( pEntity = gEntList.FindEntityByClassname( pEntity, "monster_satchel" ) ) != NULL )
	{
		if ( pEntity->GetOwnerEntity() == pOwner )
		{
			static_cast<CSatchelCharge *>( pEntity )->Deactivate();
		}
	}
}

//=========================================================
// Deactivate - do whatever it is we do to an orphaned
// satchel when we don't want it in the world anymore.
//=========================================================
void CSatchelCharge::Deactivate( void )
{
	AddSolidFlags( FSOLID_NOT_SOLID );
	UTIL_Remove( this );
}

void CSatchelCharge::Spawn( void )
{
	Precache( );
	SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );
	SetSolid( SOLID_BBOX );

	SetModel( SATCHEL_CHARGE_MODEL );

	UTIL_SetSize( this, Vector( -4, -4, -4 ), Vector( 4, 4, 4 ) );

	SetTouch( &CSatchelCharge::SatchelTouch );
	SetUse( &CSatchelCharge::SatchelUse );
	SetThink( &CSatchelCharge::SatchelThink );
	SetNextThink( gpGlobals->curtime + 0.1f );

	m_flDamage		= sk_plr_dmg_satchel.GetFloat();
	m_DmgRadius		= m_flDamage * 2.5;
	m_takedamage	= DAMAGE_NO;
	m_iHealth		= 1;

	SetGravity( 0.5 );
	SetFriction( 0.8 );
	SetSequence( LookupSequence( "onback" ) );

	m_bInAir				= false;
	m_flNextBounceSoundTime	= 0;

	m_vLastPosition	= vec3_origin;
}

void CSatchelCharge::SatchelUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	SetThink( &CSatchelCharge::Detonate );
	SetNextThink( gpGlobals->curtime );
}

void CSatchelCharge::SatchelTouch( CBaseEntity *pOther )
{
	Assert( pOther );
	if ( pOther->IsSolidFlagSet( FSOLID_TRIGGER | FSOLID_VOLUME_CONTENTS ) )
		return;

	StudioFrameAdvance( );

	SetGravity( 1 );	// normal gravity now

	// HACKHACK - On ground isn't always set, so look for ground underneath
	trace_t tr;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() - Vector( 0, 0, 10 ), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr );

	if ( tr.fraction < 1.0 )
	{
		// add a bit of static friction
		SetAbsVelocity( GetAbsVelocity() * 0.95 );
		SetLocalAngularVelocity( GetLocalAngularVelocity() * 0.9 );
	}

	UpdateSlideSound();

	if ( m_bInAir )
	{
		BounceSound();
		m_bInAir = false;
	}
}

void CSatchelCharge::UpdateSlideSound( void )
{
	// HACKHACK - On ground isn't always set, so look for ground underneath
	trace_t tr;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() - Vector( 0, 0, 10 ), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr );

	if ( !(tr.fraction < 1.0) )
	{
		m_bInAir = true;
	}
}

void CSatchelCharge::SatchelThink( void )
{
	UpdateSlideSound();

	// Bounce movement code gets this think stuck occasionally so check if I've
	// succeeded in moving, otherwise kill my motions.
	if ( ( GetAbsOrigin() - m_vLastPosition ).LengthSqr() < 1 )
	{
		SetAbsVelocity( vec3_origin );

		QAngle angVel = GetLocalAngularVelocity();
		angVel.y = 0;
		SetLocalAngularVelocity( angVel );

		SetThink( NULL );
		return;
	}
	m_vLastPosition = GetAbsOrigin();

	StudioFrameAdvance( );
	SetNextThink( gpGlobals->curtime + 0.1f );

	if ( !IsInWorld() )
	{
		UTIL_Remove( this );
		return;
	}

	Vector vecNewVel = GetAbsVelocity();
	if ( GetWaterLevel() == 3 )
	{
		SetMoveType( MOVETYPE_FLY );
		vecNewVel *= 0.8;
		vecNewVel.z += 8;
		SetLocalAngularVelocity( GetLocalAngularVelocity() * 0.9 );
	}
	else if ( GetWaterLevel() == 0 )
	{
		SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );
	}
	else
	{
		vecNewVel.z -= 8;
	}

	SetAbsVelocity( vecNewVel );
}

void CSatchelCharge::Precache( void )
{
	engine->PrecacheModel( SATCHEL_CHARGE_MODEL );
}

void CSatchelCharge::BounceSound( void )
{
	if ( gpGlobals->curtime > m_flNextBounceSoundTime )
	{
		CPASAttenuationFilter filter( this );
		EmitSound( filter, entindex(), "SatchelCharge.Bounce" );

		m_flNextBounceSoundTime = gpGlobals->curtime + 0.1;
	}
}

CSatchelCharge::CSatchelCharge( void )
{
	m_vLastPosition.Init();
}

#endif // !CLIENT_DLL
