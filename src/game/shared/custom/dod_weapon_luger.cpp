#include "cbase.h"
#include "dod_basecombatweapon_shared.h"
#include "in_buttons.h"

#ifdef CLIENT_DLL
#define CLuger C_Luger
#endif

class CLuger : public CBaseDoDCombatWeapon
{
	DECLARE_CLASS(CLuger, CBaseDoDCombatWeapon);
	//DECLARE_SERVERCLASS();

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	virtual int GetShellType() const { return 2; }
public:
	CLuger();

	float GetAirSpreadScale( void ) const { return 1.0f; }
	float GetMovingSpreadScale( void ) const { return 1.1f; }
	float GetIdleDelay( void ) { return 600.0f; }

    Activity GetDrawActivity( void ) { return m_iClip1 <= 0 ? ACT_VM_DRAW_EMPTY : ACT_VM_DRAW; }
    Activity GetLastRoundActivity( void ) { return ACT_GLOCK_SHOOTEMPTY; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( Luger, DT_Luger );

BEGIN_NETWORK_TABLE( CLuger, DT_Luger )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CLuger )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS(weapon_luger, CLuger);

PRECACHE_WEAPON_REGISTER(weapon_luger);

//IMPLEMENT_SERVERCLASS_ST(CLuger, DT_Luger)
//END_SEND_TABLE();

CLuger::CLuger()
{
	m_bFiresUnderwater = false;
	m_bReloadsSingly = false;
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_mp40mag, CMP40Mag, "9mmRound" );
#endif
