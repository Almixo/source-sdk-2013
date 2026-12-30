//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_basecombatweapon_shared.h"
#ifdef CLIENT_DLL
#include "c_te_effect_dispatch.h"
#else
#include "soundent.h"
#include "soundenvelope.h"
#include "te_effect_dispatch.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define GAUSS_GLOW_SPRITE	"sprites/hotglow.vmt"
#define GAUSS_BEAM_SPRITE	"sprites/smoke.vmt"

extern ConVar sk_plr_dmg_gauss;

#ifdef CLIENT_DLL
#define CWeaponGauss C_WeaponGauss
#endif

class CWeaponGauss : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponGauss, CBaseHL1CombatWeapon );
public:

	CWeaponGauss( void );

	void	Precache( void );
	void	PrimaryAttack( void );
	void	SecondaryAttack( void );
	void	WeaponIdle( void );
	void	AddViewKick( void );
	bool	Deploy( void );
	bool	Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

private:
	void	StopSpinSound( void );
	float	GetFullChargeTime( void );
	void	StartFire( void );
	void	Fire( Vector vecOrigSrc, Vector vecDir, float flDamage );

	CNetworkVar( int, m_nAttackState );
	CNetworkVar( float, m_flStartCharge );
	CNetworkVar( float, m_flAmmoStartCharge );
	CNetworkVar( float, m_flPlayAftershock );
	CNetworkVar( float, m_flNextAmmoBurn );	// while charging, when to absorb another unit of ammo
	CNetworkVar( bool, m_bPrimaryFire );

#ifndef CLIENT_DLL
	CSoundPatch	*m_sndCharge;
#endif
};

LINK_ENTITY_TO_CLASS( weapon_gauss, CWeaponGauss );

PRECACHE_WEAPON_REGISTER( weapon_gauss );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponGauss, DT_WeaponGauss )

BEGIN_NETWORK_TABLE( CWeaponGauss, DT_WeaponGauss )
#ifdef CLIENT_DLL
	RecvPropInt( RECVINFO( m_nAttackState ) ),
	RecvPropBool( RECVINFO( m_bPrimaryFire ) ),
	RecvPropFloat( RECVINFO( m_flStartCharge ) ),
	RecvPropFloat( RECVINFO( m_flAmmoStartCharge ) ),
	RecvPropFloat( RECVINFO( m_flPlayAftershock ) ),
	RecvPropFloat( RECVINFO( m_flNextAmmoBurn ) ),
#else
	SendPropInt( SENDINFO( m_nAttackState ) ),
	SendPropBool( SENDINFO( m_bPrimaryFire ) ),
	SendPropFloat( SENDINFO( m_flStartCharge ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flAmmoStartCharge ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flPlayAftershock ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flNextAmmoBurn ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponGauss )
	DEFINE_PRED_FIELD( m_nAttackState, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bPrimaryFire, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flStartCharge, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flAmmoStartCharge, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flPlayAftershock, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD_TOL( m_flNextAmmoBurn, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponGauss )
	DEFINE_FIELD( m_nAttackState, FIELD_INTEGER ),
	DEFINE_FIELD( m_bPrimaryFire,	FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flStartCharge, FIELD_TIME ),
	DEFINE_FIELD( m_flAmmoStartCharge, FIELD_TIME ),
	DEFINE_FIELD( m_flPlayAftershock, FIELD_TIME ),
	DEFINE_FIELD( m_flNextAmmoBurn, FIELD_TIME ),
	DEFINE_SOUNDPATCH( m_sndCharge ),
END_DATADESC()
#endif

CWeaponGauss::CWeaponGauss( void )
{
	m_bReloadsSingly	= false;
	m_bFiresUnderwater	= false;
	m_bAltFiresUnderwater	= true;	// so that a charge can go off in the water

	m_bPrimaryFire		= false;
	m_nAttackState		= 0;
#ifndef CLIENT_DLL
	m_sndCharge			= NULL;
#endif
}

void CWeaponGauss::Precache( void )
{
	PrecacheModel( GAUSS_GLOW_SPRITE );
	PrecacheModel( GAUSS_BEAM_SPRITE );

	PrecacheScriptSound( "Weapon_Gauss.Zap1" );
	PrecacheScriptSound( "Weapon_Gauss.Zap2" );
	PrecacheScriptSound( "Weapon_Gauss.Fire" );
	PrecacheScriptSound( "Weapon_Gauss.StaticDischarge" );
	PrecacheScriptSound( "Weapon_Gauss.Spin" );

	BaseClass::Precache();
}

float CWeaponGauss::GetFullChargeTime( void )
{
	if ( g_pGameRules->IsMultiplayer() )
	{
		return 1.5;
	}
	else
	{
		return 4;
	}
}

void CWeaponGauss::PrimaryAttack( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == 3 )
	{
		WeaponSound( EMPTY );
		m_flNextSecondaryAttack = m_flNextPrimaryAttack = gpGlobals->curtime + 0.15;
		return;
	}

	if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) < 2 )
	{
		WeaponSound( EMPTY );
		pPlayer->SetNextAttack( gpGlobals->curtime + 0.5 );
		return;
	}

	MakeWeaponNoise( 450 );
	m_bPrimaryFire = true;

	pPlayer->RemoveAmmo( 2, m_iPrimaryAmmoType );

	StartFire();
	m_nAttackState = 0;
	SetWeaponIdleTime( gpGlobals->curtime + 1.0 );
	pPlayer->SetNextAttack( gpGlobals->curtime + 0.2 );
}

void CWeaponGauss::SecondaryAttack( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	// keep a stale charge time (level transition) from lying in the future
	m_flStartCharge = Min( (float)m_flStartCharge, gpGlobals->curtime );

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == 3 )
	{
		if ( m_nAttackState != 0 )
		{
#ifndef CLIENT_DLL
			CPASAttenuationFilter filter( this );
			EmitSound( filter, entindex(), "Weapon_Gauss.Zap1" );
#endif
			StopSpinSound();
			SendWeaponAnim( ACT_VM_IDLE );
			m_nAttackState = 0;
		}
		else
		{
			WeaponSound( EMPTY );
		}

		m_flNextSecondaryAttack = m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
		return;
	}

	if ( m_nAttackState == 0 )
	{
		if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		{
			WeaponSound( EMPTY );
			pPlayer->SetNextAttack( gpGlobals->curtime + 0.5 );
			return;
		}

		m_bPrimaryFire = false;

		pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );	// take one ammo just to start the spin
		m_flNextAmmoBurn = gpGlobals->curtime;

		// spin up
		MakeWeaponNoise( 256 );

		SendWeaponAnim( ACT_GAUSS_SPINUP );
		m_nAttackState = 1;
		SetWeaponIdleTime( gpGlobals->curtime + 0.5 );
		m_flStartCharge = gpGlobals->curtime;
		m_flAmmoStartCharge = gpGlobals->curtime + GetFullChargeTime();

		// Start looping sound
#ifndef CLIENT_DLL
		if ( m_sndCharge == NULL )
		{
			CPASAttenuationFilter filter( this );
			m_sndCharge	= CSoundEnvelopeController::GetController().SoundCreate( filter, entindex(), CHAN_WEAPON, "ambience/pulsemachine.wav", ATTN_NORM );
		}

		assert( m_sndCharge != NULL );
		if ( m_sndCharge != NULL )
		{
			CSoundEnvelopeController::GetController().Play( m_sndCharge, 1.0f, 110 );
		}
#endif
	}
	else if ( m_nAttackState == 1 )
	{
		if ( HasWeaponIdleTimeElapsed() )
		{
			SendWeaponAnim( ACT_GAUSS_SPINCYCLE );
			m_nAttackState = 2;
		}
	}
	else
	{
		// during the charging process, eat one bit of ammo every once in a while
		if ( gpGlobals->curtime >= m_flNextAmmoBurn && m_flNextAmmoBurn != 1000 )
		{
			pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );

			if ( g_pGameRules->IsMultiplayer() )
			{
				m_flNextAmmoBurn = gpGlobals->curtime + 0.1;
			}
			else
			{
				m_flNextAmmoBurn = gpGlobals->curtime + 0.3;
			}
		}

		if ( pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		{
			// out of ammo! force the gun to fire
			StartFire();
			m_nAttackState = 0;
			SetWeaponIdleTime( gpGlobals->curtime + 1.0 );
			pPlayer->SetNextAttack( gpGlobals->curtime + 1 );
			return;
		}

		if ( gpGlobals->curtime >= m_flAmmoStartCharge )
		{
			// don't eat any more ammo after gun is fully charged.
			m_flNextAmmoBurn = 1000;
		}

		int pitch = ( gpGlobals->curtime - m_flStartCharge ) * ( 150 / GetFullChargeTime() ) + 100;
		if ( pitch > 250 )
			pitch = 250;

#ifndef CLIENT_DLL
		if ( m_sndCharge != NULL )
		{
			CSoundEnvelopeController::GetController().SoundChangePitch( m_sndCharge, pitch, 0 );
		}
#endif

		MakeWeaponNoise( 256 );

		if ( m_flStartCharge < gpGlobals->curtime - 10 )
		{
#ifndef CLIENT_DLL
			CPASAttenuationFilter filter( this );

			// Player charged up too long. Zap him.
			EmitSound( filter, entindex(), "Weapon_Gauss.Zap1" );
			EmitSound( filter, entindex(), "Weapon_Gauss.Zap2" );
#endif

			m_nAttackState = 0;
			SetWeaponIdleTime( gpGlobals->curtime + 1.0 );
			pPlayer->SetNextAttack( gpGlobals->curtime + 1.0 );

			// Add DMG_CRUSH because we don't want any physics force
#ifndef CLIENT_DLL
			pPlayer->TakeDamage( CTakeDamageInfo( this, this, 50, DMG_SHOCK | DMG_CRUSH ) );

			color32 gaussDamage = { 255, 128, 0, 128 };
			UTIL_ScreenFade( pPlayer, gaussDamage, 2, 0.5, FFADE_IN );
#endif

			SendWeaponAnim( ACT_VM_IDLE );

			StopSpinSound();
			// Player may have been killed and this weapon dropped, don't execute any more code after this!
			return;
		}
	}
}

//=========================================================
// StartFire- since all of this code has to run and then
// call Fire(), it was easier at this point to rip it out
// of weaponidle() and make its own function than to try to
// merge this into Fire(), which has some identical variable names
//=========================================================
void CWeaponGauss::StartFire( void )
{
	float flDamage;

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	Vector vecAiming	= pPlayer->GetAutoaimVector( 0 );
	Vector vecSrc		= pPlayer->Weapon_ShootPosition( );

	if ( gpGlobals->curtime - m_flStartCharge > GetFullChargeTime() )
	{
		flDamage = 200;
	}
	else
	{
		flDamage = 200 * (( gpGlobals->curtime - m_flStartCharge) / GetFullChargeTime() );
	}

	if ( m_bPrimaryFire )
	{
		flDamage = sk_plr_dmg_gauss.GetFloat() * g_pGameRules->GetDamageMultiplier();
	}

	Vector	vecNewVel	= pPlayer->GetAbsVelocity();
	float	flZVel		= vecNewVel.z;

	if ( !m_bPrimaryFire )
	{
		vecNewVel = vecNewVel - vecAiming * flDamage * 5;
		pPlayer->SetAbsVelocity( vecNewVel );
	}

	if ( !g_pGameRules->IsMultiplayer() )
	{
		// in deathmatch, gauss can pop you up into the air. Not in single play.
		vecNewVel.z = flZVel;
		pPlayer->SetAbsVelocity( vecNewVel );
	}

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	// time until aftershock 'static discharge' sound
	m_flPlayAftershock = gpGlobals->curtime + SharedRandomFloat( "gauss1", 0.3, 0.8 );

	Fire( vecSrc, vecAiming, flDamage );
}

static void GaussEffect( const char *pszName, const CEffectData &data )
{
#ifdef CLIENT_DLL
	if ( HL1_IsFirstTimePredicted() )
		DispatchEffect( pszName, data );
#else
	CBroadcastRecipientFilter filter;
	te->DispatchEffect( filter, 0.0, data.m_vOrigin, pszName, data );
#endif
}

void CWeaponGauss::Fire( Vector vecOrigSrc, Vector vecDir, float flDamage )
{
#ifndef CLIENT_DLL
	CHL1LagCompensation lagComp( ToBasePlayer( GetOwner() ) );
#endif

	CBaseEntity *pIgnore;
	Vector		vecSrc		= vecOrigSrc;
	Vector		vecDest		= vecSrc + vecDir * MAX_TRACE_LENGTH;
	bool		fFirstBeam	= true;
	bool		fHasPunched = false;
	int			nMaxHits	= 10;

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
	{
		return;
	}

	MakeWeaponNoise( 450 );

	StopSpinSound();

	pIgnore = pPlayer;

	while ( flDamage > 10 && nMaxHits > 0 )
	{
		trace_t	tr;

		nMaxHits--;

		UTIL_TraceLine( vecSrc, vecDest, MASK_SHOT, pIgnore, COLLISION_GROUP_NONE, &tr );

		if ( tr.allsolid )
			break;

		CBaseEntity *pEntity = tr.m_pEnt;
		if ( pEntity == NULL )
			break;

		CEffectData	data6;
		if ( fFirstBeam )
		{
			pPlayer->DoMuzzleFlash();
			fFirstBeam = false;

			data6.m_vOrigin		= tr.endpos;
#ifdef CLIENT_DLL
			data6.m_hEntity	= pPlayer->GetRefEHandle();
#else
			data6.m_nEntIndex	= pPlayer->entindex();
#endif
			data6.m_fFlags		= m_bPrimaryFire;
			data6.m_nColor		= m_bPrimaryFire ? 200 : Min( flDamage, 255.0f );
			GaussEffect( "HL1GaussBeam", data6 );
		}
		else
		{
			data6.m_vOrigin		= tr.endpos;
			data6.m_vStart		= vecSrc;
			data6.m_fFlags		= m_bPrimaryFire;
			data6.m_nColor		= m_bPrimaryFire ? 200 : Min( flDamage, 255.0f );
			GaussEffect( "HL1GaussBeamReflect", data6 );
		}

		bool fShouldDamageEntity = ( pEntity->m_takedamage != DAMAGE_NO );

		if ( fShouldDamageEntity )
		{
			ClearMultiDamage();
			CTakeDamageInfo info( this, pPlayer, flDamage, DMG_BULLET );
			CalculateMeleeDamageForce( &info, vecDir, tr.endpos );
			// hitting yourself with a reflected beam never counts as a headshot
			if ( pEntity == pPlayer )
			{
				tr.hitgroup = HITGROUP_GENERIC;
			}
			if ( HL1_IsFirstTimePredicted() )
				pEntity->DispatchTraceAttack( info, vecDir, &tr );
			ApplyMultiDamage();
		}

		if ( pEntity->IsBSPModel() && !fShouldDamageEntity )
		{
			float n;

			pIgnore = NULL;

			n = -DotProduct( tr.plane.normal, vecDir );

			if ( n < 0.5 ) // 60 degrees
			{
				// reflect
				Vector vecReflect;

				vecReflect = 2.0 * tr.plane.normal * n + vecDir;
				vecDir = vecReflect;
				vecSrc = tr.endpos;
				vecDest = vecSrc + vecDir * MAX_TRACE_LENGTH;

				// explode a bit
#ifndef CLIENT_DLL
				RadiusDamage( CTakeDamageInfo( this, pPlayer, flDamage * n, DMG_BLAST ), tr.endpos, flDamage * n * 2.5, CLASS_NONE, NULL );
#endif

				CEffectData	data1;
				data1.m_vOrigin		= tr.endpos;
				data1.m_vNormal		= tr.plane.normal;
				data1.m_flMagnitude	= flDamage * n;
				GaussEffect( "HL1GaussReflect", data1 );

				// lose energy
				if ( n == 0 )
					n = 0.1;

				flDamage = flDamage * (1 - n);
			}
			else
			{
				// tunnel
				if ( HL1_IsFirstTimePredicted() )
					UTIL_ImpactTrace( &tr, DMG_ENERGYBEAM );

				CEffectData	data4;
				data4.m_vOrigin		= tr.endpos;
				data4.m_flMagnitude	= flDamage;
				GaussEffect( "HL1GaussWallImpact1", data4 );

				// limit it to one hole punch
				if ( fHasPunched )
					break;

				fHasPunched = true;

				// try punching through wall if secondary attack (primary is incapable of breaking through)
				if ( !m_bPrimaryFire )
				{
					trace_t punch_tr;

					UTIL_TraceLine( tr.endpos + vecDir * 8, vecDest, MASK_SHOT, pIgnore, COLLISION_GROUP_NONE, &punch_tr );
					if ( !punch_tr.allsolid )
					{
						trace_t exit_tr;
						// trace backwards to find exit point
						UTIL_TraceLine( punch_tr.endpos, tr.endpos, MASK_SHOT, pIgnore, COLLISION_GROUP_NONE, &exit_tr );

						float n = (exit_tr.endpos - tr.endpos).Length( );

						if ( n < flDamage )
						{
							if ( n == 0 )
								n = 1;

							flDamage -= n;

							CEffectData	data2;
							data2.m_vOrigin		= tr.endpos;
							data2.m_vNormal		= vecDir;
							GaussEffect( "HL1GaussWallPunchEnter", data2 );

							if ( HL1_IsFirstTimePredicted() )
								UTIL_ImpactTrace( &exit_tr, DMG_ENERGYBEAM );

							CEffectData	data3;
							data3.m_vOrigin		= exit_tr.endpos;
							data3.m_vNormal		= vecDir;
							data3.m_flMagnitude	= flDamage;
							GaussEffect( "HL1GaussWallPunchExit", data3 );

							// exit blast damage
							float flDamageRadius;

							if ( g_pGameRules->IsMultiplayer() )
							{
								flDamageRadius = flDamage * 1.75;  // Old code == 2.5
							}
							else
							{
								flDamageRadius = flDamage * 2.5;
							}

#ifndef CLIENT_DLL
							RadiusDamage( CTakeDamageInfo( this, pPlayer, flDamage, DMG_BLAST ), exit_tr.endpos + vecDir * 8, flDamageRadius, CLASS_NONE, NULL );
#endif

#ifndef CLIENT_DLL
							CSoundEnt::InsertSound( SOUND_COMBAT, GetAbsOrigin(), 1024, 3.0 );
#endif

							vecSrc = exit_tr.endpos + vecDir;
						}
					}
					else
					{
						flDamage = 0;
					}
				}
				else
				{
					if ( m_bPrimaryFire )
					{
						// slug doesn't punch through ever with primary
						// fire, so leave a little glowy bit and make some balls
						CEffectData	data5;
						data5.m_vOrigin		= tr.endpos;
						data5.m_vNormal		= tr.plane.normal;
						GaussEffect( "HL1GaussWallImpact2", data5 );
#ifndef CLIENT_DLL
						CSoundEnt::InsertSound( SOUND_COMBAT, GetAbsOrigin(), 600, 0.5 );
#endif
					}

					flDamage = 0;
				}
			}
		}
		else
		{
			vecSrc = tr.endpos + vecDir;
			pIgnore = pEntity;
		}
	}

	pPlayer->ViewPunch( QAngle( -2, 0, 0 ) );
	SendWeaponAnim( ACT_VM_SECONDARYATTACK );	// Half-Life uses this one for both

#ifndef CLIENT_DLL
	CPASAttenuationFilter filter( this );

	CSoundParameters params;
	if ( GetParametersForSound( "Weapon_Gauss.Fire", params, NULL ) )
	{
		EmitSound_t ep( params );
		ep.m_flVolume = 0.5 + flDamage * (1.0 / 400.0);
		EmitSound( filter, entindex(), ep );
	}
#endif
}

void CWeaponGauss::WeaponIdle( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	// play aftershock static discharge
	if ( m_flPlayAftershock && m_flPlayAftershock < gpGlobals->curtime )
	{
#ifndef CLIENT_DLL
		CPASAttenuationFilter filter( this );
		EmitSound( filter, entindex(), "Weapon_Gauss.StaticDischarge" );
#endif
		m_flPlayAftershock = 0.0;
	}

	if ( !HasWeaponIdleTimeElapsed() )
		return;

	if ( m_nAttackState != 0 )
	{
		StartFire();
		m_nAttackState = 0;
		SetWeaponIdleTime( gpGlobals->curtime + 2.0 );
	}
	else
	{
		float flRand = SharedRandomFloat( "gauss2", 0, 1 );
		if ( flRand <= 0.75 )
		{
			SendWeaponSequence( flRand <= 0.5 ? "idle" : "idle2" );
			SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "gauss3", 10, 15 ) );
		}
		else
		{
			SendWeaponSequence( "fidget" );
			SetWeaponIdleTime( gpGlobals->curtime + 3 );
		}
	}
}

void CWeaponGauss::AddViewKick( void )
{
}

bool CWeaponGauss::Deploy( void )
{
	if ( DefaultDeploy( (char*)GetViewModel(), (char*)GetWorldModel(), ACT_VM_DRAW, (char*)GetAnimPrefix() ) )
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( pPlayer == NULL ) return false;

		m_flPlayAftershock = 0.0;

		return true;
	}
	else
	{
		return false;
	}
}

bool CWeaponGauss::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	StopSpinSound();
	m_nAttackState = 0;

	return BaseClass::Holster( pSwitchingTo );
}

void CWeaponGauss::StopSpinSound( void )
{
#ifndef CLIENT_DLL
	if ( m_sndCharge != NULL )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( m_sndCharge );
		m_sndCharge = NULL;
	}
#endif
}
