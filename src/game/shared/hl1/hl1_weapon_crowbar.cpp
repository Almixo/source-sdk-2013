//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_basecombatweapon_shared.h"
#include "in_buttons.h"
#include "decals.h"
#ifndef CLIENT_DLL
#include "IEffects.h"
#include "soundent.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar sk_plr_dmg_crowbar;

// The sounds HL1 plays for the material under a strike, with its volumes.
// flStrike is how loud the crowbar itself is over it.
struct CrowbarMaterial_t
{
	char		chType;
	float		flVolume;
	float		flStrike;
	const char	*pszSound;		// soundscript entry
};

static const CrowbarMaterial_t g_CrowbarMaterials[] =
{
	// the first entry is also used for anything not listed
	{ CHAR_TEX_CONCRETE, 0.9f, 0.6f, "HL1.Concrete" },
	{ CHAR_TEX_METAL,    0.9f, 0.3f, "HL1.Metal" },
	{ CHAR_TEX_DIRT,     0.9f, 0.1f, "HL1.Dirt" },
	{ CHAR_TEX_SAND,     0.9f, 0.1f, "HL1.Dirt" },
	{ CHAR_TEX_FOLIAGE,  0.9f, 0.1f, "HL1.Dirt" },
	{ CHAR_TEX_VENT,     0.5f, 0.3f, "HL1.Vent" },
	{ CHAR_TEX_GRATE,    0.9f, 0.5f, "HL1.Grate" },
	{ CHAR_TEX_TILE,     0.8f, 0.2f, "HL1.Tile" },
	{ CHAR_TEX_SLOSH,    0.9f, 0.0f, "HL1.Slosh" },
	{ CHAR_TEX_WOOD,     0.9f, 0.2f, "HL1.Wood" },
	{ CHAR_TEX_GLASS,    0.8f, 0.2f, "HL1.Glass_Computer" },
	{ CHAR_TEX_COMPUTER, 0.8f, 0.2f, "HL1.Glass_Computer" },
};

#define	CROWBAR_RANGE		32.0f
#define	CROWBAR_REFIRE_MISS	0.5f
#define	CROWBAR_REFIRE_HIT	0.25f

#ifdef CLIENT_DLL
#define CWeaponCrowbar C_WeaponCrowbar
#endif

class CWeaponCrowbar : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CWeaponCrowbar, CBaseHL1CombatWeapon );
public:

	CWeaponCrowbar();

	void			Precache( void );
	virtual void	ItemPostFrame( void );
	void			PrimaryAttack( void );
	bool			Deploy( void );

	trace_t		m_traceHit;
	Activity	m_nHitActivity;
	float		m_flFullDamageTime;	// single player: swings before this do half damage
	CNetworkVar( float, m_flSwingAgainTime );	// when a missed swing looks again

private:
	virtual void		Swing( bool bFirst );
	virtual	void		Hit( void );
#ifndef CLIENT_DLL
	void				PlayWorldHitSounds( CBaseEntity *pHitEntity );
#endif
	virtual	void		ImpactEffect( void );
	virtual Activity	ChooseIntersectionPointAndActivity( trace_t &hitTrace, const Vector &mins, const Vector &maxs, CBasePlayer *pOwner );

public:
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif
};

LINK_ENTITY_TO_CLASS( weapon_crowbar, CWeaponCrowbar );
PRECACHE_WEAPON_REGISTER( weapon_crowbar );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponCrowbar, DT_WeaponCrowbar )

BEGIN_NETWORK_TABLE( CWeaponCrowbar, DT_WeaponCrowbar )
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_flSwingAgainTime ) ),
#else
	SendPropFloat( SENDINFO( m_flSwingAgainTime ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponCrowbar )
	DEFINE_PRED_FIELD_TOL( m_flSwingAgainTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponCrowbar )
	DEFINE_FIELD( m_flFullDamageTime, FIELD_TIME ),
	DEFINE_FIELD( m_flSwingAgainTime, FIELD_TIME ),

	// Function Pointers
	DEFINE_FUNCTION( Hit ),

END_DATADESC()
#endif

#ifndef CLIENT_DLL
// func_breakable spawnflag Half-Life has and Source dropped
#define SF_BREAK_CROWBAR	0x0100
#endif

// GoldSrc's head_hull, which is the size of a ducking player
static const Vector g_bludgeonMins( -16, -16, -18 );
static const Vector g_bludgeonMaxs( 16, 16, 18 );

CWeaponCrowbar::CWeaponCrowbar()
{
	m_bFiresUnderwater = true;
	m_flFullDamageTime = 0.0f;
	m_flSwingAgainTime = 0.0f;
}

void CWeaponCrowbar::Precache( void )
{
	BaseClass::Precache();

#ifndef CLIENT_DLL
	for ( int i = 0; i < ARRAYSIZE( g_CrowbarMaterials ); i++ )
	{
		PrecacheScriptSound( g_CrowbarMaterials[i].pszSound );
	}
	PrecacheScriptSound( "HL1.Spark" );
#endif
}

void CWeaponCrowbar::ItemPostFrame( void )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );

	if ( pOwner == NULL )
		return;

	// as in Half-Life, a swing that missed looks again a moment later
	if ( m_flSwingAgainTime && m_flSwingAgainTime <= gpGlobals->curtime )
	{
		m_flSwingAgainTime = 0.0f;
		Swing( false );
	}

	if ( ( pOwner->m_nButtons & IN_ATTACK ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) )
	{
		PrimaryAttack();
	}
	else
	{
		WeaponIdle();
	}
}

void CWeaponCrowbar::PrimaryAttack()
{
	Swing( true );
}

// Forget any swing left over from before the crowbar was put away
bool CWeaponCrowbar::Deploy( void )
{
	m_flSwingAgainTime = 0.0f;
	return BaseClass::Deploy();
}

void CWeaponCrowbar::Hit( void )
{
#ifndef CLIENT_DLL
	CHL1LagCompensation lagComp( ToBasePlayer( GetOwner() ) );
#endif

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer == NULL ) return;

	CBaseEntity *pHitEntity = m_traceHit.m_pEnt;

	if ( pHitEntity != NULL )
	{
		Vector hitDirection;
		pPlayer->EyeVectors( &hitDirection, NULL, NULL );
		VectorNormalize( hitDirection );

		ClearMultiDamage();
		float flDamage = sk_plr_dmg_crowbar.GetFloat();
		if ( !g_pGameRules->IsMultiplayer() && gpGlobals->curtime < m_flFullDamageTime )
		{
			flDamage *= 0.5f;
		}

		float flHitDamage = flDamage;
#ifndef CLIENT_DLL
		// Half-Life's crates with this flag give way to a single hit
		if ( pHitEntity->HasSpawnFlags( SF_BREAK_CROWBAR ) &&
			( FClassnameIs( pHitEntity, "func_breakable" ) || FClassnameIs( pHitEntity, "func_pushable" ) ) )
		{
			flHitDamage = Max( flDamage, (float)pHitEntity->GetHealth() );
		}
#endif

		CTakeDamageInfo info( GetOwner(), GetOwner(), flHitDamage, DMG_CLUB );
		CalculateMeleeDamageForce( &info, hitDirection, m_traceHit.endpos );
		if ( HL1_IsFirstTimePredicted() )
			pHitEntity->DispatchTraceAttack( info, hitDirection, &m_traceHit );
		ApplyMultiDamage();

		// Now hit all triggers along the ray that...
#ifndef CLIENT_DLL
		TraceAttackToTriggers( CTakeDamageInfo( GetOwner(), GetOwner(), flDamage, DMG_CLUB ), m_traceHit.startpos, m_traceHit.endpos, hitDirection );
#endif
	}

	// as in the original, hit sounds and marks come from the server only, so the
	// shooter never hears a hit that did not happen
#ifndef CLIENT_DLL
	if ( pHitEntity != NULL )
	{
		CDisablePredictionFiltering disablePrediction;

		if ( pHitEntity->Classify() != CLASS_NONE && pHitEntity->Classify() != CLASS_MACHINE )
		{
			// thwack. Flesh is much quieter to the AI than a wall
			WeaponSound( MELEE_HIT );
			MakeWeaponNoise( pHitEntity->IsAlive() ? 51 : 128 );
		}
		else
		{
			// the material under the strike, then the crowbar over it
			PlayWorldHitSounds( pHitEntity );
			MakeWeaponNoise( 512 );
			ImpactEffect();
		}
	}
#endif
}

#ifndef CLIENT_DLL
void CWeaponCrowbar::PlayWorldHitSounds( CBaseEntity *pHitEntity )
{
	surfacedata_t *pSurface = physprops->GetSurfaceData( m_traceHit.surface.surfaceProps );
	const CrowbarMaterial_t *pMaterial = &g_CrowbarMaterials[0];
	for ( int i = 1; pSurface && i < ARRAYSIZE( g_CrowbarMaterials ); i++ )
	{
		if ( g_CrowbarMaterials[i].chType == pSurface->game.material )
		{
			pMaterial = &g_CrowbarMaterials[i];
			break;
		}
	}

	float flVolume = pMaterial->flVolume;
	float flStrike = pMaterial->flStrike;

	// a breakable plays its own damage sound as well
	if ( FClassnameIs( pHitEntity, "func_breakable" ) )
	{
		flVolume /= 1.5f;
		flStrike /= 2.0f;
	}

	// the original has no material sounds in multiplayer, just a loud strike
	if ( g_pGameRules->IsMultiplayer() )
	{
		flStrike = 1.0f;
	}
	else
	{
		CPASAttenuationFilter filter( m_traceHit.endpos, SNDLVL_NORM );

		CSoundParameters surface;
		if ( GetParametersForSound( pMaterial->pszSound, surface, NULL ) )
		{
			EmitSound_t ep( surface );
			ep.m_nChannel = CHAN_STATIC;
			ep.m_flVolume = flVolume;
			ep.m_nPitch = random->RandomInt( 96, 111 );
			ep.m_pOrigin = &m_traceHit.endpos;
			EmitSound( filter, 0, ep );
		}

		if ( pMaterial->chType == CHAR_TEX_COMPUTER && random->RandomInt( 0, 1 ) )
		{
			g_pEffects->Sparks( m_traceHit.endpos );
			EmitSound( filter, 0, "HL1.Spark", &m_traceHit.endpos );
		}
	}

	// the strike itself, from the soundscript, at the material's volume
	CSoundParameters params;
	const char *pszStrike = GetShootSound( MELEE_HIT_WORLD );
	CBaseEntity *pOwner = GetOwner();
	if ( flStrike > 0.0f && pOwner && pszStrike && pszStrike[0] && GetParametersForSound( pszStrike, params, NULL ) )
	{
		EmitSound_t ep( params );
		ep.m_flVolume = flStrike;
		CPASAttenuationFilter filter( pOwner, params.soundlevel );
		EmitSound( filter, pOwner->entindex(), ep );
	}
}
#endif

Activity CWeaponCrowbar::ChooseIntersectionPointAndActivity( trace_t &hitTrace, const Vector &mins, const Vector &maxs, CBasePlayer *pOwner )
{
	int			i, j, k;
	float		distance;
	const float *minmaxs[2] = { mins.Base(), maxs.Base() };
	trace_t		tmpTrace;
	Vector		vecHullEnd = hitTrace.endpos;
	Vector		vecEnd;

	distance = 1e6f;
	Vector vecSrc = hitTrace.startpos;

	vecHullEnd = vecSrc + ( ( vecHullEnd - vecSrc ) * 2 );
	UTIL_TraceLine( vecSrc, vecHullEnd, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &tmpTrace );
	if ( tmpTrace.fraction == 1.0 )
	{
		for ( i = 0; i < 2; i++ )
		{
			for ( j = 0; j < 2; j++ )
			{
				for ( k = 0; k < 2; k++ )
				{
					vecEnd.x = vecHullEnd.x + minmaxs[i][0];
					vecEnd.y = vecHullEnd.y + minmaxs[j][1];
					vecEnd.z = vecHullEnd.z + minmaxs[k][2];

					UTIL_TraceLine( vecSrc, vecEnd, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &tmpTrace );
					if ( tmpTrace.fraction < 1.0 )
					{
						float thisDistance = ( tmpTrace.endpos - vecSrc ).Length();
						if ( thisDistance < distance )
						{
							hitTrace = tmpTrace;
							distance = thisDistance;
						}
					}
				}
			}
		}
	}
	else
	{
		hitTrace = tmpTrace;
	}

	return ACT_VM_HITCENTER;
}

void CWeaponCrowbar::ImpactEffect( void )
{
	// FIXME: need new decals
	UTIL_ImpactTrace( &m_traceHit, DMG_CLUB );
}

void CWeaponCrowbar::Swing( bool bFirst )
{
#ifndef CLIENT_DLL
	CHL1LagCompensation lagComp( ToBasePlayer( GetOwner() ) );
#endif

	// Try a ray
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner == NULL ) return;

	Vector swingStart = pOwner->Weapon_ShootPosition();
	Vector forward;

	pOwner->EyeVectors( &forward, NULL, NULL );

	Vector swingEnd = swingStart + forward * CROWBAR_RANGE;

	// against hitboxes, so that a swing at the head counts as one
	UTIL_TraceLine( swingStart, swingEnd, MASK_SHOT, pOwner, COLLISION_GROUP_NONE, &m_traceHit );
	m_nHitActivity = ACT_VM_HITCENTER;

	// a near miss still counts if a box swept over the same reach touches something
	if ( m_traceHit.fraction == 1.0 )
	{
		UTIL_TraceHull( swingStart, swingEnd, g_bludgeonMins, g_bludgeonMaxs, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &m_traceHit );
		if ( m_traceHit.fraction < 1.0 )
		{
			// for walls, find the point on the surface: the box can stop short of it
			if ( !m_traceHit.m_pEnt || m_traceHit.m_pEnt->IsBSPModel() )
			{
				m_nHitActivity = ChooseIntersectionPointAndActivity( m_traceHit, g_bludgeonMins, g_bludgeonMaxs, pOwner );
			}
		}
	}

	// -------------------------
	//	Miss
	// -------------------------
	if ( m_traceHit.fraction == 1.0f )
	{
		// the second look only counts if it finds something
		if ( !bFirst )
			return;

		m_flSwingAgainTime = gpGlobals->curtime + 0.1f;

		m_nHitActivity = ACT_VM_MISSCENTER;

		WeaponSound( SINGLE );

		m_flNextPrimaryAttack = gpGlobals->curtime + CROWBAR_REFIRE_MISS;
	}
	else
	{
		Hit();

		m_flNextPrimaryAttack = gpGlobals->curtime + CROWBAR_REFIRE_HIT;
	}

	m_flFullDamageTime = m_flNextPrimaryAttack + 1.0f;

	SendWeaponAnim( m_nHitActivity );
	pOwner->SetAnimation( PLAYER_ATTACK1 );
}