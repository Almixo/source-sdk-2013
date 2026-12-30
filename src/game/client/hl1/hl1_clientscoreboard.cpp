//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life deathmatch scoreboard
//
//=============================================================================//

#include "cbase.h"
#include "hl1_clientscoreboard.h"
#include "c_team.h"
#include "c_playerresource.h"

#include <vgui/ILocalize.h>
#include <vgui/IScheme.h>
#include <vgui_controls/SectionedListPanel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

// section 0 holds the column headings. Deathmatch has one more for everybody,
// team play one for each team, numbered as the team is
#define HL1_SCORESECTION_HEADER		0
#define HL1_SCORESECTION_EVERYONE	1

// column widths at 640
enum
{
	HL1_SCORE_NAME_WIDTH	= 276,
	HL1_SCORE_FRAGS_WIDTH	= 40,
	HL1_SCORE_DEATHS_WIDTH	= 46,
	HL1_SCORE_PING_WIDTH	= 46,
};

CHL1ClientScoreBoardDialog::CHL1ClientScoreBoardDialog( IViewPort *pViewPort ) : BaseClass( pViewPort )
{
}

void CHL1ClientScoreBoardDialog::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetBgColor( GetSchemeColor( "SectionedListPanel.BgColor", GetBgColor(), pScheme ) );
	SetBorder( NULL );
}

void CHL1ClientScoreBoardDialog::ShowPanel( bool bShow )
{
	// there is nobody to list in singleplayer
	if ( gpGlobals->maxClients < 2 )
		return;

	BaseClass::ShowPanel( bShow );
}

// the client's game rules can't be asked, but only team play has teams past the spectators
bool CHL1ClientScoreBoardDialog::IsTeamplayGame( void )
{
	return GetNumberOfTeams() > TEAM_SPECTATOR + 1;
}

void CHL1ClientScoreBoardDialog::InitScoreboardSections( void )
{
	// the dialog draws the background, not the list
	m_pPlayerList->SetBgColor( Color( 0, 0, 0, 0 ) );
	m_pPlayerList->SetBorder( NULL );

	AddHeader();

	if ( !IsTeamplayGame() )
	{
		AddSection( TYPE_TEAM, TEAM_UNASSIGNED );
		return;
	}

	for ( int i = TEAM_SPECTATOR + 1; i < GetNumberOfTeams(); i++ )
	{
		AddSection( TYPE_TEAM, i );
	}
}

void CHL1ClientScoreBoardDialog::AddHeader( void )
{
	HFont hFallbackFont = scheme()->GetIScheme( GetScheme() )->GetFont( "DefaultVerySmallFallBack", false );

	m_pPlayerList->AddSection( HL1_SCORESECTION_HEADER, "" );
	m_pPlayerList->SetSectionAlwaysVisible( HL1_SCORESECTION_HEADER );

	m_pPlayerList->AddColumnToSection( HL1_SCORESECTION_HEADER, "name", "", 0, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_NAME_WIDTH ), hFallbackFont );
	m_pPlayerList->AddColumnToSection( HL1_SCORESECTION_HEADER, "frags", "#PlayerScore", SectionedListPanel::COLUMN_RIGHT, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_FRAGS_WIDTH ) );
	m_pPlayerList->AddColumnToSection( HL1_SCORESECTION_HEADER, "deaths", "#PlayerDeath", SectionedListPanel::COLUMN_RIGHT, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_DEATHS_WIDTH ) );
	m_pPlayerList->AddColumnToSection( HL1_SCORESECTION_HEADER, "ping", "#PlayerPing", SectionedListPanel::COLUMN_RIGHT, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_PING_WIDTH ) );
}

void CHL1ClientScoreBoardDialog::AddSection( int teamType, int teamNumber )
{
	HFont hFallbackFont = scheme()->GetIScheme( GetScheme() )->GetFont( "DefaultVerySmallFallBack", false );

	int iSection = GetSectionFromTeamNumber( teamNumber );

	m_pPlayerList->AddSection( iSection, "", StaticPlayerSortFunc );

	m_pPlayerList->AddColumnToSection( iSection, "name", "", 0, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_NAME_WIDTH ), hFallbackFont );
	m_pPlayerList->AddColumnToSection( iSection, "frags", "", SectionedListPanel::COLUMN_RIGHT, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_FRAGS_WIDTH ) );
	m_pPlayerList->AddColumnToSection( iSection, "deaths", "", SectionedListPanel::COLUMN_RIGHT, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_DEATHS_WIDTH ) );
	m_pPlayerList->AddColumnToSection( iSection, "ping", "", SectionedListPanel::COLUMN_RIGHT, scheme()->GetProportionalScaledValueEx( GetScheme(), HL1_SCORE_PING_WIDTH ) );

	if ( teamNumber != TEAM_UNASSIGNED )
	{
		if ( GameResources() )
			m_pPlayerList->SetSectionFgColor( iSection, GameResources()->GetTeamColor( teamNumber ) );
	}
	else
	{
		// as in Half-Life, only teams somebody is on are listed
		m_pPlayerList->SetSectionAlwaysVisible( iSection );
	}
}

// -1 if the team isn't listed
int CHL1ClientScoreBoardDialog::GetSectionFromTeamNumber( int iTeam )
{
	if ( !IsTeamplayGame() )
		return HL1_SCORESECTION_EVERYONE;

	if ( iTeam <= TEAM_SPECTATOR )
		return -1;

	return iTeam;
}

void CHL1ClientScoreBoardDialog::SetSectionTitle( int iSection, const wchar_t *pwszName, int iPlayers )
{
	const char *pszFormat = "#ScoreBoard_Players";
	if ( iPlayers == 1 )
		pszFormat = "#ScoreBoard_Player";

	wchar_t wszCount[8];
	V_swprintf_safe( wszCount, L"%d", iPlayers );

	wchar_t wszTitle[256];
	g_pVGuiLocalize->ConstructString( wszTitle, sizeof( wszTitle ), g_pVGuiLocalize->Find( pszFormat ), 2, pwszName, wszCount );
	m_pPlayerList->ModifyColumn( iSection, "name", wszTitle );
}

void CHL1ClientScoreBoardDialog::UpdateTeamInfo( void )
{
	if ( !g_PR )
		return;

	if ( !IsTeamplayGame() )
	{
		int iPlayers = 0;
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			if ( g_PR->IsConnected( i ) )
				iPlayers++;
		}

		SetSectionTitle( HL1_SCORESECTION_EVERYONE, g_pVGuiLocalize->Find( "#ScoreBoard_Deathmatch" ), iPlayers );
		return;
	}

	for ( int i = TEAM_SPECTATOR + 1; i < GetNumberOfTeams(); i++ )
	{
		C_Team *pTeam = GetGlobalTeam( i );
		if ( !pTeam )
			continue;

		wchar_t wszName[64];
		g_pVGuiLocalize->ConvertANSIToUnicode( pTeam->Get_Name(), wszName, sizeof( wszName ) );
		SetSectionTitle( i, wszName, pTeam->Get_Number_Players() );

		wchar_t wszValue[8];
		V_swprintf_safe( wszValue, L"%d", pTeam->Get_Score() );
		m_pPlayerList->ModifyColumn( i, "frags", wszValue );

		if ( pTeam->Get_Ping() < 1 )
		{
			m_pPlayerList->ModifyColumn( i, "ping", L"" );
		}
		else
		{
			V_swprintf_safe( wszValue, L"%d", pTeam->Get_Ping() );
			m_pPlayerList->ModifyColumn( i, "ping", wszValue );
		}
	}
}

bool CHL1ClientScoreBoardDialog::GetPlayerScoreInfo( int playerIndex, KeyValues *outPlayerInfo )
{
	outPlayerInfo->SetInt( "playerIndex", playerIndex );
	outPlayerInfo->SetInt( "team", g_PR->GetTeam( playerIndex ) );
	outPlayerInfo->SetString( "name", g_PR->GetPlayerName( playerIndex ) );
	outPlayerInfo->SetInt( "frags", g_PR->GetPlayerScore( playerIndex ) );
	outPlayerInfo->SetInt( "deaths", g_PR->GetDeaths( playerIndex ) );

	if ( g_PR->GetPing( playerIndex ) >= 1 )
	{
		outPlayerInfo->SetInt( "ping", g_PR->GetPing( playerIndex ) );
	}
	else if ( g_PR->IsFakePlayer( playerIndex ) )
	{
		outPlayerInfo->SetString( "ping", "BOT" );
	}
	else
	{
		outPlayerInfo->SetString( "ping", "" );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Update() has emptied the list by now
//-----------------------------------------------------------------------------
void CHL1ClientScoreBoardDialog::UpdatePlayerInfo( void )
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || !g_PR )
		return;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if ( !g_PR->IsConnected( i ) )
			continue;

		int iSection = GetSectionFromTeamNumber( g_PR->GetTeam( i ) );
		if ( iSection < 0 )
			continue;

		KeyValues *pPlayerData = new KeyValues( "data" );
		GetPlayerScoreInfo( i, pPlayerData );

		int iItem = m_pPlayerList->AddItem( iSection, pPlayerData );
		m_pPlayerList->SetItemFgColor( iItem, g_PR->GetTeamColor( g_PR->GetTeam( i ) ) );

		// highlight ourselves
		if ( i == pPlayer->entindex() )
			m_pPlayerList->SetSelectedItem( iItem );

		pPlayerData->deleteThis();
	}
}
