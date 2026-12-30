//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hud_macros.h"

using namespace vgui;

#include "hudelement.h"
#include "hl1_hud_numbers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define FADE_TIME	100
#define MIN_ALPHA	100

class CHudBattery : public CHudElement, public CHL1HudNumbers
{
	DECLARE_CLASS_SIMPLE( CHudBattery, CHL1HudNumbers );

public:
	CHudBattery( const char *pElementName );

	void			Init( void );
	void			Reset( void );
	void			VidInit( void );
	void			MsgFunc_Battery( bf_read &msg );

private:
	void	Paint( void );
	void	ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	CHudTexture		*icon_suit_empty;
	CHudTexture		*icon_suit_full;
	int				m_iBattery;
	float			m_flFade;
};

DECLARE_HUDELEMENT( CHudBattery );
DECLARE_HUD_MESSAGE( CHudBattery, Battery );

CHudBattery::CHudBattery( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudSuit" )
{
	SetHiddenBits( HIDEHUD_HEALTH | HIDEHUD_NEEDSUIT );
}

void CHudBattery::Init()
{
	HOOK_HUD_MESSAGE( CHudBattery, Battery );
	Reset();
}

void CHudBattery::Reset()
{
	m_iBattery	= 0;
	m_flFade	= 0;
}

void CHudBattery::VidInit()
{
	Reset();

	BaseClass::VidInit();
}

void CHudBattery::Paint()
{
	Color	clrHealth;
	int		a;
	int		x;
	int		y;

	BaseClass::Paint();

	if ( !icon_suit_empty )
	{
		icon_suit_empty = gHUD.GetIcon( "suit_empty" );
	}

	if ( !icon_suit_full )
	{
		icon_suit_full = gHUD.GetIcon( "suit_full" );
	}

	if ( !icon_suit_empty || !icon_suit_full )
	{
		return;
	}

	// Has health changed? Flash the health #
	if ( m_flFade )
	{
		if ( m_flFade > FADE_TIME )
			m_flFade = FADE_TIME;

		m_flFade -= ( gpGlobals->frametime * 20 );
		if ( m_flFade <= 0 )
		{
			a = 128;
			m_flFade = 0;
		}
		else
		{
			// Fade the health number back to dim
			a = MIN_ALPHA + ( m_flFade / FADE_TIME ) * 128;
		}
	}
	else
	{
		a = MIN_ALPHA;
	}

	int r, g, b, nUnused;
	(gHUD.m_clrYellowish).GetColor( r, g, b, nUnused );
	clrHealth.SetColor( r, g, b, a );

	int nHudElemWidth, nHudElemHeight;
	GetSize( nHudElemWidth, nHudElemHeight );

	int nSuitWidth = HL1_IconWidth( icon_suit_empty );

	x = 3 * nSuitWidth;
	y = GetNumberRowY( nHudElemHeight );

	int nIconY = GetIconY( icon_suit_empty, y );

	HL1_DrawIcon( icon_suit_empty, x, nIconY, clrHealth );

	if ( m_iBattery > 0 )
	{
		int nFullHeight = HL1_IconHeight( icon_suit_full );
		int nSuitOffset = nFullHeight * ((float)(100-(Min( 100,m_iBattery ))) * 0.01);	// battery can go from 0 to 100 so * 0.01 goes from 0 to 1
		HL1_DrawIconCropped( icon_suit_full, x, nIconY + nSuitOffset, 0, nSuitOffset, HL1_IconWidth( icon_suit_full ), nFullHeight - nSuitOffset, clrHealth );
	}

	x += nSuitWidth;
	DrawHudNumber( x, y, m_iBattery, clrHealth );
}

void CHudBattery::MsgFunc_Battery( bf_read &msg )
{
	int x = msg.ReadShort();

	if ( x != m_iBattery )
	{
		m_flFade	= FADE_TIME;
		m_iBattery	= x;
	}
}

void CHudBattery::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( false );
}
