//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_selection.h"
#include "iclientmode.h"
#include "ammodef.h"
#include "input.h"

#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include "hl1_hud_numbers.h"


#define HL1_MAX_WEAPON_SLOTS	5


//-----------------------------------------------------------------------------
// Purpose: hl2 weapon selection hud element
//-----------------------------------------------------------------------------
class CHudWeaponSelection : public CBaseHudWeaponSelection, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHudWeaponSelection, vgui::Panel );

public:
	CHudWeaponSelection(const char *pElementName );

	bool ShouldDraw();

	void CycleToNextWeapon( void );
	void CycleToPrevWeapon( void );

	C_BaseCombatWeapon *GetWeaponInSlot( int iSlot, int iSlotPos );
	void SelectWeaponSlot( int iSlot );
	void ProcessInput( void ) override;

	// attack buttons held last frame
	int m_iHeldAttackButtons = 0;

	C_BaseCombatWeapon	*GetSelectedWeapon( void )
	{ 
		return m_hSelectedWeapon;
	}

	void VidInit( void );
	C_BaseCombatWeapon *GetNextActivePos( int iSlot, int iSlotPos );

protected:
	void Paint();
	void ApplySchemeSettings(vgui::IScheme *pScheme);

private:
	C_BaseCombatWeapon *FindNextWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition);
	C_BaseCombatWeapon *FindPrevWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition);

	bool FastWeaponSwitch( int iWeaponSlot );

	void				DrawAmmoBar( C_BaseCombatWeapon *pWeapon, int x, int y, int nWidth, int nHeight );
	int					DrawBar( int x, int y, int width, int height, float f );

	void SetSelectedWeapon( C_BaseCombatWeapon *pWeapon ) 
	{ 
		m_hSelectedWeapon = pWeapon;
	}

	CHudTexture		*icon_buckets[ HL1_MAX_WEAPON_SLOTS ];
	CHudTexture		*icon_selection;
	Color			m_clrReddish;
	Color			m_clrGreenish;
};

DECLARE_HUDELEMENT( CHudWeaponSelection );

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHudWeaponSelection::CHudWeaponSelection( const char *pElementName ) : CBaseHudWeaponSelection(pElementName), BaseClass(nullptr, "HudWeaponSelection")
{
	vgui::Panel *pParent = g_pClientMode->GetViewport();
	SetParent( pParent );
}

void CHudWeaponSelection::VidInit()
{
	Reset();

	for ( int i = 0; i < HL1_MAX_WEAPON_SLOTS; i++ )
	{
		char szNumString[ 10 ];

		sprintf( szNumString, "bucket%d", i );
		icon_buckets[ i ] = gHUD.GetIcon( szNumString );
	}
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the panel should draw
//-----------------------------------------------------------------------------
bool CHudWeaponSelection::ShouldDraw()
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
	{
		if ( IsInSelectionMode() )
		{
			HideSelection();
		}
		return false;
	}

	bool bret = CBaseHudWeaponSelection::ShouldDraw();
	if ( !bret )
		return false;

	return ( m_bSelectionVisible ) ? true : false;
}

//-------------------------------------------------------------------------
// Purpose: draws the selection area
//-------------------------------------------------------------------------
void CHudWeaponSelection::Paint()
{
	if (!ShouldDraw())
		return;

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	// find and display our current selection
	C_BaseCombatWeapon *pSelectedWeapon = GetSelectedWeapon();
	if ( !pSelectedWeapon )
		return;

	int iActiveSlot = (pSelectedWeapon ? pSelectedWeapon->GetSlot() : -1);

	const int iScale = HL1HudScale();
	int xpos = 10 * iScale;

	// iterate over all the weapon slots
	for ( int i = 0; i < HL1_MAX_WEAPON_SLOTS; i++ )
	{
		int nWidth;
		int r1, g1, b1, a1;

		(gHUD.m_clrYellowish).GetColor( r1, g1, b1, a1 );

		int ypos = 10 * iScale;
		HL1DrawHudIcon( icon_buckets[ i ], xpos, ypos, Color( r1, g1, b1, 255 ) );
		
		ypos = ( icon_buckets[ i ]->Height() * HL1HudScale() ) + 10 * iScale;

		if ( i == iActiveSlot )
		{
			bool bFirstItem = true;
			nWidth = ( icon_buckets[ i ]->Width() * HL1HudScale() );

			for ( int slotpos = 0; slotpos < MAX_WEAPON_POSITIONS; slotpos++ )
			{
				C_BaseCombatWeapon *pWeapon = GetWeaponInSlot( i, slotpos );
				if ( !pWeapon || !pWeapon->GetSpriteActive() )
					continue;

				// icons use old system, drawing in screen space
				if ( pWeapon->GetSpriteActive() )
				{
					int r, g, b, a;

					(gHUD.m_clrYellowish).GetColor( r, g, b, a );

					if (pWeapon == pSelectedWeapon)
					{
						HL1DrawHudIcon( pWeapon->GetSpriteActive(), xpos, ypos, Color( r, g, b, a ) );

						if ( !icon_selection )
						{
							icon_selection = gHUD.GetIcon( "selection" );
						}

						if ( icon_selection )
						{
							HL1DrawHudIcon( icon_selection, xpos, ypos, Color( r, g, b, a ) );
						}
					}
					else
					{
						if ( pWeapon->HasAmmo() )
						{
							a = 192;
						}
						else
						{
							m_clrReddish.GetColor( r, g, b, a );
							a = 128;
						}

						if ( pWeapon->GetSpriteInactive() )
						{
							HL1DrawHudIcon( pWeapon->GetSpriteInactive(), xpos, ypos, Color( r, g, b, a ) );
						}
					}
				}

				// Draw Ammo Bar
				DrawAmmoBar( pWeapon, xpos + 10 * iScale, ypos, 20 * iScale, 4 * iScale );

				ypos += ( pWeapon->GetSpriteActive()->Height() * HL1HudScale() ) + 5 * iScale;

				if ( bFirstItem )
				{
					nWidth		= ( pWeapon->GetSpriteActive()->Width() * HL1HudScale() );
					bFirstItem	= false;
				}
			}
		}
		else
		{
			// Draw Row of weapons.
			for ( int iPos = 0; iPos < MAX_WEAPON_POSITIONS; iPos++ )
			{
				int r2, g2, b2, a2;
				C_BaseCombatWeapon *pWeapon = GetWeaponInSlot( i, iPos );
				
				if ( !pWeapon )
					continue;

				if ( pWeapon->HasAmmo() )
				{
					(gHUD.m_clrYellowish).GetColor( r2, g2, b2, a2 );
					a2 = 128;
				}
				else
				{
					m_clrReddish.GetColor( r2, g2, b2, a2 );
					a2 = 96;
				}

				Color clrBox( r2, g2, b2, a2  );
				vgui::surface()->DrawSetColor( clrBox );
				vgui::surface()->DrawFilledRect( xpos, ypos, xpos + ( icon_buckets[ i ]->Width() * HL1HudScale() ), ypos + ( icon_buckets[ i ]->Height() * HL1HudScale() ) );

				ypos += ( icon_buckets[ i ]->Height() * HL1HudScale() ) + 5 * iScale;
			}

			nWidth = ( icon_buckets[ i ]->Width() * HL1HudScale() );
		}

		// advance position
		xpos += nWidth + 5 * iScale;
	}
}

void CHudWeaponSelection::DrawAmmoBar( C_BaseCombatWeapon *pWeapon, int x, int y, int nWidth, int nHeight )
{
	if ( pWeapon->GetPrimaryAmmoType() != -1 )
	{
		C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();

		int nAmmoCount = pPlayer->GetAmmoCount( pWeapon->GetPrimaryAmmoType() );
		if ( !nAmmoCount )
			return;

		float flPct = (float)nAmmoCount / (float)GetAmmoDef()->MaxCarry( pWeapon->GetPrimaryAmmoType() );
		
		x = DrawBar( x, y, nWidth, nHeight, flPct );

		// Do we have secondary ammo too?
		if ( pWeapon->GetSecondaryAmmoType() != -1 )
		{
			flPct = (float)pPlayer->GetAmmoCount( pWeapon->GetSecondaryAmmoType() ) / (float)GetAmmoDef()->MaxCarry( pWeapon->GetSecondaryAmmoType() );

			x += 5 * HL1HudScale(); //!!!

			DrawBar( x, y, nWidth, nHeight, flPct );
		}
	}
}

int CHudWeaponSelection::DrawBar( int x, int y, int nWidth, int nHeight, float flPct )
{
	Color clrBar;
	int r, g, b, a;

	if ( flPct < 0 )
	{
		flPct = 0;
	}
	else if ( flPct > 1 )
	{
		flPct = 1;
	}

	if ( flPct )
	{
		int nBarWidth = flPct * nWidth;

		// Always show at least one pixel if we have ammo.
		if (nBarWidth <= 0)
			nBarWidth = 1;

		m_clrGreenish.GetColor( r, g, b, a );

		clrBar.SetColor( r, g, b, 255  );
		vgui::surface()->DrawSetColor( clrBar );
		vgui::surface()->DrawFilledRect( x, y, x + nBarWidth, y + nHeight );

		x += nBarWidth;
		nWidth -= nBarWidth;
	}

	(gHUD.m_clrYellowish).GetColor( r, g, b, a );

	clrBar.SetColor( r, g, b, 128  );
	vgui::surface()->DrawSetColor( clrBar );
	vgui::surface()->DrawFilledRect( x, y, x + nWidth, y + nHeight );

	return ( x + nWidth );
}

//-----------------------------------------------------------------------------
// Purpose: hud scheme settings
//-----------------------------------------------------------------------------
void CHudWeaponSelection::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetPaintBackgroundEnabled(false);

	// set our size
	int screenWide, screenTall;
	int x, y;
	GetPos(x, y);
	GetHudSize(screenWide, screenTall);
	SetBounds(0, y, screenWide, screenTall - y);

	m_clrReddish	= pScheme->GetColor( "Reddish", Color( 255, 16, 16, 255 ) );
	m_clrGreenish	= pScheme->GetColor( "Greenish", Color( 0, 160, 0, 255 ) /*Color( 255, 16, 16, 255 )*/ );
}

//-----------------------------------------------------------------------------
// Purpose: Returns the next available weapon item in the weapon selection
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::FindNextWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition)
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return nullptr;

	C_BaseCombatWeapon *pNextWeapon = nullptr;

	// search all the weapons looking for the closest next
	int iLowestNextSlot = HL1_MAX_WEAPON_SLOTS;
	int iLowestNextPosition = MAX_WEAPON_POSITIONS;
	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		C_BaseCombatWeapon *pWeapon = pPlayer->GetWeapon(i);
		if ( !pWeapon )
			continue;

		if ( pWeapon->CanBeSelected() )
		{
			int weaponSlot = pWeapon->GetSlot(), weaponPosition = pWeapon->GetPosition();

			// see if this weapon is further ahead in the selection list
			if ( weaponSlot > iCurrentSlot || (weaponSlot == iCurrentSlot && weaponPosition > iCurrentPosition) )
			{
				// see if this weapon is closer than the current lowest
				if ( weaponSlot < iLowestNextSlot || (weaponSlot == iLowestNextSlot && weaponPosition < iLowestNextPosition) )
				{
					iLowestNextSlot = weaponSlot;
					iLowestNextPosition = weaponPosition;
					pNextWeapon = pWeapon;
				}
			}
		}
	}

	return pNextWeapon;
}

//-----------------------------------------------------------------------------
// Purpose: Returns the prior available weapon item in the weapon selection
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::FindPrevWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition)
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return nullptr;

	C_BaseCombatWeapon *pPrevWeapon = nullptr;

	// search all the weapons looking for the closest next
	int iLowestPrevSlot = -1;
	int iLowestPrevPosition = -1;
	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		C_BaseCombatWeapon *pWeapon = pPlayer->GetWeapon(i);
		if ( !pWeapon )
			continue;

		if ( pWeapon->CanBeSelected() )
		{
			int weaponSlot = pWeapon->GetSlot(), weaponPosition = pWeapon->GetPosition();

			// see if this weapon is further ahead in the selection list
			if ( weaponSlot < iCurrentSlot || (weaponSlot == iCurrentSlot && weaponPosition < iCurrentPosition) )
			{
				// see if this weapon is closer than the current lowest
				if ( weaponSlot > iLowestPrevSlot || (weaponSlot == iLowestPrevSlot && weaponPosition > iLowestPrevPosition) )
				{
					iLowestPrevSlot = weaponSlot;
					iLowestPrevPosition = weaponPosition;
					pPrevWeapon = pWeapon;
				}
			}
		}
	}

	return pPrevWeapon;
}

//-----------------------------------------------------------------------------
// Purpose: Moves the selection to the next item in the menu
//-----------------------------------------------------------------------------
void CHudWeaponSelection::CycleToNextWeapon( void )
{
	// Get the local player.
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	C_BaseCombatWeapon *pNextWeapon = nullptr;
	if ( IsInSelectionMode() )
	{
		// find the next selection spot
		C_BaseCombatWeapon *pWeapon = GetSelectedWeapon();
		if ( !pWeapon )
			return;

		pNextWeapon = FindNextWeaponInWeaponSelection( pWeapon->GetSlot(), pWeapon->GetPosition() );
	}
	else
	{
		// open selection at the current place
		pNextWeapon = pPlayer->GetActiveWeapon();
		if ( pNextWeapon )
		{
			pNextWeapon = FindNextWeaponInWeaponSelection( pNextWeapon->GetSlot(), pNextWeapon->GetPosition() );
		}
	}

	if ( !pNextWeapon )
	{
		// wrap around back to start
		pNextWeapon = FindNextWeaponInWeaponSelection(-1, -1);
	}

	if ( pNextWeapon )
	{
		SetSelectedWeapon( pNextWeapon );

		// with hud_fastswitch the base command handler selects it and closes the menu
		if ( !IsInSelectionMode() )
		{
			OpenSelection();
		}

		// Play the "cycle to next weapon" sound
		pPlayer->EmitSound( "Player.WeaponSelectionMoveSlot" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Moves the selection to the previous item in the menu
//-----------------------------------------------------------------------------
void CHudWeaponSelection::CycleToPrevWeapon( void )
{
	// Get the local player.
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	C_BaseCombatWeapon *pNextWeapon = nullptr;
	if ( IsInSelectionMode() )
	{
		// find the next selection spot
		C_BaseCombatWeapon *pWeapon = GetSelectedWeapon();
		if ( !pWeapon )
			return;

		pNextWeapon = FindPrevWeaponInWeaponSelection( pWeapon->GetSlot(), pWeapon->GetPosition() );
	}
	else
	{
		// open selection at the current place
		pNextWeapon = pPlayer->GetActiveWeapon();
		if ( pNextWeapon )
		{
			pNextWeapon = FindPrevWeaponInWeaponSelection( pNextWeapon->GetSlot(), pNextWeapon->GetPosition() );
		}
	}

	if ( !pNextWeapon )
	{
		// wrap around back to end of weapon list
		pNextWeapon = FindPrevWeaponInWeaponSelection( HL1_MAX_WEAPON_SLOTS, MAX_WEAPON_POSITIONS );
	}

	if ( pNextWeapon )
	{
		SetSelectedWeapon( pNextWeapon );

		// with hud_fastswitch the base command handler selects it and closes the menu
		if ( !IsInSelectionMode() )
		{
			OpenSelection();
		}

		// Play the "cycle to next weapon" sound
		pPlayer->EmitSound( "Player.WeaponSelectionMoveSlot" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: returns the weapon in the specified slot
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::GetWeaponInSlot( int iSlot, int iSlotPos )
{
	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	if ( !player )
		return nullptr;

	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		C_BaseCombatWeapon *pWeapon = player->GetWeapon(i);
		
		if ( !pWeapon )
			continue;

		if ( pWeapon->GetSlot() == iSlot && pWeapon->GetPosition() == iSlotPos )
			return pWeapon;
	}

	return nullptr;
}


//-----------------------------------------------------------------------------
// Purpose: Selects the menu's weapon on attack
//-----------------------------------------------------------------------------
void CHudWeaponSelection::ProcessInput( void )
{
	const int iAttack = gHUD.m_iKeyBits & ( IN_ATTACK | IN_ATTACK2 );
	const bool bAlreadyHeld = ( iAttack & m_iHeldAttackButtons ) != 0;
	m_iHeldAttackButtons = iAttack;

	// the base swallows attack until it is released, which is only wanted for a
	// click on the menu, not for a button that was already held to keep firing
	if ( bAlreadyHeld && IsInSelectionMode() && IsWeaponSelectable() )
	{
		SelectWeapon();
		return;
	}

	CBaseHudWeaponSelection::ProcessInput();
}

//-----------------------------------------------------------------------------
// Purpose: Moves selection to the specified slot
//-----------------------------------------------------------------------------
void CHudWeaponSelection::SelectWeaponSlot( int iSlot )
{
	// iSlot is one higher than it should be, since it's the number key, not the 0-based index into the weapons
	--iSlot;

	// Get the local player.
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	// Don't try and read past our possible number of slots
	if ( iSlot > HL1_MAX_WEAPON_SLOTS )
		return;
	
	// Make sure the player's allowed to switch weapons
	if ( pPlayer->IsAllowedToSwitchWeapons() == false )
		return;

	// do a fast switch if set and there's nothing to choose between
	if ( hud_fastswitch.GetBool() && FastWeaponSwitch( iSlot ) )
		return;

	int slotPos = 0;
	C_BaseCombatWeapon *pActiveWeapon = GetSelectedWeapon();

	// start later in the list
	if ( IsInSelectionMode() && pActiveWeapon && pActiveWeapon->GetSlot() == iSlot )
	{
		slotPos = pActiveWeapon->GetPosition() + 1;
	}

	// find the weapon in this slot
	pActiveWeapon = GetNextActivePos( iSlot, slotPos );
	if ( !pActiveWeapon )
	{
		pActiveWeapon = GetNextActivePos( iSlot, 0 );
	}
	
	if ( pActiveWeapon )
	{
		SetSelectedWeapon( pActiveWeapon );
		
		if ( !IsInSelectionMode() )
		{
			// open the weapon selection
			OpenSelection();
		}
	}

	pPlayer->EmitSound( "Player.WeaponSelectionMoveSlot" );
}

//-----------------------------------------------------------------------------
// Purpose: Switches straight to the weapon if it's the only one in the slot
//-----------------------------------------------------------------------------
bool CHudWeaponSelection::FastWeaponSwitch( int iWeaponSlot )
{
	// already browsing this slot
	C_BaseCombatWeapon *pSelected = GetSelectedWeapon();
	if ( IsInSelectionMode() && pSelected && pSelected->GetSlot() == iWeaponSlot )
		return false;

	C_BaseCombatWeapon *pWeapon = GetNextActivePos( iWeaponSlot, 0 );
	if ( !pWeapon || GetNextActivePos( iWeaponSlot, pWeapon->GetPosition() + 1 ) )
		return false;

	// select the new weapon
	::input->MakeWeaponSelection( pWeapon );

	if ( IsInSelectionMode() )
	{
		m_hSelectedWeapon = nullptr;
		HideSelection();
	}

	return true;
}

C_BaseCombatWeapon *CHudWeaponSelection::GetNextActivePos( int iSlot, int iSlotPos )
{
	if ( iSlot >= HL1_MAX_WEAPON_SLOTS )
		return nullptr;

	return CBaseHudWeaponSelection::GetNextActivePos( iSlot, iSlotPos );
}
