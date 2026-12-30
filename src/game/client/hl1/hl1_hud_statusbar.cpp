//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Status bar: a line of text along the bottom of the screen that names
// the player you are aiming at, with their health and armor when shown.
// Ported from halflife/cl_dll/statusbar.cpp. The server sends StatusText
// (how each line is drawn) and StatusValue (the numbers it substitutes).
//
//=============================================================================//
#include "cbase.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "c_playerresource.h"
#include "client_textmessage.h"	// titles.txt entries, used for '#' localisation
#include <vgui/ISurface.h>
#include <vgui/ILocalize.h>
#include <vgui_controls/Panel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using vgui::surface;

#define MAX_STATUSTEXT_LENGTH	128
#define MAX_STATUSBAR_VALUES	8
#define MAX_STATUSBAR_LINES		3

class CHudStatusBar : public CHudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHudStatusBar, vgui::Panel );

public:
	CHudStatusBar( const char *pElementName );

	void MsgFunc_StatusText( bf_read &msg );
	void MsgFunc_StatusValue( bf_read &msg );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint( void );
	virtual bool ShouldDraw( void );

private:
	void ParseStatusString( int line_num );
	void LocaliseTextString( const char *msg, char *dst, int dst_size );
	Color NameColorForTeam( int team );

	char		m_szStatusText[MAX_STATUSBAR_LINES][MAX_STATUSTEXT_LENGTH];	// how each line is drawn
	wchar_t		m_wszStatusBar[MAX_STATUSBAR_LINES][MAX_STATUSTEXT_LENGTH];	// the built, drawable line
	int			m_iStatusValues[MAX_STATUSBAR_VALUES];						// values for %p / %i substitution
	Color		m_clrNames[MAX_STATUSBAR_LINES];							// colour used for each line
	bool		m_bReparseString;
	bool		m_bActive;
	vgui::HFont	m_hTextFont;
};

DECLARE_HUD_MESSAGE( CHudStatusBar, StatusText );
DECLARE_HUD_MESSAGE( CHudStatusBar, StatusValue );
DECLARE_HUDELEMENT( CHudStatusBar );

CHudStatusBar::CHudStatusBar( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudStatusBar" )
{
	vgui::Panel *pParent = g_pClientMode->GetViewport();
	SetParent( pParent );

	HOOK_HUD_MESSAGE( CHudStatusBar, StatusText );
	HOOK_HUD_MESSAGE( CHudStatusBar, StatusValue );

	memset( m_szStatusText, 0, sizeof( m_szStatusText ) );
	memset( m_wszStatusBar, 0, sizeof( m_wszStatusBar ) );
	memset( m_iStatusValues, 0, sizeof( m_iStatusValues ) );
	m_iStatusValues[0] = 1;	// index 0 is special: it is always true

	for ( int i = 0; i < MAX_STATUSBAR_LINES; i++ )
		m_clrNames[i] = Color( 255, 179, 0, 255 );	// original g_ColorYellow

	m_bReparseString = false;
	m_bActive = false;	// start inactive, like the original
	m_hTextFont = vgui::INVALID_FONT;
}

void CHudStatusBar::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_hTextFont = pScheme->GetFont( "Default" );

	// cover the screen so Paint can use screen coordinates
	int wide, tall;
	surface()->GetScreenSize( wide, tall );
	SetBounds( 0, 0, wide, tall );
}

bool CHudStatusBar::ShouldDraw( void )
{
	return CHudElement::ShouldDraw() && m_bActive;
}

// Message handler for StatusText: byte line, string text
void CHudStatusBar::MsgFunc_StatusText( bf_read &msg )
{
	int line = msg.ReadByte();
	if ( line < 0 || line >= MAX_STATUSBAR_LINES )
		return;

	msg.ReadString( m_szStatusText[line], MAX_STATUSTEXT_LENGTH );
	m_szStatusText[line][MAX_STATUSTEXT_LENGTH - 1] = 0;

	m_bActive = true;
	m_bReparseString = true;
}

// Message handler for StatusValue: byte index, short value
void CHudStatusBar::MsgFunc_StatusValue( bf_read &msg )
{
	int index = msg.ReadByte();
	if ( index < 1 || index >= MAX_STATUSBAR_VALUES )
		return;

	m_iStatusValues[index] = msg.ReadShort();
	m_bReparseString = true;
}

// Builds m_wszStatusBar[line_num] from m_szStatusText and m_iStatusValues.
// Format: "<slot> text", where the line is drawn only if m_iStatusValues[slot] != 0.
// %pN is replaced by the name of player N, %iN by the number in value N.
void CHudStatusBar::ParseStatusString( int line_num )
{
	char szBuffer[MAX_STATUSTEXT_LENGTH];
	char szOut[MAX_STATUSTEXT_LENGTH];
	memset( szBuffer, 0, sizeof( szBuffer ) );
	memset( szOut, 0, sizeof( szOut ) );
	LocaliseTextString( m_szStatusText[line_num], szBuffer, sizeof( szBuffer ) );

	char *src = szBuffer;
	char *dst = szOut;
	char *src_start = src;
	char *dst_end = szOut + sizeof( szOut ) - 1;	// the last byte stays the terminator

	while ( *src != 0 )
	{
		while ( *src == '\n' )
			src++;	// skip over any newlines

		if ( ((src - src_start) >= MAX_STATUSTEXT_LENGTH) || (dst >= dst_end) )
			break;

		int index = atoi( src );

		// should this line be drawn?
		if ( (index >= 0 && index < MAX_STATUSBAR_VALUES) && (m_iStatusValues[index] != 0) )
		{
			while ( *src >= '0' && *src <= '9' )
				src++;

			if ( *src == '\n' || *src == 0 )
				continue;	// nothing left on this line

			// copy the text, character by character, until a newline
			while ( *src != '\n' && *src != 0 && dst < dst_end )
			{
				if ( *src != '%' )
				{
					*dst = *src;
					dst++, src++;
				}
				else
				{
					char valtype = *(++src);	// move over %

					// a lone % at the end of the line
					if ( valtype == 0 || valtype == '\n' )
						break;

					// %% draws a single %
					if ( valtype == '%' )
					{
						*dst = valtype;
						dst++, src++;
						continue;
					}

					// move over the descriptor, then read the value index
					index = atoi( ++src );
					while ( *src >= '0' && *src <= '9' )
						src++;

					if ( index >= 0 && index < MAX_STATUSBAR_VALUES )
					{
						int indexval = m_iStatusValues[index];
						char szRepString[MAX_PLAYER_NAME_LENGTH];
						memset( szRepString, 0, sizeof( szRepString ) );

						switch ( valtype )
						{
						case 'p':	// player name
							{
								const char *pName = NULL;
								if ( GameResources() )
								{
									pName = GameResources()->GetPlayerName( indexval );
								}

								if ( pName && pName[0] )
								{
									Q_strncpy( szRepString, pName, sizeof( szRepString ) );
									m_clrNames[line_num] = NameColorForTeam( GameResources()->GetTeam( indexval ) );
								}
								else
								{
									Q_strncpy( szRepString, "******", sizeof( szRepString ) );
								}
							}
							break;

						case 'i':	// number
							Q_snprintf( szRepString, sizeof( szRepString ), "%d", indexval );
							break;

						default:
							szRepString[0] = 0;
						}

						for ( char *cp = szRepString; *cp != 0 && dst < dst_end; cp++, dst++ )
							*dst = *cp;
					}
				}
			}
		}
		else
		{
			// skip to the next line of text
			while ( *src != 0 && *src != '\n' )
				src++;
		}
	}

	g_pVGuiLocalize->ConvertANSIToUnicode( szOut, m_wszStatusBar[line_num], sizeof( m_wszStatusBar[line_num] ) );
}

// Name colour by team, as GetClientColor() in halflife/cl_dll/death.cpp:
// 1 blue, 2 red, 3 yellow, 4 green, 0 yellow, anything else grey.
Color CHudStatusBar::NameColorForTeam( int team )
{
	switch ( team )
	{
	case 1:	return Color( 153, 204, 255, 255 );	// g_ColorBlue  {0.6, 0.8, 1.0}
	case 2:	return Color( 255, 64, 64, 255 );		// g_ColorRed   {1.0, 0.25, 0.25}
	case 3:	return Color( 255, 179, 0, 255 );		// g_ColorYellow{1.0, 0.7, 0.0}
	case 4:	return Color( 153, 255, 153, 255 );	// g_ColorGreen {0.6, 1.0, 0.6}
	case 0:	return Color( 255, 179, 0, 255 );		// yellow
	default:	return Color( 204, 204, 204, 255 );	// g_ColorGrey  {0.8, 0.8, 0.8}
	}
}

// Replaces "#Name" with its text from titles.txt, as LocaliseTextString() in
// halflife/cl_dll/text_message.cpp. Unknown names are copied through unchanged.
void CHudStatusBar::LocaliseTextString( const char *msg, char *dst, int dst_size )
{
	int out = 0;
	const char *src = msg;
	dst[0] = 0;

	while ( *src != 0 && out < dst_size - 1 )
	{
		if ( *src != '#' )
		{
			dst[out++] = *src++;
			continue;
		}

		// read the message name after the '#'
		const char *start = src;
		char name[255];
		int n = 0;
		src++;
		while ( ((*src >= 'A' && *src <= 'z') || (*src >= '0' && *src <= '9')) && n < (int)sizeof( name ) - 1 )
			name[n++] = *src++;
		name[n] = 0;

		client_textmessage_t *clmsg = TextMessageGet( name );
		if ( !clmsg || !clmsg->pMessage )
		{
			// unknown name: copy the '#' and carry on with the text after it
			dst[out++] = *start;
			src = start + 1;
			continue;
		}

		for ( const char *w = clmsg->pMessage; *w != 0 && out < dst_size - 1; w++ )
			dst[out++] = *w;
	}

	dst[out] = 0;
}

void CHudStatusBar::Paint( void )
{
	if ( m_bReparseString )
	{
		for ( int i = 0; i < MAX_STATUSBAR_LINES; i++ )
		{
			m_clrNames[i] = Color( 255, 179, 0, 255 );	// reset to yellow before parsing
			ParseStatusString( i );
		}
		m_bReparseString = false;
	}

	int wide, tall;
	GetSize( wide, tall );
	int yStart = tall - 52;	// along the bottom of the screen, as in the original

	surface()->DrawSetTextFont( m_hTextFont );

	for ( int i = 0; i < MAX_STATUSBAR_LINES; i++ )
	{
		int textWide = 0, textTall = 0;
		surface()->GetTextSize( m_hTextFont, m_wszStatusBar[i], textWide, textTall );

		// Position is the default hud_centerid = 0 layout (bottom-left, stacked
		// upwards), for every line including the ID line (STATUSBAR_ID_LINE).
		int x = 8;
		int y = yStart - ( 4 + textTall * i );

		surface()->DrawSetTextColor( m_clrNames[i] );
		surface()->DrawSetTextPos( x, y );
		for ( const wchar_t *p = m_wszStatusBar[i]; *p != 0; p++ )
			surface()->DrawUnicodeChar( *p );
	}
}
