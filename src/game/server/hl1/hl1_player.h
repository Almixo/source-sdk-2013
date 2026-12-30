//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#ifndef HL1_PLAYER_H
#define HL1_PLAYER_H
#pragma once

#include "player.h"

extern int TrainSpeed( int iSpeed, int iMax );
extern void CopyToBodyQue( CBaseAnimating *pCorpse );

enum HL1PlayerPhysFlag_e
{
	// 1 -- 5 are used by enum PlayerPhysFlag_e in player.h

	PFLAG_ONBARNACLE	= ( 1<<6 )		// player is hanging from the barnacle
};

class IPhysicsPlayerController;

//=============================================================================
//=============================================================================
class CSuitPowerDevice
{
public:
	CSuitPowerDevice( int bitsID, float flDrainRate ) { m_bitsDeviceID = bitsID; m_flDrainRate = flDrainRate; }
private:
	int		m_bitsDeviceID;	// tells what the device is. DEVICE_SPRINT, DEVICE_FLASHLIGHT, etc. BITMASK!!!!!
	float	m_flDrainRate;	// how quickly does this device deplete suit power? ( percent per second )

public:
	int		GetDeviceID( void ) const { return m_bitsDeviceID; }
	float	GetDeviceDrainRate( void ) const { return m_flDrainRate; }
};

//=============================================================================
// >> HL1_PLAYER
//=============================================================================
// Status bar (original player.h): text and target info shown under the crosshair
#define MAX_ID_RANGE			2048
#define SBAR_STRING_SIZE		128
enum
{
	SBAR_ID_TARGETNAME = 1,
	SBAR_ID_TARGETHEALTH,
	SBAR_ID_TARGETARMOR,
	SBAR_END,
};

class IHL1MPPlayerAnimState;

class CHL1_Player : public CBasePlayer
{
	DECLARE_CLASS( CHL1_Player, CBasePlayer );
	DECLARE_SERVERCLASS();

	// Each client runs its own copy of the anim state, so only death is picked here
	virtual void SetAnimation( PLAYER_ANIM playerAnim );
	CNetworkVar( int, m_nDeathSequence );
	CNetworkVar( int, m_nAnimRestart );	// bumped each time the death animation starts

	IHL1MPPlayerAnimState *m_pAnimState;
	CNetworkQAngle( m_angAnimEyeAngles );	// the server's model angles follow the feet
	CNetworkVar( int, m_nFireEvents );		// each bumped when it happens
	CNetworkVar( int, m_nReloadEvents );
	CNetworkVar( int, m_nJumpEvents );
	CNetworkVar( int, m_nLongJumpEvents );
public:
	CNetworkVar( bool, m_bAnimSwimming );
	float m_flNextTeamChangeTime;		// so team and model changes can't be spammed
	float m_flNextModelChangeTime;
	float m_flAnimTorsoYaw;
	virtual void PostThink( void );
	virtual void GetSkeleton( CStudioHdr *pStudioHdr, Vector pos[], Quaternion q[], int boneMask );

	DECLARE_DATADESC();

	CHL1_Player();
	~CHL1_Player( void );

	static CHL1_Player *CreatePlayer( const char *className, edict_t *ed )
	{
		CHL1_Player::s_PlayerEdict = ed;
		return (CHL1_Player*)CreateEntityByName( className );
	}

	void		CreateCorpse( void ) { CopyToBodyQue( this ); };

	void		Precache( void );
	void		Spawn( void );
	void		Event_Killed( const CTakeDamageInfo &info );
	virtual void	PackDeadPlayerItems( void );
	virtual bool	BumpWeapon( CBaseCombatWeapon *pWeapon );
	virtual void	FireBullets( const FireBulletsInfo_t &info );
	virtual bool	WantsLagCompensationOnEntity( const CBasePlayer *pPlayer, const CUserCmd *pCmd, const CBitVec<MAX_EDICTS> *pEntityTransmitBits ) const;
	virtual void	Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget = NULL, const Vector *pVelocity = NULL );
	void		CheatImpulseCommands( int iImpulse );
	void		PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper );
	void		UpdateClientData( void );
	void		UpdateStatusBar( void );
	void		OnSave( IEntitySaveUtils *pUtils );

	void		CheckTimeBasedDamage( void );

	// from cbasecombatcharacter
	void		InitVCollision( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity );

	Class_T		Classify ( void );
	Class_T		m_nControlClass;			// Class when player is controlling another entity

	// from CBasePlayer
	void				SetupVisibility( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize );

	// Aiming heuristics accessors
	float		GetIdleTime( void ) const { return ( m_flIdleTime - m_flMoveTime ); }
	float		GetMoveTime( void ) const { return ( m_flMoveTime - m_flIdleTime ); }
	float		GetLastDamageTime( void ) const { return m_flLastDamageTime; }
	bool		IsDucking( void ) const { return !!( GetFlags() & FL_DUCKING ); }

	int			OnTakeDamage( const CTakeDamageInfo &info );
	int			OnTakeDamage_Alive( const CTakeDamageInfo &info );
	void		FindMissTargets( void );
	bool		GetMissPosition( Vector *position );

	void		OnDamagedByExplosion( const CTakeDamageInfo &info ) { };
	void		PlayerPickupObject( CBasePlayer *pPlayer, CBaseEntity *pObject );

	virtual void CreateViewModel( int index /*=0*/ );

	virtual CBaseEntity	*GiveNamedItem( const char *pszName, int iSubType = 0 );

	virtual void OnRestore( void );

	bool		IsPullingObject() { return m_bIsPullingObject; }
	void		StartPullingObject( CBaseEntity *pObject );
	void		StopPullingObject();
	void		UpdatePullingObject();

protected:
	void		PreThink( void );
	bool		HandleInteraction( int interactionType, void *data, CBaseCombatCharacter* sourceEnt );

private:
	// Status bar state (original player.h m_SbarString0 / m_izSBarState)
	char		m_SbarString0[SBAR_STRING_SIZE];
	char		m_SbarString1[SBAR_STRING_SIZE];
	int			m_izSBarState[SBAR_END];
	float		m_flStatusBarDisappearDelay;
	float		m_flNextSBarUpdateTime;

	Vector		m_vecMissPositions[16];
	int			m_nNumMissPositions;

	// Aiming heuristics code
	float		m_flIdleTime;		//Amount of time we've been motionless
	float		m_flMoveTime;		//Amount of time we've been in motion
	float		m_flLastDamageTime;	//Last time we took damage
	float		m_flTargetFindTime;

	EHANDLE					m_hPullObject;
	IPhysicsConstraint		*m_pPullConstraint;

public:

	// Flashlight Device
	int			FlashlightIsOn( void );
	void		FlashlightTurnOn( void );
	void		FlashlightTurnOff( void );
	float		m_flFlashLightTime;			// Time until next battery draw/Recharge
	CNetworkVar( int, m_nFlashBattery );	// Flashlight Battery Draw

	CNetworkVar( bool, m_bHasLongJump );
	CNetworkVar( bool, m_bIsPullingObject );
};

// Rewinds the other players to where the shooter saw them, for as long as this
// object lives. Does nothing in single player or outside a user command.
class CHL1LagCompensation
{
public:
	explicit CHL1LagCompensation( CBasePlayer *pPlayer );
	~CHL1LagCompensation();

private:
	CBasePlayer *m_pPlayer;
};

// Converts an entity to a HL1 player
inline CHL1_Player *ToHL1Player( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;
#if _DEBUG
	return dynamic_cast<CHL1_Player *>( pEntity );
#else
	return static_cast<CHL1_Player *>( pEntity );
#endif
}

#endif	//HL1_PLAYER_H
