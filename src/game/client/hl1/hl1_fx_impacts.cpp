//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//
#include "cbase.h"
#include "fx_impact.h"
#include "decals.h"
#include "IEffects.h"
#include "engine/IEngineSound.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Purpose: Half the shots that hit a computer make it spark
//-----------------------------------------------------------------------------
static void ComputerImpact( const Vector &vecOrigin, const trace_t &tr )
{
	if ( random->RandomInt( 0, 1 ) )
		return;

	Vector vecSpark = vecOrigin + tr.plane.normal;
	g_pEffects->Sparks( vecSpark );

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_WORLD, "HL1.Spark", &vecSpark );
}

void ImpactCallback( const CEffectData &data )
{
	trace_t tr;
	Vector vecOrigin, vecStart, vecShotDir;
	int iMaterial, iDamageType, iHitbox;
	short nSurfaceProp;
	C_BaseEntity *pEntity = ParseImpactData( data, &vecOrigin, &vecStart, &vecShotDir, nSurfaceProp, iMaterial, iDamageType, iHitbox );

	if ( !pEntity )
		return;

	// If we hit, perform our custom effects and play the sound
	if ( Impact( vecOrigin, vecStart, iMaterial, iDamageType, iHitbox, pEntity, tr ) )
	{
		if ( iMaterial != CHAR_TEX_COMPUTER )
		{
			// Check for custom effects based on the Decal index
			PerformCustomEffects( vecOrigin, tr, vecShotDir, iMaterial, 1.0 );
		}
		else if ( iDamageType != DMG_CLUB )		// the crowbar sparks computers itself
		{
			ComputerImpact( vecOrigin, tr );
		}
	}

	// the crowbar plays HL1's own material sounds
	if ( iDamageType != DMG_CLUB )
	{
		PlayImpactSound( pEntity, tr, vecOrigin, nSurfaceProp );
	}
}

DECLARE_CLIENT_EFFECT( "Impact", ImpactCallback );
