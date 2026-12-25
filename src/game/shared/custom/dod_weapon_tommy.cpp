#include "cbase.h"
#include "dod_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CTommy C_Tommy
#endif

class CTommy : public CBaseDoDCombatWeapon
{
	DECLARE_CLASS( CTommy, CBaseDoDCombatWeapon );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	virtual int GetShellType() const { return 2; }
public:
	CTommy();

	bool IsAutomatic( void ) const { return true; }
	float GetAirSpreadScale( void ) const { return 1.5f; }
	float GetMovingSpreadScale( void ) const { return 1.1f; }

    Activity GetLastRoundActivity( void ) { return ACT_GLOCK_SHOOTEMPTY; }
    Activity GetReloadActivity( void ) { return ACT_VM_RELOAD; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( Tommy, DT_Tommy );

BEGIN_NETWORK_TABLE( CTommy, DT_Tommy )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CTommy )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_tommy, CTommy );

PRECACHE_WEAPON_REGISTER( weapon_tommy );

CTommy::CTommy()
{
	m_bReloadsSingly = false;
	m_bFiresUnderwater = false;
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_tommymag, CTommyMag, ".45ACP" );
#endif
