//========= Copyright © 1996-2003, Valve Corporation, All rights reserved. ============
//
// Purpose: Game-specific impact effect hooks
//
//=============================================================================
#include "cbase.h"
#include "fx_impact.h"
#include "c_baseplayer.h"
#include "hl1/hl1_helmet.h"


//-----------------------------------------------------------------------------
// Purpose: Handle weapon impacts
//-----------------------------------------------------------------------------
void ImpactCallback( const CEffectData &data )
{
	trace_t tr;
	Vector vecOrigin, vecStart, vecShotDir;
	int iMaterial, iDamageType, iHitbox;
	short nSurfaceProp;
	C_BaseEntity *pEntity = ParseImpactData( data, &vecOrigin, &vecStart, &vecShotDir, nSurfaceProp, iMaterial, iDamageType, iHitbox );

	if ( !pEntity )
		return;

	// helmets don't take blood decals or flesh impact effects
	C_BaseAnimating *pAnimating = pEntity->GetBaseAnimating();
	if ( pAnimating && pEntity->IsNPC() )
	{
		CStudioHdr *pStudioHdr = pAnimating->GetModelPtr();
		if ( pStudioHdr )
		{
			// iHitbox came over the network, so check it against the model
			int nSet = pAnimating->GetHitboxSet();
			if ( nSet >= 0 && nSet < pStudioHdr->numhitboxsets() && iHitbox >= 0 && iHitbox < pStudioHdr->iHitboxCount( nSet ) )
			{
				if ( HL1_IsHelmetHit( pEntity, pStudioHdr->pHitbox( iHitbox, nSet )->group ) )
					return;
			}
		}
	}

	// If we hit, perform our custom effects and play the sound
	if ( Impact( vecOrigin, vecStart, iMaterial, iDamageType, iHitbox, pEntity, tr ) )
	{
		// Check for custom effects based on the Decal index
		PerformCustomEffects( vecOrigin, tr, vecShotDir, iMaterial, 1.0 );

		// the crowbar plays its own hit sounds
		if ( iDamageType & DMG_CLUB )
			return;

		PlayImpactSound( pEntity, tr, vecOrigin, nSurfaceProp );
	}
}

DECLARE_CLIENT_EFFECT( "Impact", ImpactCallback );
