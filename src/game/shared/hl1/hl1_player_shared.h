//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Multiplayer player animation, run by both the server and the client
//			so that the hitboxes match what is drawn
//
//=============================================================================//

#ifndef HL1_PLAYER_SHARED_H
#define HL1_PLAYER_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "base_playeranimstate.h"

#if defined( CLIENT_DLL )
#define CHL1_Player C_HL1_Player	//FIXME: Lovely naming job between server and client here...
#include "hl1_c_player.h"
#else
#include "hl1_player.h"
#endif

enum PlayerAnimEvent_t
{
	PLAYERANIMEVENT_FIRE_GUN = 0,
	PLAYERANIMEVENT_JUMP,
	PLAYERANIMEVENT_LONG_JUMP,
	PLAYERANIMEVENT_RELOAD,

	PLAYERANIMEVENT_COUNT
};

class IHL1MPPlayerAnimState : virtual public IPlayerAnimState
{
public:
	virtual void DoAnimationEvent( PlayerAnimEvent_t event ) = 0;
};

IHL1MPPlayerAnimState* CreatePlayerAnimState( CHL1_Player *pPlayer );

// Puts the legs' own pose back under whatever the layers did to them. Models with
// no bone controllers (models/player.mdl) also get their spine turned.
void HL1_PoseLegs( CStudioHdr *pStudioHdr, Vector pos[], Quaternion q[],
	const Vector vecLegPos[], const Quaternion angLegRot[], float flTorsoYaw );

#endif // HL1_PLAYER_SHARED_H
