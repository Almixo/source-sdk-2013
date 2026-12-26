//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:		Base combat character with no AI
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//

#ifndef HL1_AI_BASENPC_H
#define HL1_AI_BASENPC_H

#pragma warning(push)
#include <set>
#pragma warning(pop)

#ifdef _WIN32
#pragma once
#endif


#include "ai_basenpc.h"
#include "ai_motor.h"
#include "ai_senses.h"
//=============================================================================
// >> CHL1NPCTalker
//=============================================================================

// NPCs that look for "the player" want the closest one in multiplayer
CBasePlayer *HL1_GetNearestPlayer( const Vector &vecOrigin );

class CHL1BaseNPC : public CAI_BaseNPC
{
	DECLARE_CLASS( CHL1BaseNPC, CAI_BaseNPC );
	
public:
	CHL1BaseNPC( void )
	{

	}

	void	TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator );
	bool	ShouldGib( const CTakeDamageInfo &info );
	bool	CorpseGib( const CTakeDamageInfo &info );

	bool	HasAlienGibs( void );
	bool	HasHumanGibs( void );

	void	Precache( void );

	int		IRelationPriority( CBaseEntity *pTarget );
	bool	NoFriendlyFire( void );

	void	EjectShell( const Vector &vecOrigin, const Vector &vecVelocity, float rotation, int iType );

	virtual int		SelectDeadSchedule();
	virtual int		SelectSchedule( void );
	virtual void	RunTask( const Task_t *pTask );
};

// base for the placed monster_*_dead corpses, so they can be gibbed
class CHL1DeadNPC : public CHL1BaseNPC
{
	DECLARE_CLASS( CHL1DeadNPC, CHL1BaseNPC );
public:

	bool	HasHumanGibs( void ) { return true; }
	bool	HasAlienGibs( void ) { return false; }

	void	InitCorpse( void );
	int	OnTakeDamage_Dead( const CTakeDamageInfo &info );
};

#endif //HL1_AI_BASENPC_H