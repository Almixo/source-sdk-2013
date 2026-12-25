//========= HL1 helmets =====================================================
// Purpose: which hits land on a Barney's or grunt's helmet. Shared so the
//			client can leave out blood for them too.
//===========================================================================
#ifndef HL1_HELMET_H
#define HL1_HELMET_H
#ifdef _WIN32
#pragma once
#endif

#define HL1_HELMET_ABSORB			20		// damage a helmet soaks up

#define HL1_HITGROUP_BARNEY_HELMET	10
#define HL1_HITGROUP_HGRUNT_HELMET	11

inline bool HL1_IsHelmetHit( CBaseEntity *pEntity, int iHitgroup )
{
	if ( !pEntity || !pEntity->IsNPC() || !pEntity->GetBaseAnimating() )
		return false;

	const char *pszModel = STRING( pEntity->GetModelName() );
#ifdef CLIENT_DLL
	pszModel = modelinfo->GetModelName( pEntity->GetModel() );
#endif

	if ( iHitgroup == HL1_HITGROUP_BARNEY_HELMET )
		return !Q_stricmp( pszModel, "models/barney.mdl" );

	// only the grunt head (bodygroup 1, choice 0) wears a helmet
	if ( iHitgroup == HL1_HITGROUP_HGRUNT_HELMET )
		return !Q_stricmp( pszModel, "models/hgrunt.mdl" ) && pEntity->GetBaseAnimating()->GetBodygroup( 1 ) == 0;

	return false;
}

#endif // HL1_HELMET_H
