#include "hl1_basecombatweapon_shared.h"
#ifndef CLIENT_DLL
#include "player.h"
#include "ilagcompensationmanager.h"
#endif

#ifndef BASEHL1MPCOMBATWEAPON_SHARED_H
#define BASEHL1MPCOMBATWEAPON_SHARED_H
#ifdef _WIN32
#pragma once
#endif


#if defined( CLIENT_DLL )
#define CBaseHL1MPCombatWeapon C_BaseHL1MPCombatWeapon
#endif


// moves the other players back to where the shooter saw them, for as long as this is in scope
class CHL1LagCompensation
{
public:
#ifdef CLIENT_DLL
	CHL1LagCompensation( CBasePlayer *pPlayer ) {}
#else
	CHL1LagCompensation( CBasePlayer *pPlayer ) : m_pPlayer( pPlayer )
	{
		lagcompensation->StartLagCompensation( m_pPlayer, m_pPlayer->GetCurrentCommand() );
	}
	~CHL1LagCompensation()
	{
		lagcompensation->FinishLagCompensation( m_pPlayer );
	}

private:
	CBasePlayer *m_pPlayer;
#endif
};

// Half-Life's weapons set the pitch outright, so automatic fire doesn't pile it up
inline void HL1PunchPitch( CBasePlayer *pPlayer, float flPitch )
{
	pPlayer->m_Local.m_vecPunchAngle.Set( PITCH, flPitch );
}


class CBaseHL1MPCombatWeapon : public CBaseHL1CombatWeapon
{
	DECLARE_CLASS( CBaseHL1MPCombatWeapon, CBaseHL1CombatWeapon );
public :
	CBaseHL1MPCombatWeapon();

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

public :
	void EjectShell( CBaseEntity *pPlayer, int iType );

	CBasePlayer* GetPlayerOwner() const;
	virtual void WeaponSound( WeaponSound_t sound_type, float soundtime = 0.0f );

#ifdef CLIENT_DLL
	void OnDataChanged( DataUpdateType_t type );
	bool ShouldPredict();
	virtual bool OnFireEvent( C_BaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options );

	void ApplyBoneMatrixTransform( matrix3x4_t& transform );
#endif
	bool IsPredicted() const;

	// the casing each shot throws out, numbered as in the viewmodels' 6001 events;
	// -1 for none
	virtual int GetShellType() const { return -1; }

};


#endif	// #ifndef BASEHL1MPCOMBATWEAPON_SHARED_H