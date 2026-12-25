//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_HL1_PLAYER_H
#define C_HL1_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "c_baseplayer.h"
#include "hl1/hl1_player_shared.h"


#define CHL1_Player C_HL1_Player

class C_HL1_Player : public C_BasePlayer
{
public:
	virtual void	GetStepSoundVelocities( float *velwalk, float *velrun );
	DECLARE_CLASS( C_HL1_Player, C_BasePlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_HL1_Player();
	~C_HL1_Player();

	// singleplayer animation; C_HL1MP_Player overrides these with its own
	virtual const QAngle&	GetRenderAngles();
	virtual void			PostDataUpdate( DataUpdateType_t updateType );
	virtual void			UpdateClientSideAnimation();
	virtual void			StandardBlendingRules( CStudioHdr *hdr, Vector pos[], Quaternion q[], float currentTime, int boneMask );
	virtual void			SetAnimation( PLAYER_ANIM playerAnim );
	virtual void			DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );
	void					EjectWorldCasing( void );
	virtual void			FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );

	bool IsPullingObject() { return m_bIsPullingObject; }

	CNetworkVar( bool, m_bHasLongJump );
	CNetworkVar( int, m_nFlashBattery );
	CNetworkVar( bool, m_bIsPullingObject );

	CNetworkVar( float, m_flStartCharge );
	CNetworkVar( float, m_flAmmoStartCharge );
	CNetworkVar( float, m_flPlayAftershock );
	CNetworkVar( float, m_flNextAmmoBurn );	// while charging, when to absorb another unit of player's ammo?

private:
	C_HL1_Player( const C_HL1_Player & );

	IHL1MPPlayerAnimState *m_pSPAnimState;
	
};

inline C_HL1_Player *ToHL1Player( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return nullptr;

	return dynamic_cast<C_HL1_Player*>( pEntity );
}

#endif //C_HL1_PLAYER_H