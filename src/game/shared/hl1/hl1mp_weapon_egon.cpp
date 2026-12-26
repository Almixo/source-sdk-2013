//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:		Egon
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "hl1mp_basecombatweapon_shared.h"
#include "Sprite.h"
#include "beam_shared.h"
#include "takedamageinfo.h"
#include "in_buttons.h"

#ifdef CLIENT_DLL
#include "hl1/hl1_c_player.h"
#else
#include "hl1_player.h"
#endif






enum EGON_FIRESTATE { FIRE_OFF, FIRE_STARTUP, FIRE_CHARGE };
enum EGON_FIREMODE { FIRE_NARROW, FIRE_WIDE };

#define EGON_PULSE_INTERVAL			0.1
#define EGON_DISCHARGE_INTERVAL		0.1

#define EGON_BEAM_SPRITE		"sprites/xbeam1.vmt"
#define EGON_FLARE_SPRITE		"sprites/XSpark1.vmt"

extern ConVar sk_plr_dmg_egon_wide;
extern ConVar sk_plr_dmg_egon_narrow;

//-----------------------------------------------------------------------------
// CWeaponEgon
//-----------------------------------------------------------------------------

#ifdef CLIENT_DLL
#define CWeaponEgon C_WeaponEgon
#endif

class CWeaponEgon : public CBaseHL1MPCombatWeapon
{
	DECLARE_CLASS( CWeaponEgon, CBaseHL1MPCombatWeapon );
public:

	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

    CWeaponEgon(void);

	virtual bool	Deploy( void );
	void	PrimaryAttack( void );
    virtual void    Precache( void );
    
	// switches between the narrow and wide beam
	void	SecondaryAttack( void );
	bool	CanPerformSecondaryAttack( void ) const;

	void	WeaponIdle( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = nullptr );
	void	Detach( void );

    //	DECLARE_SERVERCLASS();
    //	DECLARE_DATADESC();

private:
	bool	HasAmmo( void );
	void	UseAmmo( int count );
	void	Attack( void );
	void	EndAttack( void );
	void	Fire( const Vector &vecOrigSrc, const Vector &vecDir );
	void	UpdateEffect( const Vector &startPoint, const Vector &endPoint );
	void	CreateEffect( void );
	void	DestroyEffect( void );
	void	PlayBeamSound( const char *pszSoundName );

	CNetworkVar( EGON_FIRESTATE, m_fireState );
	CNetworkVar( EGON_FIREMODE, m_fireMode );
	CNetworkVar( float, m_flAmmoUseTime );	// since we use < 1 point of ammo per update, we subtract ammo on a timer.
	CNetworkVar( float, m_flShakeTime );
	CNetworkVar( float, m_flStartFireTime );
	CNetworkVar( float, m_flDmgTime );
	CHandle<CSprite>	m_hSprite;
	CHandle<CBeam>		m_hBeam;
	CHandle<CBeam>		m_hNoise;
};

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponEgon, DT_WeaponEgon );

BEGIN_NETWORK_TABLE( CWeaponEgon, DT_WeaponEgon )
#ifdef CLIENT_DLL
	RecvPropInt( RECVINFO( m_fireState ) ),
	RecvPropInt( RECVINFO( m_fireMode ) ),
	RecvPropFloat( RECVINFO( m_flAmmoUseTime ) ),
	RecvPropFloat( RECVINFO( m_flShakeTime ) ),
	RecvPropFloat( RECVINFO( m_flStartFireTime ) ),
	RecvPropFloat( RECVINFO( m_flDmgTime ) ),
#else
	SendPropInt( SENDINFO( m_fireState ) ),
	SendPropInt( SENDINFO( m_fireMode ) ),
	SendPropFloat( SENDINFO( m_flAmmoUseTime ) ),
	SendPropFloat( SENDINFO( m_flShakeTime ) ),
	SendPropFloat( SENDINFO( m_flStartFireTime ) ),
	SendPropFloat( SENDINFO( m_flDmgTime ) ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CWeaponEgon )
#ifdef CLIENT_DLL
	DEFINE_PRED_FIELD( m_fireState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_fireMode, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flAmmoUseTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flShakeTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flStartFireTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flDmgTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
#endif
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_egon, CWeaponEgon );
PRECACHE_WEAPON_REGISTER( weapon_egon );

/*
IMPLEMENT_SERVERCLASS_ST( CWeaponEgon, DT_WeaponEgon )
END_SEND_TABLE()
*/

    /*
BEGIN_DATADESC( CWeaponEgon )
	DEFINE_FIELD( m_fireState, FIELD_INTEGER ),
	DEFINE_FIELD( m_flAmmoUseTime, FIELD_TIME ),
	DEFINE_FIELD( m_flShakeTime, FIELD_TIME ),
	DEFINE_FIELD( m_flStartFireTime, FIELD_TIME ),
	DEFINE_FIELD( m_flDmgTime, FIELD_TIME ),
	DEFINE_FIELD( m_hSprite, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hBeam, FIELD_EHANDLE ),
	DEFINE_FIELD( m_hNoise, FIELD_EHANDLE ),
END_DATADESC()
    */

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CWeaponEgon::CWeaponEgon( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= true;
	m_bAltFiresUnderwater = true;	// Attack() handles water itself
	m_fireMode			= FIRE_WIDE;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CWeaponEgon::Precache( void )
{
    PrecacheScriptSound( "Weapon_Gluon.Start" );
    PrecacheScriptSound( "Weapon_Gluon.Run" );
    PrecacheScriptSound( "Weapon_Gluon.Off" );

	PrecacheModel( EGON_BEAM_SPRITE );
	PrecacheModel( EGON_FLARE_SPRITE );

	BaseClass::Precache();
}

bool CWeaponEgon::Deploy( void )
{
	m_fireState = FIRE_OFF;

	return BaseClass::Deploy();
}

bool CWeaponEgon::HasAmmo( void )
{
	CHL1_Player *pPlayer = ToHL1Player( GetOwner() );
	if ( !pPlayer )
	{
		return false;
	}

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return false;

	return true;
}

void CWeaponEgon::UseAmmo( int count )
{
	CHL1_Player *pPlayer = ToHL1Player( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) >= count )
		pPlayer->RemoveAmmo( count, m_iPrimaryAmmoType );
	else
		pPlayer->RemoveAmmo( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ), m_iPrimaryAmmoType );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CWeaponEgon::PrimaryAttack( void )
{
	CHL1_Player *pPlayer = ToHL1Player( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == 3 )
	{
		if ( m_fireState != FIRE_OFF || m_hBeam )
		{
			EndAttack();
		}
		else
		{
			PlayEmptySound();
		}

		m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
		return;
	}

	Vector vecAiming	= pPlayer->GetAutoaimVector( 0 );
	Vector vecSrc		= pPlayer->Weapon_ShootPosition( );

	switch( m_fireState )
	{
		case FIRE_OFF:
		{
			if ( !HasAmmo() )
			{
				m_flNextPrimaryAttack = gpGlobals->curtime + 0.25;
				m_flNextSecondaryAttack = gpGlobals->curtime + 0.25;
				PlayEmptySound();
				return;
			}

			m_flAmmoUseTime = gpGlobals->curtime;// start using ammo ASAP.

			PlayBeamSound( "Weapon_Gluon.Start" );

			SendWeaponAnim( ACT_VM_PRIMARYATTACK );
						
			m_flShakeTime = 0;
			m_flStartFireTime = gpGlobals->curtime;

			SetWeaponIdleTime( gpGlobals->curtime + 0.1 );

			m_flDmgTime = gpGlobals->curtime + EGON_PULSE_INTERVAL;
			m_fireState = FIRE_STARTUP;
		}
		break;

		case FIRE_STARTUP:
		{
			Fire( vecSrc, vecAiming );
		
			if ( gpGlobals->curtime >= ( m_flStartFireTime + 2.0 ) )
			{
				PlayBeamSound( "Weapon_Gluon.Run" );

				m_fireState = FIRE_CHARGE;
			}

			if ( !HasAmmo() )
			{
				EndAttack();
				m_flNextPrimaryAttack = gpGlobals->curtime + 1.0;
				m_flNextSecondaryAttack = gpGlobals->curtime + 1.0;
			}
		}
		break;

		case FIRE_CHARGE:
		{
			Fire( vecSrc, vecAiming );
		
			if ( !HasAmmo() )
			{
				EndAttack();
				m_flNextPrimaryAttack = gpGlobals->curtime + 1.0;
				m_flNextSecondaryAttack = gpGlobals->curtime + 1.0;
			}
		}
		break;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Only a fresh press switches, so holding alt fire doesn't block the beam
//-----------------------------------------------------------------------------
bool CWeaponEgon::CanPerformSecondaryAttack( void ) const
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer || !( pPlayer->m_afButtonPressed & IN_ATTACK2 ) )
		return false;

	return BaseClass::CanPerformSecondaryAttack();
}

void CWeaponEgon::SecondaryAttack( void )
{
	// stop first, the effects are torn down according to the mode that made them
	if ( m_fireState != FIRE_OFF )
	{
		EndAttack();
	}

	m_fireMode = ( m_fireMode == FIRE_WIDE ) ? FIRE_NARROW : FIRE_WIDE;
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.2;
}

//-----------------------------------------------------------------------------
// Purpose: As in Half-Life, the wide beam hums higher and a touch louder
//-----------------------------------------------------------------------------
void CWeaponEgon::PlayBeamSound( const char *pszSoundName )
{
	CSoundParameters params;
	if ( !GetParametersForSound( pszSoundName, params, nullptr ) )
		return;

	EmitSound_t ep( params );
	ep.m_nPitch = ( m_fireMode == FIRE_WIDE ) ? 125 : 100;
	ep.m_flVolume = ( m_fireMode == FIRE_WIDE ) ? 0.98f : 0.9f;
	ep.m_nFlags |= SND_CHANGE_PITCH;

	CPASAttenuationFilter filter( this, params.soundlevel );
	EmitSound( filter, entindex(), ep );
}

void CWeaponEgon::Fire( const Vector &vecOrigSrc, const Vector &vecDir )
{
	CHL1_Player *pPlayer = ToHL1Player( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	CHL1LagCompensation lagComp( pPlayer );

	//CSoundEnt::InsertSound( SOUND_COMBAT, GetAbsOrigin(), 450, 0.1 );
    WeaponSound( SINGLE );

	Vector vecDest	= vecOrigSrc + (vecDir * 2048);

	trace_t	tr;
	UTIL_TraceLine( vecOrigSrc, vecDest, MASK_SHOT, pPlayer, COLLISION_GROUP_NONE, &tr );

	if ( tr.allsolid )
		return;

	// NULL when the beam reaches nothing; the beam and ammo use must still happen
	CBaseEntity *pEntity = tr.m_pEnt;

	if ( g_pGameRules->IsMultiplayer() )
	{
		if ( m_hSprite )
		{
			if ( pEntity && pEntity->m_takedamage != DAMAGE_NO )
			{
				m_hSprite->TurnOn();
			}
			else
			{
				m_hSprite->TurnOff();
			}
		}
	}

	const bool bWide = ( m_fireMode == FIRE_WIDE );

	if ( m_flDmgTime < gpGlobals->curtime )
	{
		// the narrow beam only hurts what it hits, the wide one also does radius damage
		if ( pEntity && pEntity->m_takedamage != DAMAGE_NO )
		{
			ClearMultiDamage();
			float flDamage = ( bWide ? sk_plr_dmg_egon_wide.GetFloat() : sk_plr_dmg_egon_narrow.GetFloat() ) * g_pGameRules->GetDamageMultiplier();
			CTakeDamageInfo info( this, pPlayer, flDamage, bWide ? ( DMG_ENERGYBEAM | DMG_ALWAYSGIB ) : DMG_ENERGYBEAM );
			CalculateMeleeDamageForce( &info, vecDir, tr.endpos );
			pEntity->DispatchTraceAttack( info, vecDir, &tr );
			ApplyMultiDamage();
		}

		if ( bWide && g_pGameRules->IsMultiplayer() )
		{
			// radius damage a little more potent in multiplayer.
#ifndef CLIENT_DLL
			RadiusDamage( CTakeDamageInfo( this, pPlayer, sk_plr_dmg_egon_wide.GetFloat() * g_pGameRules->GetDamageMultiplier() / 4, DMG_ENERGYBEAM | DMG_BLAST | DMG_ALWAYSGIB ), tr.endpos, 128, CLASS_NONE, nullptr );
#endif
		}

		if ( !pPlayer->IsAlive() )
			return;

		if ( gpGlobals->curtime >= m_flAmmoUseTime )
		{
			UseAmmo( 1 );

			// multiplayer: wide uses 5 ammo/second, narrow 10. single player: wide 10, narrow 6
			float flInterval;
			if ( g_pGameRules->IsMultiplayer() )
				flInterval = bWide ? 0.2f : 0.1f;
			else
				flInterval = bWide ? 0.1f : 0.166f;

			m_flAmmoUseTime = gpGlobals->curtime + flInterval;
		}

		m_flDmgTime = gpGlobals->curtime + ( bWide ? EGON_DISCHARGE_INTERVAL : EGON_PULSE_INTERVAL );
		if ( bWide && m_flShakeTime < gpGlobals->curtime )
		{
#ifndef CLIENT_DLL
			UTIL_ScreenShake( tr.endpos, 5.0, 150.0, 0.75, 250.0, SHAKE_START );
#endif
			m_flShakeTime = gpGlobals->curtime + 1.5;
		}
	}

	Vector vecUp, vecRight;
	QAngle angDir;

	VectorAngles( vecDir, angDir );
	AngleVectors( angDir, nullptr, &vecRight, &vecUp );

	Vector tmpSrc = vecOrigSrc + (vecUp * -8) + (vecRight * 3);
	UpdateEffect( tmpSrc, tr.endpos );
}

void CWeaponEgon::UpdateEffect( const Vector &startPoint, const Vector &endPoint )
{
	if ( !m_hBeam )
	{
		CreateEffect();
	}

	if ( m_hBeam )
	{
		m_hBeam->SetStartPos( endPoint );
	}

	if ( m_hSprite )
	{
		m_hSprite->SetAbsOrigin( endPoint );

		m_hSprite->m_flFrame += 8 * gpGlobals->frametime;
		if ( m_hSprite->m_flFrame > m_hSprite->Frames() )
			m_hSprite->m_flFrame = 0;
	}

	if ( m_hNoise )
	{
		m_hNoise->SetStartPos( endPoint );
	}
}

void CWeaponEgon::CreateEffect( void )
{
#ifndef CLIENT_DLL    
	CHL1_Player *pPlayer = ToHL1Player( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	DestroyEffect();

	const bool bWide = ( m_fireMode == FIRE_WIDE );

	m_hBeam = CBeam::BeamCreate( EGON_BEAM_SPRITE, bWide ? 3.5f : 2.0f );
	m_hBeam->PointEntInit( GetAbsOrigin(), this );
	m_hBeam->SetBeamFlags( FBEAM_SINENOISE );
	m_hBeam->SetEndAttachment( 1 );
	m_hBeam->AddSpawnFlags( SF_BEAM_TEMPORARY );	// Flag these to be destroyed on save/restore or level transition
	m_hBeam->SetOwnerEntity( pPlayer );
	m_hBeam->SetScrollRate( bWide ? 10 : 22 );
	m_hBeam->SetBrightness( 200 );
	if ( bWide )
		m_hBeam->SetColor( 50, 50, 255 );
	else
		m_hBeam->SetColor( 80, 140, 255 );
	m_hBeam->SetNoise( bWide ? 0.2f : 0.05f );

	m_hNoise = CBeam::BeamCreate( EGON_BEAM_SPRITE, bWide ? 5.0f : 3.0f );
	m_hNoise->PointEntInit( GetAbsOrigin(), this );
	m_hNoise->SetEndAttachment( 1 );
	m_hNoise->AddSpawnFlags( SF_BEAM_TEMPORARY );
	m_hNoise->SetOwnerEntity( pPlayer );
	m_hNoise->SetScrollRate( 25 );
	m_hNoise->SetBrightness( 200 );
	if ( bWide )
		m_hNoise->SetColor( 50, 50, 255 );
	else
		m_hNoise->SetColor( 80, 120, 255 );
	m_hNoise->SetNoise( bWide ? 0.8f : 0.2f );

	m_hSprite = CSprite::SpriteCreate( EGON_FLARE_SPRITE, GetAbsOrigin(), false );
	m_hSprite->SetScale( 1.0 );
	m_hSprite->SetTransparency( kRenderGlow, 255, 255, 255, 255, kRenderFxNoDissipation );
	m_hSprite->AddSpawnFlags( SF_SPRITE_TEMPORARY );
	m_hSprite->SetOwnerEntity( pPlayer );
#endif    
}


void CWeaponEgon::DestroyEffect( void )
{
#ifndef CLIENT_DLL    
	if ( m_hBeam )
	{
		UTIL_Remove( m_hBeam );
		m_hBeam = nullptr;
	}
	if ( m_hNoise )
	{
		UTIL_Remove( m_hNoise );
		m_hNoise = nullptr;
	}
	if ( m_hSprite )
	{
		// only the wide beam leaves a flare behind
		if ( m_fireMode == FIRE_WIDE )
			m_hSprite->Expand( 10, 500 );
		else
			UTIL_Remove( m_hSprite );

		m_hSprite = nullptr;
	}
#endif
}

void CWeaponEgon::EndAttack( void )
{
    StopSound( "Weapon_Gluon.Run" );
	
	if ( m_fireState != FIRE_OFF )
	{
        EmitSound( "Weapon_Gluon.Off" );
	}

	SetWeaponIdleTime( gpGlobals->curtime + 2.0 );
	m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;

	m_fireState = FIRE_OFF;

	DestroyEffect();
}

bool CWeaponEgon::Holster( CBaseCombatWeapon *pSwitchingTo )
{
    EndAttack();

	return BaseClass::Holster( pSwitchingTo );
}

void CWeaponEgon::Detach( void )
{
	// Weapons packed on death are detached without a holster; don't leave the beam behind
	if ( m_fireState != FIRE_OFF || m_hBeam )
	{
		EndAttack();
	}

	BaseClass::Detach();
}

void CWeaponEgon::WeaponIdle( void )
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	if ( m_fireState != FIRE_OFF )
		 EndAttack();
	
	int iAnim;

	float flRand = SharedRandomFloat( "egonidle", 0,1 );
	float flIdleTime;
	if ( flRand <= 0.5 )
	{
		iAnim = ACT_VM_IDLE;
		flIdleTime = gpGlobals->curtime + SharedRandomFloat( "egonidletime", 10, 15 );
	}
	else 
	{
		iAnim = ACT_VM_FIDGET;
		flIdleTime = gpGlobals->curtime + 3.0;
	}

	SendWeaponAnim( iAnim );

	SetWeaponIdleTime( flIdleTime );
}
