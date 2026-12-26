//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef HL1_HUD_NUMBERS_H
#define HL1_HUD_NUMBERS_H
#ifdef _WIN32
#pragma once
#endif


#include <vgui_controls/Panel.h>


// how much the HUD sprites are enlarged, picked from the resolution like
// Half-Life's 25th anniversary update
int HL1HudScale( void );

// a HUD sprite at that size
void HL1DrawHudIcon( const CHudTexture *pIcon, int x, int y, const Color &clr );

class CHL1HudNumbers : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHL1HudNumbers, vgui::Panel );

public:
	CHL1HudNumbers( vgui::Panel *parent, const char *name );
	void	VidInit( void );

protected:
	int		DrawHudNumber( int x, int y, int iNumber, Color &clrDraw, bool bAmmo = false );
	int		GetNumberFontHeight( bool bAmmo = false );
	int		GetNumberFontWidth( bool bAmmo = false );

private:
	CHudTexture *icon_digits[ 10 ];
	CHudTexture *icon_ammo_digits[ 10 ];
};


#endif // HL1_HUD_NUMBERS_H
