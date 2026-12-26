//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:		Crowbar - an old favorite
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "hl1mp_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#else
#include "soundent.h"
#endif

#include "in_buttons.h"

#include "decals.h"
#include "IEffects.h"

extern ConVar sk_plr_dmg_crowbar;

#define	CROWBAR_RANGE		64.0f
#define	CROWBAR_REFIRE_MISS	0.5f
#define	CROWBAR_REFIRE_HIT	0.25f


#ifdef CLIENT_DLL
#define CWeaponCrowbar C_WeaponCrowbar
#endif

//-----------------------------------------------------------------------------
// CWeaponCrowbar
//-----------------------------------------------------------------------------

class CWeaponCrowbar : public CBaseHL1MPCombatWeapon
{
	DECLARE_CLASS(CWeaponCrowbar, CBaseHL1MPCombatWeapon);
public:
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CWeaponCrowbar();

	void			Precache(void);
	virtual void	ItemPostFrame(void);
	void			PrimaryAttack(void);
	bool			Deploy(void);

public:
	trace_t		m_traceHit;
	Activity	m_nHitActivity;
	float		m_flFullDamageTime;	// single player: swings before this do half damage
	CNetworkVar( float, m_flSwingAgainTime );	// when a missed swing looks again

private:
	virtual void		Swing(bool bFirst);
	virtual	void		Hit(void);
	virtual	void		ImpactEffect(void);
	virtual Activity	ChooseIntersectionPointAndActivity(trace_t& hitTrace, const Vector& mins, const Vector& maxs, CBasePlayer* pOwner);

public:

};

IMPLEMENT_NETWORKCLASS_ALIASED(WeaponCrowbar, DT_WeaponCrowbar);

BEGIN_NETWORK_TABLE(CWeaponCrowbar, DT_WeaponCrowbar)
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_flSwingAgainTime ) ),
#else
	SendPropFloat( SENDINFO( m_flSwingAgainTime ) ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA(CWeaponCrowbar)
#ifdef CLIENT_DLL
	DEFINE_PRED_FIELD( m_flSwingAgainTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
#endif
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS(weapon_crowbar, CWeaponCrowbar);
PRECACHE_WEAPON_REGISTER(weapon_crowbar);

#ifndef CLIENT_DLL
BEGIN_DATADESC(CWeaponCrowbar)

// DEFINE_FIELD( m_trLineHit, trace_t ),
// DEFINE_FIELD( m_trHullHit, trace_t ),
// DEFINE_FIELD( m_nHitActivity, FIELD_INTEGER ),
// DEFINE_FIELD( m_traceHit, trace_t ),

// Class CWeaponCrowbar:
// DEFINE_FIELD( m_nHitActivity, FIELD_INTEGER ),

// Function Pointers
DEFINE_FUNCTION(Hit),

END_DATADESC()
#endif

#define BLUDGEON_HULL_DIM		16

static const Vector g_bludgeonMins(-BLUDGEON_HULL_DIM, -BLUDGEON_HULL_DIM, -BLUDGEON_HULL_DIM);
static const Vector g_bludgeonMaxs(BLUDGEON_HULL_DIM, BLUDGEON_HULL_DIM, BLUDGEON_HULL_DIM);

#ifndef CLIENT_DLL
// UTIL_EmitAmbientSound wants a wave, so look the script up first
static void EmitCrowbarSound( const Vector &vecOrigin, const char *pszScriptName, float flVolume, int iPitch )
{
	CSoundParameters params;
	if ( flVolume > 0.0f && CBaseEntity::GetParametersForSound( pszScriptName, params, nullptr ) )
	{
		UTIL_EmitAmbientSound( 0, vecOrigin, params.soundname, flVolume, params.soundlevel, 0, iPitch );
	}
}

void HandleSound( trace_t *ptr )
{
	// hit the world, try to play sound based on texture material type

	char chTextureType;
	char *strTextureSound = "";
	float fvol;
	float fvolbar;

	CBaseEntity *pEntity = ptr->m_pEnt;

	chTextureType = 0;

	if ( pEntity && pEntity->Classify() != CLASS_NONE && pEntity->Classify() != CLASS_MACHINE )
		// hit body
		chTextureType = CHAR_TEX_FLESH;
	else
		chTextureType = TEXTURETYPE_Find( ptr );

	switch ( chTextureType )
	{
	default:
	case CHAR_TEX_CONCRETE:
		fvol = 0.9;
		fvolbar = 0.6;
		strTextureSound = "HL1.Concrete";
		break;
	case CHAR_TEX_METAL:
		fvol = 0.9;
		fvolbar = 0.3;
		strTextureSound = "HL1.Metal";
		break;
	case CHAR_TEX_DIRT:
		fvol = 0.9;
		fvolbar = 0.1;
		strTextureSound = "HL1.Dirt";
		break;
	case CHAR_TEX_VENT:
		fvol = 0.5;
		fvolbar = 0.3;
		strTextureSound = "HL1.Vent";
		break;
	case CHAR_TEX_GRATE:
		fvol = 0.9;
		fvolbar = 0.5;
		strTextureSound = "HL1.Grate";
		break;
	case CHAR_TEX_TILE:
		fvol = 0.8;
		fvolbar = 0.2;
		strTextureSound = "HL1.Tile";
		break;
	case CHAR_TEX_SLOSH:
		fvol = 0.9;
		fvolbar = 0.0;
		strTextureSound = "HL1.Slosh";
		break;
	case CHAR_TEX_WOOD:
		fvol = 0.9;
		fvolbar = 0.2;
		strTextureSound = "HL1.Wood";
		break;
	case CHAR_TEX_GLASS:
	case CHAR_TEX_COMPUTER:
		fvol = 0.8;
		fvolbar = 0.2;
		strTextureSound = "HL1.Glass_Computer";
		break;
	case CHAR_TEX_FLESH:
		fvol = 1.0;
		fvolbar = 0.0;
		strTextureSound = "Weapon_Crowbar.Melee_Hit";
		break;
	}

	// deathmatch has no surface sounds: bodies still thwack, anything else
	// only gets the crowbar, at full volume
	if ( !g_pGameRules->PlayTextureSounds() && chTextureType != CHAR_TEX_FLESH )
	{
		EmitCrowbarSound( ptr->endpos, "Weapon_Crowbar.Melee_HitWorld", 1.0f, 98 + RandomInt( 0, 3 ) );
		return;
	}

	// did we hit a breakable?

	if ( pEntity && FClassnameIs( pEntity, "func_breakable" ) )
	{
		// drop volumes, the object will already play a damaged sound
		fvol /= 1.5;
		fvolbar /= 2.0;
	}
	else if ( chTextureType == CHAR_TEX_COMPUTER )
	{
		// play random spark if computer

		if ( ptr->fraction != 1.0 && RandomInt( 0, 1 ) )
		{
			g_pEffects->Sparks( ptr->endpos );
			EmitCrowbarSound( ptr->endpos, "HL1.Spark", RandomFloat( 0.7f, 1.0f ), PITCH_NORM );
		}
	}

	// play the surface sound
	EmitCrowbarSound( ptr->endpos, strTextureSound, fvol, 96 + RandomInt( 0, 15 ) );

	// play the crowbar sound
	EmitCrowbarSound( ptr->endpos, "Weapon_Crowbar.Melee_HitWorld", fvolbar, 98 + RandomInt( 0, 3 ) );
}
#endif

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CWeaponCrowbar::CWeaponCrowbar()
{
	m_bFiresUnderwater = true;
	m_flFullDamageTime = 0.0f;
	m_flSwingAgainTime = 0.0f;
}

//-----------------------------------------------------------------------------
// Purpose: Precache the weapon
//-----------------------------------------------------------------------------
void CWeaponCrowbar::Precache(void)
{
	//Call base class first
	BaseClass::Precache();

	//crowbar
	CBaseEntity::PrecacheScriptSound( "HL1.Concrete" );
	CBaseEntity::PrecacheScriptSound( "HL1.Metal" );
	CBaseEntity::PrecacheScriptSound( "HL1.Dirt" );
	CBaseEntity::PrecacheScriptSound( "HL1.Vent" );
	CBaseEntity::PrecacheScriptSound( "HL1.Grate" );
	CBaseEntity::PrecacheScriptSound( "HL1.Tile" );
	CBaseEntity::PrecacheScriptSound( "HL1.Slosh" );
	CBaseEntity::PrecacheScriptSound( "HL1.Wood" );
	CBaseEntity::PrecacheScriptSound( "HL1.Glass_Computer" );
	CBaseEntity::CBaseEntity::PrecacheScriptSound( "HL1.Spark" );
}

//------------------------------------------------------------------------------
// Purpose : Update weapon
//------------------------------------------------------------------------------
void CWeaponCrowbar::ItemPostFrame(void)
{
	CBasePlayer* pOwner = ToBasePlayer(GetOwner());

	if (!pOwner)
		return;

	// as in Half-Life, a swing that missed looks again a moment later
	if ( m_flSwingAgainTime && m_flSwingAgainTime <= gpGlobals->curtime )
	{
		m_flSwingAgainTime = 0.0f;
		Swing( false );
	}

	if ((pOwner->m_nButtons & IN_ATTACK) && (m_flNextPrimaryAttack <= gpGlobals->curtime))
	{
		PrimaryAttack();
	}
	else
	{
		WeaponIdle();
		return;
	}
}

//------------------------------------------------------------------------------
// Purpose :
// Input   :
// Output  :
//------------------------------------------------------------------------------
void CWeaponCrowbar::PrimaryAttack()
{
	Swing( true );
}

//------------------------------------------------------------------------------
// Purpose: Forget any swing left over from before the crowbar was put away
//------------------------------------------------------------------------------
bool CWeaponCrowbar::Deploy(void)
{
	m_flSwingAgainTime = 0.0f;
	return BaseClass::Deploy();
}


//------------------------------------------------------------------------------
// Purpose: Implement impact function
//------------------------------------------------------------------------------
void CWeaponCrowbar::Hit(void)
{
	//Make sound for the AI
#ifndef CLIENT_DLL

	CBasePlayer* pPlayer = ToBasePlayer(GetOwner());

	CSoundEnt::InsertSound(SOUND_BULLET_IMPACT, m_traceHit.endpos, 400, 0.2f, pPlayer);

	CBaseEntity* pHitEntity = m_traceHit.m_pEnt;

	//Apply damage to a hit target
	if (pHitEntity)
	{
		Vector hitDirection;
		pPlayer->EyeVectors(&hitDirection, nullptr, nullptr);
		VectorNormalize(hitDirection);

		// In single player only the first swing of a series does full damage
		float flDamage = sk_plr_dmg_crowbar.GetFloat();
		if ( !g_pGameRules->IsMultiplayer() && gpGlobals->curtime < m_flFullDamageTime )
		{
			flDamage *= 0.5f;
		}

		ClearMultiDamage();
		CTakeDamageInfo info(GetOwner(), GetOwner(), flDamage, DMG_CLUB);
		CalculateMeleeDamageForce(&info, hitDirection, m_traceHit.endpos);
		pHitEntity->DispatchTraceAttack(info, hitDirection, &m_traceHit);
		ApplyMultiDamage();

		// Now hit all triggers along the ray that... 
		TraceAttackToTriggers(CTakeDamageInfo(GetOwner(), GetOwner(), flDamage, DMG_CLUB), m_traceHit.startpos, m_traceHit.endpos, hitDirection);

		////Play an impact sound	
		//if (pHitEntity->Classify() != CLASS_NONE && pHitEntity->Classify() != CLASS_MACHINE)
		//{
		//	WeaponSound(MELEE_HIT);
		//}
		///*else if (pHitEntity->IsWorld())
		//	WeaponSound(MELEE_HIT_WORLD);*/

		/*if (pHitEntity->Classify() != CLASS_NONE && pHitEntity->Classify() != CLASS_MACHINE)
		{
			WeaponSound(MELEE_HIT);
		}
		else
		{
			CPASAttenuationFilter filter( pPlayer, ATTN_NORM );
			
		}*/
			
		HandleSound( &m_traceHit );

	}
#endif

	//Apply an impact effect
	ImpactEffect();
	//UTIL_DecalTrace( &m_traceHit, "Impact.Concrete");
}

Activity CWeaponCrowbar::ChooseIntersectionPointAndActivity(trace_t& hitTrace, const Vector& mins, const Vector& maxs, CBasePlayer* pOwner)
{
	int			i, j, k;
	float		distance;
	const float* minmaxs[2] = { mins.Base(), maxs.Base() };
	trace_t		tmpTrace;
	Vector		vecHullEnd = hitTrace.endpos;
	Vector		vecEnd;

	distance = 1e6f;
	Vector vecSrc = hitTrace.startpos;

	vecHullEnd = vecSrc + ((vecHullEnd - vecSrc) * 2);
	UTIL_TraceLine(vecSrc, vecHullEnd, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &tmpTrace);
	if (tmpTrace.fraction == 1.0)
	{
		for (i = 0; i < 2; i++)
		{
			for (j = 0; j < 2; j++)
			{
				for (k = 0; k < 2; k++)
				{
					vecEnd.x = vecHullEnd.x + minmaxs[i][0];
					vecEnd.y = vecHullEnd.y + minmaxs[j][1];
					vecEnd.z = vecHullEnd.z + minmaxs[k][2];

					UTIL_TraceLine(vecSrc, vecEnd, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &tmpTrace);
					if (tmpTrace.fraction < 1.0)
					{
						float thisDistance = (tmpTrace.endpos - vecSrc).Length();
						if (thisDistance < distance)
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


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CWeaponCrowbar::ImpactEffect(void)
{
	//FIXME: need new decals
	/*UTIL_ImpactTrace(&m_traceHit, DMG_CLUB);
	DecalTrace( &m_traceHit, DMG_CLUB );*/

	//DecalTrace( &m_traceHit, "bigshot" );
	UTIL_ImpactTrace( &m_traceHit, DMG_CLUB );
}

//------------------------------------------------------------------------------
// Purpose : Starts the swing of the weapon and determines the animation
//------------------------------------------------------------------------------
void CWeaponCrowbar::Swing(bool bFirst)
{
	// Try a ray
	CBasePlayer* pOwner = ToBasePlayer(GetOwner());
	if (!pOwner)
		return;

	CHL1LagCompensation lagComp( pOwner );

	Vector swingStart = pOwner->Weapon_ShootPosition();
	Vector forward;

	pOwner->EyeVectors(&forward, nullptr, nullptr);

	Vector swingEnd = swingStart + forward * CROWBAR_RANGE;

	UTIL_TraceLine(swingStart, swingEnd, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &m_traceHit);
	m_nHitActivity = ACT_VM_HITCENTER;

	if (m_traceHit.fraction == 1.0)
	{
		float bludgeonHullRadius = 1.732f * BLUDGEON_HULL_DIM;  // hull is +/- 16, so use cuberoot of 2 to determine how big the hull is from center to the corner point

		// Back off by hull "radius"
		swingEnd -= forward * bludgeonHullRadius;

		UTIL_TraceHull(swingStart, swingEnd, g_bludgeonMins, g_bludgeonMaxs, MASK_SHOT_HULL, pOwner, COLLISION_GROUP_NONE, &m_traceHit);
		if (m_traceHit.fraction < 1.0)
		{
			m_nHitActivity = ChooseIntersectionPointAndActivity(m_traceHit, g_bludgeonMins, g_bludgeonMaxs, pOwner);
		}
	}


	// -------------------------
	//	Miss
	// -------------------------
	if (m_traceHit.fraction == 1.0f)
	{
		// the second look only counts if it finds something
		if ( !bFirst )
			return;

		m_flSwingAgainTime = gpGlobals->curtime + 0.1f;

		m_nHitActivity = ACT_VM_MISSCENTER;

		//Play swing sound
		WeaponSound(SINGLE);

		//Setup our next attack times
		m_flNextPrimaryAttack = gpGlobals->curtime + CROWBAR_REFIRE_MISS;
	}
	else
	{
		Hit();

		//Setup our next attack times
		m_flNextPrimaryAttack = gpGlobals->curtime + CROWBAR_REFIRE_HIT;
	}

	m_flFullDamageTime = m_flNextPrimaryAttack + 1.0f;

	//Send the anim
	SendWeaponAnim(m_nHitActivity);
	pOwner->SetAnimation(PLAYER_ATTACK1);
}
