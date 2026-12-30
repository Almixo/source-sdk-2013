//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life 1 team deathmatch rules, after CHalfLifeTeamplay
//
//=============================================================================//

#include "cbase.h"
#include "hl1mp_teamplay_gamerules.h"

#ifndef CLIENT_DLL
	#include "hl1_player.h"
	#include "game.h"
	#include "team.h"
	#include "filesystem.h"
	#include "gamevars_shared.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

REGISTER_GAMERULES_CLASS( CHL1TeamplayRules );

#ifndef CLIENT_DLL

extern bool		g_fGameOver;

// ------------------------------------------------------------------------------------- //
// CHL1TeamplayRules
// ------------------------------------------------------------------------------------- //

#define HL1_FIRST_TEAM	2	// after "Unassigned" and "Spectator"

static void HL1_CreateTeam( const char *pszName )
{
	CTeam *pTeam = (CTeam *)CreateEntityByName( "team_manager" );
	pTeam->Init( pszName, g_Teams.Count() );
	g_Teams.AddToTail( pTeam );
}

CHL1TeamplayRules::CHL1TeamplayRules()
{
	m_bSwitchingTeam = false;

	// the last map's team entities are gone, but the list still points at them
	g_Teams.Purge();

	HL1_CreateTeam( "Unassigned" );
	HL1_CreateTeam( "Spectator" );

	// team names are also the names of their player models
	char szList[512];
	Q_strncpy( szList, teamlist.GetString(), sizeof( szList ) );
	for ( char *pszName = strtok( szList, ";" ); pszName; pszName = strtok( NULL, ";" ) )
	{
		if ( FindTeam( pszName ) < 0 )
			HL1_CreateTeam( pszName );
	}

	if ( g_Teams.Count() < HL1_FIRST_TEAM + 2 )
	{
		Warning( "mp_teamlist needs at least two teams, adding the defaults\n" );
		if ( FindTeam( "hgrunt" ) < 0 )
			HL1_CreateTeam( "hgrunt" );
		if ( FindTeam( "scientist" ) < 0 )
			HL1_CreateTeam( "scientist" );
	}
}

void CHL1TeamplayRules::Precache( void )
{
	BaseClass::Precache();

	// a team in mp_teamlist may have a model the list in the base class doesn't
	for ( int i = HL1_FIRST_TEAM; i < g_Teams.Count(); i++ )
	{
		CBaseEntity::PrecacheModel( HL1_PlayerModelPath( g_Teams[i]->GetName() ) );
	}
}

int CHL1TeamplayRules::FindTeam( const char *pszName )
{
	for ( int i = HL1_FIRST_TEAM; i < g_Teams.Count(); i++ )
	{
		if ( !Q_stricmp( g_Teams[i]->GetName(), pszName ) )
			return i;
	}
	return -1;
}

int CHL1TeamplayRules::TeamWithFewestPlayers( void )
{
	int iBest = HL1_FIRST_TEAM;
	for ( int i = HL1_FIRST_TEAM + 1; i < g_Teams.Count(); i++ )
	{
		if ( g_Teams[i]->GetNumPlayers() < g_Teams[iBest]->GetNumPlayers() )
			iBest = i;
	}
	return iBest;
}

// Called as the player spawns: put newcomers on a team and pick its model
const char *CHL1TeamplayRules::SetupPlayerModel( CBasePlayer *pPlayer )
{
	if ( pPlayer->GetTeamNumber() < HL1_FIRST_TEAM )
	{
		// the team of the model they have picked, if it is one
		char szModel[32];
		V_FileBase( engine->GetClientConVarValue( pPlayer->entindex(), "cl_playermodel" ), szModel, sizeof( szModel ) );
		int iTeam = FindTeam( szModel );
		pPlayer->ChangeTeam( iTeam >= 0 ? iTeam : TeamWithFewestPlayers(), true, true );
	}

	const char *pszTeam = g_Teams[ pPlayer->GetTeamNumber() ]->GetName();
	HL1_SetPlayerModelCvar( pPlayer, pszTeam );
	return HL1_PlayerModelPath( pszTeam );
}

void CHL1TeamplayRules::SwitchTeam( CBasePlayer *pPlayer, int iTeam )
{
	// changing team kills you, without costing a frag
	if ( pPlayer->IsAlive() )
	{
		m_bSwitchingTeam = true;
		pPlayer->CommitSuicide( false, true );
		m_bSwitchingTeam = false;
	}
	pPlayer->ChangeTeam( iTeam );
	ToHL1Player( pPlayer )->m_flNextTeamChangeTime = gpGlobals->curtime + HL1_CHANGE_INTERVAL;
	HL1_SetPlayerModelCvar( pPlayer, g_Teams[iTeam]->GetName() );
	RecountScores();
}

// choosing another team's model is how a player changes team, as in Half-Life
void CHL1TeamplayRules::ClientSettingsChanged( CBasePlayer *pPlayer )
{
	// skip the deathmatch version: here the model follows the team
	CMultiplayRules::ClientSettingsChanged( pPlayer );

	if ( pPlayer->GetTeamNumber() < HL1_FIRST_TEAM )
		return;

	char szModel[32];
	V_FileBase( engine->GetClientConVarValue( pPlayer->entindex(), "cl_playermodel" ), szModel, sizeof( szModel ) );

	int iTeam = FindTeam( szModel );
	if ( iTeam < 0 )
	{
		HL1_SetPlayerModelCvar( pPlayer, g_Teams[ pPlayer->GetTeamNumber() ]->GetName() );
	}
	else if ( iTeam != pPlayer->GetTeamNumber() )
	{
		if ( HL1_CanChange( pPlayer, ToHL1Player( pPlayer )->m_flNextTeamChangeTime, "team" ) )
		{
			SwitchTeam( pPlayer, iTeam );
		}
		else
		{
			HL1_SetPlayerModelCvar( pPlayer, g_Teams[ pPlayer->GetTeamNumber() ]->GetName() );
		}
	}
}

void CHL1TeamplayRules::InitHUD( CBasePlayer *pPlayer )
{
	BaseClass::InitHUD( pPlayer );

	ClientPrint( pPlayer, HUD_PRINTTALK, UTIL_VarArgs( "* You are on team '%s' (\"jointeam <name>\" to change)\n", GetTeamID( pPlayer ) ) );
}

bool CHL1TeamplayRules::ClientCommand( CBaseEntity *pEdict, const CCommand &args )
{
	CBasePlayer *pPlayer = ToBasePlayer( pEdict );
	if ( pPlayer && FStrEq( args[0], "jointeam" ) )
	{
		int iTeam = ( args.ArgC() > 1 ) ? FindTeam( args[1] ) : -1;
		if ( iTeam < 0 )
		{
			ClientPrint( pPlayer, HUD_PRINTCONSOLE, UTIL_VarArgs( "Usage: jointeam <name>, one of: %s\n", teamlist.GetString() ) );
		}
		else if ( iTeam != pPlayer->GetTeamNumber() && HL1_CanChange( pPlayer, ToHL1Player( pPlayer )->m_flNextTeamChangeTime, "team" ) )
		{
			SwitchTeam( pPlayer, iTeam );
		}
		return true;
	}

	return BaseClass::ClientCommand( pEdict, args );
}

void CHL1TeamplayRules::RecountScores( void )
{
	for ( int i = HL1_FIRST_TEAM; i < g_Teams.Count(); i++ )
	{
		int iScore = 0;
		for ( int j = 0; j < g_Teams[i]->GetNumPlayers(); j++ )
		{
			iScore += g_Teams[i]->GetPlayer( j )->FragCount();
		}
		g_Teams[i]->SetScore( iScore );
	}
}

void CHL1TeamplayRules::Think( void )
{
	float flFragLimit = fraglimit.GetFloat();
	if ( flFragLimit && !g_fGameOver )
	{
		for ( int i = HL1_FIRST_TEAM; i < g_Teams.Count(); i++ )
		{
			if ( g_Teams[i]->GetScore() >= flFragLimit )
			{
				GoToIntermission();
				return;
			}
		}
	}

	BaseClass::Think();
}

void CHL1TeamplayRules::PlayerKilled( CBasePlayer *pVictim, const CTakeDamageInfo &info )
{
	if ( m_bSwitchingTeam )
		return;

	BaseClass::PlayerKilled( pVictim, info );
	RecountScores();
}

void CHL1TeamplayRules::DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info )
{
	CBasePlayer *pScorer = GetDeathScorer( info.GetAttacker(), info.GetInflictor(), pVictim );
	if ( pScorer && pScorer != pVictim && PlayerRelationship( pVictim, pScorer ) == GR_TEAMMATE )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "player_death" );
		if ( event )
		{
			event->SetInt( "userid", pVictim->GetUserID() );
			event->SetInt( "attacker", pScorer->GetUserID() );
			event->SetString( "weapon", "teammate" );
			event->SetInt( "priority", 7 );
			gameeventmanager->FireEvent( event );
		}
		return;
	}

	BaseClass::DeathNotice( pVictim, info );
}

int CHL1TeamplayRules::PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget )
{
	if ( pPlayer && pTarget && pTarget->IsPlayer() && pPlayer->GetTeamNumber() >= HL1_FIRST_TEAM &&
		pPlayer->GetTeamNumber() == pTarget->GetTeamNumber() )
	{
		return GR_TEAMMATE;
	}

	return GR_NOTTEAMMATE;
}

bool CHL1TeamplayRules::FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker, const CTakeDamageInfo &info )
{
	// you can always hurt yourself
	if ( pAttacker && pAttacker != pPlayer && !friendlyfire.GetBool() && !info.IsForceFriendlyFire() &&
		PlayerRelationship( pPlayer, pAttacker ) == GR_TEAMMATE )
	{
		return false;
	}

	return BaseClass::FPlayerCanTakeDamage( pPlayer, pAttacker, info );
}

bool CHL1TeamplayRules::ShouldAutoAim( CBasePlayer *pPlayer, edict_t *target )
{
	CBaseEntity *pTarget = CBaseEntity::Instance( target );
	if ( pTarget && pTarget->IsPlayer() && PlayerRelationship( pPlayer, pTarget ) == GR_TEAMMATE )
		return false;

	return BaseClass::ShouldAutoAim( pPlayer, target );
}

int CHL1TeamplayRules::IPointsForKill( CBasePlayer *pAttacker, CBasePlayer *pKilled )
{
	if ( pKilled && pAttacker && pAttacker != pKilled && PlayerRelationship( pAttacker, pKilled ) == GR_TEAMMATE )
		return -1;

	return BaseClass::IPointsForKill( pAttacker, pKilled );
}

const char *CHL1TeamplayRules::GetTeamID( CBaseEntity *pEntity )
{
	return pEntity ? pEntity->TeamID() : "";
}

#endif // !CLIENT_DLL
