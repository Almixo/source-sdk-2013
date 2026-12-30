//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_basecombatweapon_shared.h"
#include "Sprite.h"
#include "beam_shared.h"
#include "in_buttons.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

enum EGON_FIRESTATE { FIRE_OFF, FIRE_STARTUP, FIRE_CHARGE };

#define EGON_PULSE_INTERVAL			0.1
#define EGON_DISCHARGE_INTERVAL		0.1

#define EGON_RANGE					2048

// Half-Life's jitter for the inner and the outer beam
#define EGON_BEAM_NOISE				0.2
#define EGON_OUTER_BEAM_NOISE		0.08

#define EGON_BEAM_SPRITE		"sprites/xbeam1.vmt"
#define EGON_FLARE_SPRITE		"sprites/XSpark1.vmt"

extern ConVar sk_plr_dmg_egon_wide;

#ifdef CLIENT_DLL
#define CWeaponEgon C_WeaponEgon
#endif

class CWeaponEgon : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponEgon, CBaseHL1CombatWeapon );
public:

	CWeaponEgon( void );

	virtual bool	Deploy( void );
	void	PrimaryAttack( void );
	virtual void	Precache( void );

	virtual void	ItemPostFrame( void );

	void	WeaponIdle( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
#ifdef CLIENT_DLL
	virtual void	OnDataChanged( DataUpdateType_t updateType );
	virtual void	ClientThink( void );
	void			UpdateBeamLook( bool bLocalPlayer );
#endif

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	bool	HasAmmo( void );
	void	UseAmmo( int count );
	void	Attack( void );
	void	EndAttack( void );
	void	Fire( const Vector &vecOrigSrc, const Vector &vecDir );
	void	PlayEgonSound( const char *pszSoundName );
#ifndef CLIENT_DLL
	void	UpdateEffect( const Vector &endPoint );
	void	CreateEffect( void );
	void	DestroyEffect( void );
#endif

	CNetworkVar( int, m_fireState );
	CNetworkVar( float, m_flAmmoUseTime );	// since we use < 1 point of ammo per update, we subtract ammo on a timer.
	CNetworkVar( float, m_flShakeTime );
	CNetworkVar( float, m_flStartFireTime );
	CNetworkVar( float, m_flDmgTime );
	// the server's, which our own client also moves
	CNetworkHandle( CSprite, m_hSprite );
	CNetworkHandle( CBeam, m_hBeam );
	CNetworkHandle( CBeam, m_hNoise );
};

LINK_ENTITY_TO_CLASS( weapon_egon, CWeaponEgon );

PRECACHE_WEAPON_REGISTER( weapon_egon );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponEgon, DT_WeaponEgon )

BEGIN_NETWORK_TABLE( CWeaponEgon, DT_WeaponEgon )
#ifdef CLIENT_DLL
	RecvPropInt( RECVINFO( m_fireState ) ),
	RecvPropFloat( RECVINFO( m_flAmmoUseTime ) ),
	RecvPropFloat( RECVINFO( m_flShakeTime ) ),
	RecvPropFloat( RECVINFO( m_flStartFireTime ) ),
	RecvPropFloat( RECVINFO( m_flDmgTime ) ),
	RecvPropEHandle( RECVINFO( m_hSprite ) ),
	RecvPropEHandle( RECVINFO( m_hBeam ) ),
	RecvPropEHandle( RECVINFO( m_hNoise ) ),
#else
	SendPropInt( SENDINFO( m_fireState ) ),
	SendPropFloat( SENDINFO( m_flAmmoUseTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flShakeTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flStartFireTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flDmgTime ), 0, SPROP_NOSCALE ),
	SendPropEHandle( SENDINFO( m_hSprite ) ),
	SendPropEHandle( SENDINFO( m_hBeam ) ),
	SendPropEHandle( SENDINFO( m_hNoise ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponEgon )
	DEFINE_PRED_FIELD( m_fireState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flAmmoUseTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flShakeTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flStartFireTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flDmgTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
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
#endif

CWeaponEgon::CWeaponEgon( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= true;
}

void CWeaponEgon::Precache( void )
{
	PrecacheScriptSound( "Weapon_Gluon.Start" );
	PrecacheScriptSound( "Weapon_Gluon.Run" );
	PrecacheScriptSound( "Weapon_Gluon.Off" );

	PrecacheModel( EGON_BEAM_SPRITE );
	PrecacheModel( EGON_FLARE_SPRITE );

	BaseClass::Precache();
}

#ifdef CLIENT_DLL
void CWeaponEgon::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Half-Life's shooter sees a steady beam made by their own client,
//			everyone else sees the server's, which pulses
//-----------------------------------------------------------------------------
void CWeaponEgon::UpdateBeamLook( bool bLocalPlayer )
{
	if ( !m_hBeam || !m_hNoise )
		return;

	// set here as the server can't: it networks the jitter in steps of 0.25
	m_hBeam->SetNoise( EGON_BEAM_NOISE );
	m_hNoise->SetNoise( EGON_OUTER_BEAM_NOISE );

	if ( bLocalPlayer )
		return;

	// 0 as a pulse starts, 1 as it ends
	const float flBlend = fmod( gpGlobals->curtime, EGON_DISCHARGE_INTERVAL ) / EGON_DISCHARGE_INTERVAL;
	const float flWidth = 4.0 - ( 2.0 * flBlend );

	m_hBeam->SetWidth( flWidth );
	m_hBeam->SetEndWidth( flWidth );
	m_hBeam->SetBrightness( 255 - ( 180 * flBlend ) );
	m_hBeam->SetColor( 30 + ( 25 * flBlend ), 30 + ( 30 * flBlend ), 64 + 80 * fabs( sin( gpGlobals->curtime * 10 ) ) );

	m_hNoise->SetWidth( 5.5 );
	m_hNoise->SetEndWidth( 5.5 );
	m_hNoise->SetBrightness( 100 );
}

//-----------------------------------------------------------------------------
// Purpose: The server's beam and flare trail our aim by a round trip. Half-Life
//			draws its own player's beam on the client: move ours each frame.
//-----------------------------------------------------------------------------
void CWeaponEgon::ClientThink( void )
{
	BaseClass::ClientThink();

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	const bool bLocalPlayer = ( pPlayer && GetOwner() == pPlayer );

	UpdateBeamLook( bLocalPlayer );

	if ( !bLocalPlayer || m_fireState == FIRE_OFF )
		return;

	// not GetAutoaimVector(): the client's goes by the player's own angles,
	// which the server levels to match the legs
	Vector vecForward;
	AngleVectors( pPlayer->EyeAngles() + pPlayer->m_Local.m_vecPunchAngle, &vecForward );

	const Vector vecSrc = pPlayer->Weapon_ShootPosition();

	trace_t tr;
	UTIL_TraceLine( vecSrc, vecSrc + vecForward * EGON_RANGE, MASK_SHOT, pPlayer, COLLISION_GROUP_NONE, &tr );

	if ( m_hBeam )
	{
		m_hBeam->SetStartPos( tr.endpos );
	}

	if ( m_hNoise )
	{
		m_hNoise->SetStartPos( tr.endpos );
	}

	if ( m_hSprite )
	{
		m_hSprite->SetAbsOrigin( tr.endpos );
	}
}
#endif // CLIENT_DLL

bool CWeaponEgon::Deploy( void )
{
	m_fireState = FIRE_OFF;

	return BaseClass::Deploy();
}

bool CWeaponEgon::HasAmmo( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return false;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return false;

	return true;
}

void CWeaponEgon::UseAmmo( int count )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) >= count )
		pPlayer->RemoveAmmo( count, m_iPrimaryAmmoType );
	else
		pPlayer->RemoveAmmo( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ), m_iPrimaryAmmoType );
}

//-----------------------------------------------------------------------------
// Purpose: There is no alternate fire. Drop the button, or holding it would
//			keep the base from ever ending the primary's beam.
//-----------------------------------------------------------------------------
void CWeaponEgon::ItemPostFrame( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer )
	{
		pPlayer->m_nButtons &= ~IN_ATTACK2;
	}

	BaseClass::ItemPostFrame();
}

//-----------------------------------------------------------------------------
// Purpose: The shooter's own client plays these as it predicts the shot, so
//			they aren't late by a round trip
//-----------------------------------------------------------------------------
void CWeaponEgon::PlayEgonSound( const char *pszSoundName )
{
	CPASAttenuationFilter filter( this, pszSoundName );

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer && pPlayer == GetPredictionPlayer() )
	{
		filter.UsePredictionRules();
	}

	EmitSound( filter, entindex(), pszSoundName );
}

void CWeaponEgon::PrimaryAttack( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == 3 )
	{
		if ( m_fireState != FIRE_OFF )
		{
			EndAttack();
		}
		else
		{
			WeaponSound( EMPTY );
		}

		m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
		return;
	}

	Vector vecAiming	= pPlayer->GetAutoaimVector( 0 );
	Vector vecSrc		= pPlayer->Weapon_ShootPosition( );

	switch ( m_fireState )
	{
		case FIRE_OFF:
		{
			if ( !HasAmmo() )
			{
				m_flNextPrimaryAttack = gpGlobals->curtime + 0.25;
				m_flNextSecondaryAttack = gpGlobals->curtime + 0.25;
				WeaponSound( EMPTY );
				return;
			}

			m_flAmmoUseTime = gpGlobals->curtime;	// start using ammo ASAP.

			PlayEgonSound( "Weapon_Gluon.Start" );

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
				PlayEgonSound( "Weapon_Gluon.Run" );

				SendWeaponAnim( ACT_VM_PRIMARYATTACK );
				SetWeaponIdleTime( gpGlobals->curtime + 0.1 );	// or release waits out the animation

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

void CWeaponEgon::Fire( const Vector &vecOrigSrc, const Vector &vecDir )
{
#ifndef CLIENT_DLL
	CHL1LagCompensation lagComp( ToBasePlayer( GetOwner() ) );
#endif

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	MakeWeaponNoise( 450 );
	WeaponSound( SINGLE );

	Vector vecDest	= vecOrigSrc + (vecDir * EGON_RANGE);

	trace_t	tr;
	UTIL_TraceLine( vecOrigSrc, vecDest, MASK_SHOT, pPlayer, COLLISION_GROUP_NONE, &tr );

	if ( tr.allsolid )
		return;

	// NULL when nothing is in range; the beam is still drawn and still uses ammo
	CBaseEntity *pEntity = tr.m_pEnt;

#ifndef CLIENT_DLL
	if ( g_pGameRules->IsMultiplayer() )
	{
		if ( m_hSprite )
		{
			// not TurnOn(), which restarts the flare's animation every time
			if ( pEntity && pEntity->m_takedamage != DAMAGE_NO )
			{
				m_hSprite->RemoveEffects( EF_NODRAW );
			}
			else
			{
				m_hSprite->AddEffects( EF_NODRAW );
			}
		}
	}
#endif

	if ( m_flDmgTime < gpGlobals->curtime )
	{
		// wide mode does damage to the ent, and radius damage
		if ( pEntity && pEntity->m_takedamage != DAMAGE_NO )
		{
			ClearMultiDamage();
			CTakeDamageInfo info( this, pPlayer, sk_plr_dmg_egon_wide.GetFloat() * g_pGameRules->GetDamageMultiplier(), DMG_ENERGYBEAM | DMG_ALWAYSGIB );
			CalculateMeleeDamageForce( &info, vecDir, tr.endpos );
			if ( HL1_IsFirstTimePredicted() )
				pEntity->DispatchTraceAttack( info, vecDir, &tr );
			ApplyMultiDamage();
		}

		if ( g_pGameRules->IsMultiplayer() )
		{
			// radius damage a little more potent in multiplayer.
#ifndef CLIENT_DLL
			RadiusDamage( CTakeDamageInfo( this, pPlayer, sk_plr_dmg_egon_wide.GetFloat() * g_pGameRules->GetDamageMultiplier() / 4, DMG_ENERGYBEAM | DMG_BLAST | DMG_ALWAYSGIB ), tr.endpos, 128, CLASS_NONE, NULL );
#endif
		}

		if ( !pPlayer->IsAlive() )
			return;

		if ( g_pGameRules->IsMultiplayer() )
		{
			// multiplayer uses 5 ammo/second
			if ( gpGlobals->curtime >= m_flAmmoUseTime )
			{
				UseAmmo( 1 );
				m_flAmmoUseTime = gpGlobals->curtime + 0.2;
			}
		}
		else
		{
			// Wide mode uses 10 charges per second in single player
			if ( gpGlobals->curtime >= m_flAmmoUseTime )
			{
				UseAmmo( 1 );
				m_flAmmoUseTime = gpGlobals->curtime + 0.1;
			}
		}

		m_flDmgTime = gpGlobals->curtime + EGON_DISCHARGE_INTERVAL;
		if ( m_flShakeTime < gpGlobals->curtime )
		{
#ifndef CLIENT_DLL
			UTIL_ScreenShake( tr.endpos, 5.0, 150.0, 0.75, 250.0, SHAKE_START );
#endif
			m_flShakeTime = gpGlobals->curtime + 1.5;
		}
	}

#ifndef CLIENT_DLL
	UpdateEffect( tr.endpos );
#endif
}

#ifndef CLIENT_DLL
void CWeaponEgon::UpdateEffect( const Vector &endPoint )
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
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	DestroyEffect();

	m_hBeam = CBeam::BeamCreate( EGON_BEAM_SPRITE, 3.5 );
	m_hBeam->PointEntInit( GetAbsOrigin(), this );
	m_hBeam->SetBeamFlags( FBEAM_SINENOISE );
	m_hBeam->SetEndAttachment( 1 );
	m_hBeam->AddSpawnFlags( SF_BEAM_TEMPORARY );	// Flag these to be destroyed on save/restore or level transition
	m_hBeam->SetOwnerEntity( pPlayer );
	m_hBeam->SetScrollRate( 10 );
	m_hBeam->SetBrightness( 200 );
	m_hBeam->SetColor( 50, 50, 255 );
	m_hBeam->SetNoise( EGON_BEAM_NOISE );

	m_hNoise = CBeam::BeamCreate( EGON_BEAM_SPRITE, 5.0 );
	m_hNoise->PointEntInit( GetAbsOrigin(), this );
	m_hNoise->SetEndAttachment( 1 );
	m_hNoise->AddSpawnFlags( SF_BEAM_TEMPORARY );
	m_hNoise->SetOwnerEntity( pPlayer );
	m_hNoise->SetScrollRate( 25 );
	m_hNoise->SetBrightness( 200 );
	m_hNoise->SetColor( 50, 50, 255 );
	m_hNoise->SetNoise( EGON_OUTER_BEAM_NOISE );

	m_hSprite = CSprite::SpriteCreate( EGON_FLARE_SPRITE, GetAbsOrigin(), false );
	m_hSprite->SetScale( 1.0 );
	m_hSprite->SetTransparency( kRenderGlow, 255, 255, 255, 255, kRenderFxNoDissipation );
	m_hSprite->AddSpawnFlags( SF_SPRITE_TEMPORARY );
	m_hSprite->SetOwnerEntity( pPlayer );
}

void CWeaponEgon::DestroyEffect( void )
{
	if ( m_hBeam )
	{
		UTIL_Remove( m_hBeam );
		m_hBeam = NULL;
	}
	if ( m_hNoise )
	{
		UTIL_Remove( m_hNoise );
		m_hNoise = NULL;
	}
	if ( m_hSprite )
	{
		m_hSprite->Expand( 10, 500 );
		m_hSprite = NULL;
	}
}
#endif // !CLIENT_DLL

void CWeaponEgon::EndAttack( void )
{
	// a replayed prediction mustn't cut off a sound started since
	if ( HL1_IsFirstTimePredicted() )
	{
		StopSound( "Weapon_Gluon.Run" );
	}

	if ( m_fireState != FIRE_OFF )
	{
		PlayEgonSound( "Weapon_Gluon.Off" );
	}

	SetWeaponIdleTime( gpGlobals->curtime + 2.0 );
	m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
	m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;

	m_fireState = FIRE_OFF;

#ifndef CLIENT_DLL
	DestroyEffect();
#endif
}

bool CWeaponEgon::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	EndAttack();

	return BaseClass::Holster( pSwitchingTo );
}

void CWeaponEgon::WeaponIdle( void )
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	if ( m_fireState != FIRE_OFF )
		EndAttack();

	int iAnim;

	float flRand = SharedRandomFloat( "egon1", 0, 1 );
	float flIdleTime;
	if ( flRand <= 0.5 )
	{
		iAnim = ACT_VM_IDLE;
		flIdleTime = gpGlobals->curtime + SharedRandomFloat( "egon2", 10, 15 );
	}
	else
	{
		iAnim = ACT_VM_FIDGET;
		flIdleTime = gpGlobals->curtime + 3.0;
	}

	SendWeaponAnim( iAnim );

	SetWeaponIdleTime( flIdleTime );
}
