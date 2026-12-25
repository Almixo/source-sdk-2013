#pragma once

#ifndef BASEDODCOMBATWEAPON_SHARED_H
#define BASEDODCOMBATWEAPON_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "hl1mp_basecombatweapon_shared.h"
#include "dod_weapon_parse.h"
#include "in_buttons.h"

#ifndef CLIENT_DLL
#include "soundent.h"
#include "hl1_items.h"
#endif

#ifdef CLIENT_DLL
#define CBaseDoDCombatWeapon C_BaseDoDCombatWeapon
#endif

class CBaseDoDCombatWeapon : public CBaseHL1MPCombatWeapon
{
	DECLARE_CLASS( CBaseDoDCombatWeapon, CBaseHL1MPCombatWeapon );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
public:
    void ItemPostFrame( void );

	void PrimaryAttack( void ) { FireGun( IsAutomatic() ); }

	virtual void WeaponIdle( void );

	void FireGun( bool automatic = false );

	float GetFireDelay( void ) const;
	float GetSecondaryFireDelay( void ) const;

    bool Reload( void ) { return BaseClass::DefaultReload( GetMaxClip1(), GetMaxClip2(), GetReloadActivity() ); }

	void ApplyRecoil( CBasePlayer *pPlayer );
	void ApplySpread( CBasePlayer *pPlayer, Vector *vec );

    virtual Activity GetReloadActivity( void ) { return m_iClip1 <= 0 ? ACT_VM_RELOAD_EMPTY : ACT_VM_RELOAD; }

	virtual Activity GetLastRoundActivity( void ) { return ACT_VM_PRIMARYATTACK; }
	virtual Activity GetIdleEmptyActivity( void ) { return ACT_VM_IDLE_EMPTY; }

	// per-weapon behaviour, override what differs
	virtual bool IsAutomatic( void ) const { return false; }
	virtual float GetAirSpreadScale( void ) const { return 10.0f; }		// spread multiplier off the ground
	virtual float GetMovingSpreadScale( void ) const { return 4.0f; }	// spread multiplier when running
	virtual float GetIdleDelay( void ) { return SequenceDuration(); }	// time until the next idle animation
	virtual void OnClipEmptied( void ) {}								// the last round was just fired

	// every weapon's info is created by CDoDWeaponParse
	const CDoDWeaponParse &GetDoDData( void ) const { return static_cast<const CDoDWeaponParse &>( GetWpnData() ); }


#ifdef CLIENT_DLL
    bool ShouldPredict( void );
#endif

};

#ifndef CLIENT_DLL
// an ammo pickup, declare one with LINK_DOD_AMMO
class CDoDAmmoPickup : public CHL1Item
{
public:
	DECLARE_CLASS( CDoDAmmoPickup, CHL1Item );

	void Spawn( void );
	void Precache( void );
	bool MyTouch( CBasePlayer *pPlayer );

	virtual const char *GetAmmoName( void ) const = 0;
};

#define LINK_DOD_AMMO( entityName, className, ammoName )				\
	class className : public CDoDAmmoPickup								\
	{																	\
		const char *GetAmmoName( void ) const { return ammoName; }		\
	};																	\
	LINK_ENTITY_TO_CLASS( entityName, className );						\
	PRECACHE_REGISTER( entityName )
#endif // !CLIENT_DLL

#endif // BASEDODCOMBATWEAPON_SHARED_H