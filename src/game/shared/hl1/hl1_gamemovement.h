//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#ifndef C_HL1_GAMEMOVEMENT_H
#define C_HL1_GAMEMOVEMENT_H
#ifdef _WIN32
#pragma once
#endif

#ifdef CLIENT_DLL
	#include "hl1/hl1_c_player.h"
	class CHL1_Player;
	#define CHL1_Player C_HL1_Player
#else
	#include "hl1_player.h"
#endif

#define PLAYER_LONGJUMP_SPEED 350 // how fast we longjump

class CHL1GameMovement : public CGameMovement
{
public:
	DECLARE_CLASS( CHL1GameMovement, CGameMovement );

	virtual bool CheckJumpButton( void );

protected:
	virtual void DecayPunchAngle( void );

	CHL1_Player *m_pHL1Player;
};

#endif //C_HL1_GAMEMOVEMENT_H