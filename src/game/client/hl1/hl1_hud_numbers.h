//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#ifndef HL1_HUD_NUMBERS_H
#define HL1_HUD_NUMBERS_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>

// The HUD art is drawn 1, 2 or 3 times its 640x480 size, as in Half-Life's 25th anniversary update
int				HL1_HudScale( void );

// an icon's sharper art at the current scale, or the icon itself
CHudTexture		*HL1_HudArt( CHudTexture *pIcon );
const CHudTexture	*HL1_HudArt( const CHudTexture *pIcon );

// size and drawing at the current scale. The crop is in screen pixels
int				HL1_IconWidth( const CHudTexture *pIcon );
int				HL1_IconHeight( const CHudTexture *pIcon );
void			HL1_DrawIcon( const CHudTexture *pIcon, int x, int y, const Color &clr );
void			HL1_DrawIconCropped( const CHudTexture *pIcon, int x, int y, int cropx, int cropy, int cropw, int croph, const Color &clr );

class CHL1HudNumbers : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHL1HudNumbers, vgui::Panel );

public:
	CHL1HudNumbers( vgui::Panel *parent, const char *name );
	void	VidInit( void );

protected:
	int		DrawHudNumber( int x, int y, int iNumber, Color &clrDraw );
	int		GetNumberFontHeight( void );
	int		GetNumberFontWidth( void );

	// top of the number row along the bottom of a panel nTall high
	int		GetNumberRowY( int nTall ) { return nTall - (int)( GetNumberFontHeight() * 1.3f ); }
	// top of an icon sitting level with numbers drawn at y
	int		GetIconY( const CHudTexture *pIcon, int y ) { return y + ( GetNumberFontHeight() - HL1_IconHeight( pIcon ) ) / 2; }

private:
	CHudTexture *icon_digits[ 10 ];
};

#endif // HL1_HUD_NUMBERS_H
