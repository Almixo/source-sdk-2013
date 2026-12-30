//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life deathmatch scoreboard
//
//=============================================================================//

#ifndef HL1_CLIENTSCOREBOARD_H
#define HL1_CLIENTSCOREBOARD_H
#ifdef _WIN32
#pragma once
#endif

#include "game_controls/clientscoreboarddialog.h"

//-----------------------------------------------------------------------------
// Purpose: One list for everybody in deathmatch, one for each team in team play
//-----------------------------------------------------------------------------
class CHL1ClientScoreBoardDialog : public CClientScoreBoardDialog
{
private:
	DECLARE_CLASS_SIMPLE( CHL1ClientScoreBoardDialog, CClientScoreBoardDialog );

public:
	CHL1ClientScoreBoardDialog( IViewPort *pViewPort );

	virtual void ShowPanel( bool bShow );

protected:
	virtual void InitScoreboardSections( void );
	virtual void UpdateTeamInfo( void );
	virtual void UpdatePlayerInfo( void );
	virtual bool GetPlayerScoreInfo( int playerIndex, KeyValues *outPlayerInfo );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	virtual void AddHeader( void );
	virtual void AddSection( int teamType, int teamNumber );

	bool	IsTeamplayGame( void );
	int		GetSectionFromTeamNumber( int iTeam );
	void	SetSectionTitle( int iSection, const wchar_t *pwszName, int iPlayers );
};

#endif // HL1_CLIENTSCOREBOARD_H
