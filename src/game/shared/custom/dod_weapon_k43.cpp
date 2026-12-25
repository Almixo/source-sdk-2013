#include "cbase.h"
#include "dod_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CK43 C_K43
#endif // CLIENT_DLL

class CK43 : public CBaseDoDCombatWeapon
{
    DECLARE_CLASS( CK43, CBaseDoDCombatWeapon );

    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
    virtual int GetShellType() const { return 4; }
public:
	CK43();

	float GetAirSpreadScale( void ) const { return 4.0f; }
	float GetMovingSpreadScale( void ) const { return 2.0f; }

    Activity GetIdleEmptyActivity( void ) { return ACT_VM_IDLE; }
    Activity GetReloadActivity( void ) { return ACT_VM_RELOAD; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( K43, DT_K43 );

BEGIN_NETWORK_TABLE( CK43, DT_K43 )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CK43 )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_k43, CK43 );

PRECACHE_WEAPON_REGISTER( weapon_k43 );

CK43::CK43()
{
    m_bReloadsSingly = false;
    m_bFiresUnderwater = false;
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_k43mag, CK43Mag, "K43Round" );
#endif
