//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
#include	"cbase.h"
#include	"hl1_ai_basenpc.h"

class CNPC_Bloater : public CHL1BaseNPC
{
	DECLARE_CLASS( CNPC_Bloater, CHL1BaseNPC );
public:

	void Spawn( void );
	void Precache( void );
	Class_T Classify( void ) { return CLASS_ALIEN_MONSTER; }
	float MaxYawSpeed( void ) { return 120.0f; }
	/*void SetYawSpeed( void );
	int  Classify ( void );
	void HandleAnimEvent( MonsterEvent_t *pEvent );

	void PainSound( const CTakeDamageInfo &info );
	void AlertSound( void );
	void IdleSound( void );
	void AttackSnd( void );

	// No range attacks
	bool CheckRangeAttack1 ( float flDot, float flDist ) { return FALSE; }
	bool CheckRangeAttack2 ( float flDot, float flDist ) { return FALSE; }
	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );*/
};

LINK_ENTITY_TO_CLASS( monster_bloater, CNPC_Bloater );

//=========================================================
// Spawn
//=========================================================
void CNPC_Bloater::Spawn()
{
	Precache( );

	SetModel( "models/floater.mdl");
	SetHullType( HULL_HUMAN );
	SetHullSizeNormal();

	SetSolid( SOLID_BBOX );
	AddSolidFlags( FSOLID_NOT_STANDABLE );
	SetMoveType( MOVETYPE_FLY );
	AddFlag( FL_FLY );
	m_bloodColor		= BLOOD_COLOR_GREEN;
	m_iHealth			= 40;
//	pev->view_ofs		= VEC_VIEW;// position of the eyes relative to monster's origin.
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
	PrecacheModel("models/floater.mdl");
}	
