//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#ifndef C_HL1_PLAYER_H
#define C_HL1_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "c_baseplayer.h"

#define CHL1_Player C_HL1_Player

class IHL1MPPlayerAnimState;

class C_HL1_Player : public C_BasePlayer
{
public:
	DECLARE_CLASS( C_HL1_Player, C_BasePlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_HL1_Player();
	~C_HL1_Player();

	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual void CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov );

	virtual const QAngle &GetRenderAngles();
	virtual const Vector &GetRenderOrigin();
	virtual void UpdateClientSideAnimation();
	virtual void AccumulateLayers( IBoneSetup &boneSetup, Vector pos[], Quaternion q[], float currentTime );

	bool IsPullingObject() { return m_bIsPullingObject; }

	bool m_bAnimSwimming;

	CNetworkVar( bool, m_bHasLongJump );
	CNetworkVar( int, m_nFlashBattery );
	CNetworkVar( bool, m_bIsPullingObject );

private:
	C_HL1_Player( const C_HL1_Player & );

	IHL1MPPlayerAnimState *m_pAnimState;
	QAngle m_angNetEyeAngles;
	CInterpolatedVar<QAngle> m_iv_angNetEyeAngles;
	// from the server, and the values last acted on
	int m_nFireEvents, m_nReloadEvents, m_nJumpEvents, m_nLongJumpEvents;
	int m_nSeenEvents[4];
public:
	float m_flAnimTorsoYaw;
private:

	QAngle m_angRender;
	Vector m_vecRenderOrigin;
	// the death animation, from the server
	int m_nDeathSequence;
	int m_nAnimRestart;
	// local clock for it
	int m_nLastAnimRestart;
	float m_flDeathStartTime;

};

// Half-Life's view bob, which moves both the camera and the view model
float HL1_CalcBob( C_BasePlayer *pPlayer );

inline C_HL1_Player *ToHL1Player( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return dynamic_cast<C_HL1_Player*>( pEntity );
}

#endif //C_HL1_PLAYER_H