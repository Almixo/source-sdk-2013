//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "iclientmode.h"
#include "hl1_hud_numbers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static ConVar hud_scale( "hud_scale", "0", FCVAR_ARCHIVE, "HUD size: 1, 2 or 3 times its 640x480 size, 0 picks by resolution as Half-Life does" );

//-----------------------------------------------------------------------------
// Purpose: How many times its 640x480 size the HUD is drawn
//-----------------------------------------------------------------------------
int HL1_HudScale( void )
{
	if ( hud_scale.GetInt() > 0 )
		return Min( hud_scale.GetInt(), 3 );

	if ( ScreenWidth() > 2560 && ScreenHeight() > 1600 )
		return 3;

	if ( ScreenWidth() >= 1280 && ScreenHeight() > 720 )
		return 2;

	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: The entry scripts/hl1_hud_hd.txt has for an icon at this scale
//-----------------------------------------------------------------------------
static CHudTexture *HL1_FindHudEntry( const CHudTexture *pIcon, const char *pszSuffix )
{
	static bool s_bLoaded = false;
	if ( !s_bLoaded )
	{
		s_bLoaded = true;

		CUtlDict< CHudTexture *, int > list;
		LoadHudTextures( list, "scripts/hl1_hud_hd", NULL );

		int c = list.Count();
		for ( int i = 0; i < c; i++ )
		{
			gHUD.AddSearchableHudIconToList( *list[ i ] );
		}

		list.PurgeAndDeleteElements();
	}

	// entries are named after the spot the 640x480 icon has on its sheet
	char szSheet[ 64 ];
	V_FileBase( pIcon->szTextureFile, szSheet, sizeof( szSheet ) );

	char szName[ 96 ];
	V_snprintf( szName, sizeof( szName ), "%s_%d_%d_%d%s", szSheet, pIcon->rc.left, pIcon->rc.top, HL1_HudScale(), pszSuffix );

	return gHUD.GetIcon( szName );
}

CHudTexture *HL1_HudArt( CHudTexture *pIcon )
{
	CHudTexture *pArt = HL1_FindHudEntry( pIcon, "" );
	if ( pArt )
		return pArt;

	return pIcon;
}

const CHudTexture *HL1_HudArt( const CHudTexture *pIcon )
{
	const CHudTexture *pArt = HL1_FindHudEntry( pIcon, "" );
	if ( pArt )
		return pArt;

	return pIcon;
}

int HL1_IconWidth( const CHudTexture *pIcon )
{
	// the mod's own art has its size listed, everything else grows with the HUD
	CHudTexture *pSize = HL1_FindHudEntry( pIcon, "_size" );
	if ( pSize )
		return pSize->Width();

	return pIcon->Width() * HL1_HudScale();
}

int HL1_IconHeight( const CHudTexture *pIcon )
{
	CHudTexture *pSize = HL1_FindHudEntry( pIcon, "_size" );
	if ( pSize )
		return pSize->Height();

	return pIcon->Height() * HL1_HudScale();
}

void HL1_DrawIcon( const CHudTexture *pIcon, int x, int y, const Color &clr )
{
	HL1_HudArt( pIcon )->DrawSelf( x, y, HL1_IconWidth( pIcon ), HL1_IconHeight( pIcon ), clr );
}

void HL1_DrawIconCropped( const CHudTexture *pIcon, int x, int y, int cropx, int cropy, int cropw, int croph, const Color &clr )
{
	const CHudTexture *pArt = HL1_HudArt( pIcon );

	// from screen pixels to the art's own
	float flWidth = (float)pArt->Width() / HL1_IconWidth( pIcon );
	float flHeight = (float)pArt->Height() / HL1_IconHeight( pIcon );

	pArt->DrawSelfCropped( x, y, cropx * flWidth, cropy * flHeight, cropw * flWidth, croph * flHeight, cropw, croph, clr );
}

// This is a bad way to implement HL1 style sprite fonts, but it will work for now

CHL1HudNumbers::CHL1HudNumbers( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	vgui::Panel *pParent = g_pClientMode->GetViewport();
	SetParent( pParent );
}

void CHL1HudNumbers::VidInit( void )
{
	for ( int i = 0; i < 10; i++ )
	{
		char szNumString[ 10 ];

		Q_snprintf( szNumString, sizeof( szNumString ), "number_%d", i );
		icon_digits[ i ] = gHUD.GetIcon( szNumString );
	}
}

int CHL1HudNumbers::GetNumberFontHeight( void )
{
	if ( icon_digits[ 0 ] )
	{
		return HL1_IconHeight( icon_digits[ 0 ] );
	}
	else
	{
		return 0;
	}
}

int CHL1HudNumbers::GetNumberFontWidth( void )
{
	if ( icon_digits[ 0 ] )
	{
		return HL1_IconWidth( icon_digits[ 0 ] );
	}
	else
	{
		return 0;
	}
}

int CHL1HudNumbers::DrawHudNumber( int x, int y, int iNumber, Color &clrDraw )
{
	int iWidth = GetNumberFontWidth();
	int k;

	// there are only three digits to draw
	iNumber = Min( iNumber, 999 );

	if ( iNumber > 0 )
	{
		// SPR_Draw 100's
		if ( iNumber >= 100 )
		{
			k = iNumber / 100;
			HL1_DrawIcon( icon_digits[ k ], x, y, clrDraw );
			x += iWidth;
		}
		else
		{
			x += iWidth;
		}

		// SPR_Draw 10's
		if ( iNumber >= 10 )
		{
			k = ( iNumber % 100 ) / 10;
			HL1_DrawIcon( icon_digits[ k ], x, y, clrDraw );
			x += iWidth;
		}
		else
		{
			x += iWidth;
		}

		// SPR_Draw ones
		k = iNumber % 10;
		HL1_DrawIcon( icon_digits[ k ], x, y, clrDraw );
		x += iWidth;
	}
	else
	{
		// SPR_Draw 100's
		x += iWidth;

		// SPR_Draw 10's
		x += iWidth;

		// SPR_Draw ones
		k = 0;
		HL1_DrawIcon( icon_digits[ k ], x, y, clrDraw );
		x += iWidth;
	}

	return x;
}
