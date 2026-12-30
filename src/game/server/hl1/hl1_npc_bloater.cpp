//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//
#include	"cbase.h"
#include	"hl1_ai_basenpc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class CNPC_Bloater : public CHL1BaseNPC
{
	DECLARE_CLASS( CNPC_Bloater, CHL1BaseNPC );
public:

	void Spawn( void );
	void Precache( void );
	float MaxYawSpeed( void );
	Class_T Classify ( void );
};

LINK_ENTITY_TO_CLASS( monster_bloater, CNPC_Bloater );

//=========================================================
// Spawn
//=========================================================
void CNPC_Bloater::Spawn()
{
	Precache( );

	SetModel( "models/floater.mdl" );

	SetSolid( SOLID_BBOX );
	AddSolidFlags( FSOLID_NOT_STANDABLE );
	SetMoveType( MOVETYPE_FLY );
	AddSpawnFlags( FL_FLY );
	m_bloodColor		= BLOOD_COLOR_GREEN;
	m_iHealth			= 40;
	m_flFieldOfView		= 0.5;// indicates the width of this monster's forward view cone ( as a dotproduct result )
	m_NPCState			= NPC_STATE_NONE;

	SetRenderColor( 255, 255, 255, 255 );

	NPCInit();
}

//=========================================================
// Precache - precaches all resources this monster needs
//=========================================================
void CNPC_Bloater::Precache()
{
	PrecacheModel( "models/floater.mdl" );
}
Class_T CNPC_Bloater::Classify( void )
{
	// Original: CLASS_ALIEN_MONSTER (bloater.cpp)
	return CLASS_ALIEN_MONSTER;
}

float CNPC_Bloater::MaxYawSpeed( void )
{
	// Original SetYawSpeed: ys = 120 (bloater.cpp)
	return 120;
}
