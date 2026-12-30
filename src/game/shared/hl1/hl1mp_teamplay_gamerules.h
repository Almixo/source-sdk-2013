//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life 1 team deathmatch rules
//
//=============================================================================//

#ifndef HL1MP_TEAMPLAY_GAMERULES_H
#define HL1MP_TEAMPLAY_GAMERULES_H
#pragma once

#include "hl1mp_gamerules.h"

//-----------------------------------------------------------------------------
// Team deathmatch, after CHalfLifeTeamplay in the original HL1
//-----------------------------------------------------------------------------
class CHL1TeamplayRules : public CHL1MultiplayRules
{
public:

	DECLARE_CLASS( CHL1TeamplayRules, CHL1MultiplayRules );

	virtual bool	IsTeamplay( void ) { return true; }

#ifndef CLIENT_DLL

	CHL1TeamplayRules();

	virtual void			Precache( void );
	virtual const char *	GetGameDescription( void ) { return "Half-Life Teamplay"; }
	virtual const char *	SetupPlayerModel( CBasePlayer *pPlayer );
	virtual void			ClientSettingsChanged( CBasePlayer *pPlayer );
	virtual void			Think( void );
	virtual bool			ClientCommand( CBaseEntity *pEdict, const CCommand &args );
	virtual void			InitHUD( CBasePlayer *pPlayer );
	virtual void			PlayerKilled( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	virtual void			DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	virtual bool			FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker, const CTakeDamageInfo &info );
	virtual int				PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget );
	virtual bool			ShouldAutoAim( CBasePlayer *pPlayer, edict_t *target );
	virtual int				IPointsForKill( CBasePlayer *pAttacker, CBasePlayer *pKilled );
	virtual const char *	GetTeamID( CBaseEntity *pEntity );

private:
	int		FindTeam( const char *pszName );
	int		TeamWithFewestPlayers( void );
	void	RecountScores( void );
	void	SwitchTeam( CBasePlayer *pPlayer, int iTeam );

	bool	m_bSwitchingTeam;

#endif
};

#endif // HL1MP_TEAMPLAY_GAMERULES_H
