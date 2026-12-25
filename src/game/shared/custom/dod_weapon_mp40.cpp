#include "cbase.h"
#include "dod_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CMP40 C_MP40
#endif // CLIENT_DLL

class CMP40 : public CBaseDoDCombatWeapon
{
    DECLARE_CLASS( CMP40, CBaseDoDCombatWeapon );

    DECLARE_NETWORKCLASS();
    DECLARE_PREDICTABLE();
    virtual int GetShellType() const { return 2; }
public:
	CMP40();

	bool IsAutomatic( void ) const { return true; }
	float GetAirSpreadScale( void ) const { return 1.5f; }
	float GetMovingSpreadScale( void ) const { return 1.1f; }

    Activity GetIdleEmptyActivity( void ) { return ACT_VM_IDLE; }
    Activity GetReloadActivity( void ) { return ACT_VM_RELOAD; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( MP40, DT_MP40 );

BEGIN_NETWORK_TABLE( CMP40, DT_MP40 )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CMP40 )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_mp40, CMP40 );

PRECACHE_WEAPON_REGISTER( weapon_mp40 );

CMP40::CMP40()
{
    m_bReloadsSingly = false;
    m_bFiresUnderwater = false;
}
