//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//
#include "cbase.h"
#include "ai_hull.h"
#include "hl1_ai_basenpc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// Original rat.cpp: environmental insect-class NPC, no schedules.

class CNPC_Rat : public CHL1BaseNPC
{
	DECLARE_CLASS( CNPC_Rat, CHL1BaseNPC );
public:
	void Spawn( void );
	void Precache( void );
	Class_T Classify( void ) { return CLASS_INSECT; }
	float MaxYawSpeed( void ) { return 45.0f; }	// original SetYawSpeed: ys = 45
};

LINK_ENTITY_TO_CLASS( monster_rat, CNPC_Rat );

void CNPC_Rat::Spawn( void )
{
	Precache();
	SetModel( "models/bigrat.mdl" );
	UTIL_SetSize( this, vec3_origin, vec3_origin );
	SetSolid( SOLID_BBOX );
	SetMoveType( MOVETYPE_STEP );
	m_bloodColor		= BLOOD_COLOR_RED;
	m_iHealth			= 8;
	m_flFieldOfView		= 0.5;
	m_NPCState			= NPC_STATE_NONE;
	NPCInit();
}

void CNPC_Rat::Precache( void )
{
	PrecacheModel( "models/bigrat.mdl" );
}
