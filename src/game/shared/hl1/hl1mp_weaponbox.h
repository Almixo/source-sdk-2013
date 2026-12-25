// The box a dead player leaves behind, holding their weapons and ammo as in Half-Life
#ifndef HL1MP_WEAPONBOX_H
#define HL1MP_WEAPONBOX_H
#ifdef _WIN32
#pragma once
#endif

#include "hl1_items.h"
#include "ammodef.h"

class CWeaponBox : public CHL1Item
{
public:
	DECLARE_CLASS( CWeaponBox, CHL1Item );
	DECLARE_DATADESC();

	void Spawn( void );
	void Precache( void );
	void UpdateOnRemove( void );
	bool KeyValue( const char *szKeyName, const char *szValue );
	void BoxTouch( CBaseEntity *pPlayer );
	void ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );

	// for a weapon that has already spawned
	void PackWeapon( CBaseCombatWeapon *pWeapon );
	bool PackAmmo( const char *szName, int iCount );

private:
	int			GiveAmmo( int iCount, const char *szName, int iMax, int *pIndex = nullptr );
	bool		StoreWeapon( CBaseCombatWeapon *pWeapon );
	void		HideWeapon( CBaseCombatWeapon *pWeapon );

	int			m_cAmmoTypes;	// how many ammo types packed into this box (if packed by a level designer)
	string_t	m_rgiszAmmo[MAX_AMMO_SLOTS];	// ammo names
	int			m_rgAmmo[MAX_AMMO_SLOTS];		// ammo quantities

	CHandle<CBaseCombatWeapon> m_hWeapons[MAX_WEAPONS];
	int			m_cWeapons;
};

#endif // HL1MP_WEAPONBOX_H
