//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================// 

#ifndef HL1MP_PLAYER_H
#define HL1MP_PLAYER_H
#pragma once

#include "basemultiplayerplayer.h"
#include "hl1/hl1_player_shared.h"
#include "hl1_player.h"
#include "takedamageinfo.h"
#include "ilagcompensationmanager.h"
#include "hl1/hl1mp_weaponbox.h"

//=============================================================================
// >> HL1MP_Player
//=============================================================================
class CHL1MP_Player : public CHL1_Player
{
	DECLARE_CLASS( CHL1MP_Player, CHL1_Player );
	DECLARE_SERVERCLASS( );
public:
	CHL1MP_Player( );
	~CHL1MP_Player( void );

	void Spawn( void );
	void PostThink( void );
	void PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper );
	void Event_Killed( const CTakeDamageInfo &info );
	void DetonateSatchelCharges( void );
	void PackDeadPlayerItems( );
	void GibOnNextDeath( void ) { m_bGibOnDeath = true; }
	void FireBullets( const FireBulletsInfo_t &info );
	void GiveDefaultItems( );

	/*void SetupVisibility( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize );*/
	
	void CreateRagdollEntity( void );
	void UpdateOnRemove( void );
	bool BecomeRagdollOnClient( const Vector &force ) { return true; };
	void CreateCorpse( void );

	void SetAnimation( PLAYER_ANIM playerAnim );
	void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );

	void SetPlayerModel( void );
	void ModelSettingChanged( void );

	bool BumpWeapon( CBaseCombatWeapon *pWeapon );

	bool StartObserverMode( int mode ) { return false; }

private:
	CNetworkHandle( CBaseEntity, m_hRagdoll );
	CNetworkVar( int, m_iSpawnInterpCounter );
	CNetworkQAngle( m_angEyeAngles );

	IHL1MPPlayerAnimState*		m_PlayerAnimState;
	int							m_nLastCmdButtons;
	float						m_flNextModelChangeTime;
	bool						m_bGibOnDeath;

	void SetModelCvar( const char *pszName );
	void RequestTeam( const char *pszTeam, const char *pszCurrentModel );
	void GibPlayer( void );
};

inline CHL1MP_Player *ToHL1MPPlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer( ) )
		return nullptr;

	return dynamic_cast< CHL1MP_Player* >( pEntity );
}


#endif //HL1MP_PLAYER_H
