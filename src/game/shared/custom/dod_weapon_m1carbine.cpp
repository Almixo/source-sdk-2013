#include "cbase.h"
#include "dod_basecombatweapon_shared.h"
#include "in_buttons.h"

#ifdef GAME_DLL
#include "soundent.h"
#endif // GAME_DLL

#ifdef CLIENT_DLL
#define CM1Carbine C_M1Carbine
#endif

class CM1Carbine : public CBaseDoDCombatWeapon
{
	DECLARE_CLASS( CM1Carbine, CBaseDoDCombatWeapon );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	virtual int GetShellType() const { return 2; }
public:
	CM1Carbine();

	float GetAirSpreadScale( void ) const { return 4.0f; }
	float GetMovingSpreadScale( void ) const { return 2.0f; }

    Activity GetIdleEmptyActivity( void ) { return ACT_VM_IDLE; }
    Activity GetReloadActivity( void ) { return ACT_VM_RELOAD; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( M1Carbine, DT_M1Carbine );

BEGIN_NETWORK_TABLE( CM1Carbine, DT_M1Carbine )
END_NETWORK_TABLE();

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CM1Carbine )
END_PREDICTION_DATA();
#endif

LINK_ENTITY_TO_CLASS( weapon_m1carbine, CM1Carbine );

PRECACHE_WEAPON_REGISTER( weapon_m1carbine );

CM1Carbine::CM1Carbine()
{
	m_bReloadsSingly = false;
	m_bFiresUnderwater = false;
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_m1carbinemag, CM1CarbineMag, ".30Carbine" );
#endif
