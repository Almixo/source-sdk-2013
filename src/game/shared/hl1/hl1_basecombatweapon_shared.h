//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "basecombatweapon_shared.h"
#include "takedamageinfo.h"

#ifdef CLIENT_DLL
#include "hl1_c_player.h"
#else
#include "hl1_player.h"
#endif

#ifndef BASEHLCOMBATWEAPON_SHARED_H
#define BASEHLCOMBATWEAPON_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#if defined( CLIENT_DLL )
#define CBaseHL1CombatWeapon C_BaseHL1CombatWeapon
#endif

class CBaseHL1CombatWeapon : public CBaseCombatWeapon
{
	DECLARE_CLASS( CBaseHL1CombatWeapon, CBaseCombatWeapon );
public:
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CBaseHL1CombatWeapon( void );
	void Spawn( void );

	virtual bool IsPredicted( void ) const { return true; }

	virtual void Precache();
	virtual bool DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	bool DefaultReload( int iClipSize1, int iClipSize2, int iActivity );
	virtual bool Reload( void );

	void SendWeaponSequence( const char *pszName );
	void MakeWeaponNoise( int iVolume );
	void EjectShell( CBaseEntity *pPlayer, int iType );
	virtual bool HasCodedShell( void ) const { return false; }	// does it call EjectShell()?

	// the p_ model shown in the player's hands, named after the w_ model
	virtual const char *GetHeldModel( char *pszBuffer, int nSize ) const;

	virtual float GetReloadTime( void ) const { return 0.0f; }	// 0 = length of the animation

#if !defined( CLIENT_DLL )
	virtual void Activate();

	void FallInit( void );						// prepare to fall to the ground
	void FallThink( void );						// make the weapon fall to the ground after spawning

	Vector GetSoundEmissionOrigin() const;
#else
	virtual bool ShouldPredict( void );
	virtual void	OnDataChanged( DataUpdateType_t type );
	virtual bool	OnFireEvent( C_BaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options );
	virtual int		GetWorldModelIndex( void );

	virtual void	AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles );
	virtual float	CalcViewmodelBob( void );
	virtual void	DrawCrosshair( void );
#endif
};

// False when the client is re-running a command it has already predicted once.
// Use it around one-off effects. Always true on the server.
bool HL1_IsFirstTimePredicted( void );

#endif // BASEHLCOMBATWEAPON_SHARED_H
