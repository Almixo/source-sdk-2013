//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "iclientmode.h"
#include "hl1_hud_numbers.h"


static ConVar hud_scale( "hud_scale", "0", FCVAR_ARCHIVE, "Size of the HUD sprites, 0 picks by resolution", true, 0, true, 4 );

//-----------------------------------------------------------------------------
// Purpose: The same steps as the anniversary's sprite sets
//-----------------------------------------------------------------------------
int HL1HudScale( void )
{
	if ( hud_scale.GetInt() > 0 )
		return hud_scale.GetInt();

	if ( ScreenWidth() > 2560 && ScreenHeight() > 1600 )
		return 3;

	if ( ScreenWidth() >= 1280 && ScreenHeight() > 720 )
		return 2;

	return 1;
}

void HL1DrawHudIcon( const CHudTexture *pIcon, int x, int y, const Color &clr )
{
	const int iScale = HL1HudScale();
	pIcon->DrawSelf( x, y, pIcon->Width() * iScale, pIcon->Height() * iScale, clr );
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
		// default
		char szNumString[ 14 ];

		sprintf( szNumString, "number_%d", i );
		icon_digits[ i ] = gHUD.GetIcon( szNumString );

		// ammo
		sprintf( szNumString, "ammo_number_%d", i );
		icon_ammo_digits[ i ] = gHUD.GetIcon( szNumString );

		// no separate ammo font in the content, use the default one
		if ( !icon_ammo_digits[ i ] )
			icon_ammo_digits[ i ] = icon_digits[ i ];
	}
}


int CHL1HudNumbers::GetNumberFontHeight( bool bAmmo )
{
	CHudTexture *pDigit = bAmmo ? icon_ammo_digits[ 0 ] : icon_digits[ 0 ];
	return pDigit ? pDigit->Height() * HL1HudScale() : 0;
}


int CHL1HudNumbers::GetNumberFontWidth( bool bAmmo )
{
	CHudTexture *pDigit = bAmmo ? icon_ammo_digits[ 0 ] : icon_digits[ 0 ];
	return pDigit ? pDigit->Width() * HL1HudScale() : 0;
}


int CHL1HudNumbers::DrawHudNumber( int x, int y, int iNumber, Color &clrDraw, bool bAmmo )
{
	//int iWidth = bAmmo ? GetNumberFontWidth( true ) : GetNumberFontWidth();
	int iWidth = bAmmo ? GetNumberFontWidth( true ) : GetNumberFontWidth();
	const int iTall = GetNumberFontHeight( bAmmo );
	int k;

	CHudTexture *digit[ 10 ];
	//*digit = bAmmo ? *icon_ammo_digits : *icon_digits;
	memcpy( digit, bAmmo ? icon_ammo_digits : icon_digits, sizeof digit );

	// only three digits are drawn
	iNumber = Min( iNumber, 999 );

	if ( iNumber > 0 )
	{
		// SPR_Draw 100's
		if ( iNumber >= 100 )
		{
			k = iNumber / 100;
			digit[ k ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
			x += iWidth;
		}
		else
		{
			digit[ 0 ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
			x += iWidth;
		}

		// SPR_Draw 10's
		if ( iNumber >= 10 )
		{
			k = ( iNumber % 100 ) / 10;
			digit[ k ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
			x += iWidth;
		}
		else
		{
			digit[ 0 ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
			x += iWidth;
		}

		// SPR_Draw ones
		k = iNumber % 10;
		digit[ k ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
		x += iWidth;
	}
	else
	{
		//// SPR_Draw 100's
		//x += iWidth;

		//// SPR_Draw 10's
		//x += iWidth;

		//// SPR_Draw ones
		//k = 0;

		// Draw zeroes
		k = 0;

		digit[ k ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
		x += iWidth;

		digit[ k ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
		x += iWidth;

		digit[ k ]->DrawSelf( x, y, iWidth, iTall, clrDraw );
		x += iWidth;
	}

	return x;
}
