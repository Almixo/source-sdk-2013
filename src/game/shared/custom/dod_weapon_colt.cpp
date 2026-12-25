#include "cbase.h"
#include "dod_basecombatweapon_shared.h"
#include "in_buttons.h"

#ifdef CLIENT_DLL
#define CColt C_Colt
#endif

class CColt : public CBaseDoDCombatWeapon
{
	DECLARE_CLASS(CColt, CBaseDoDCombatWeapon);
	/*DECLARE_SERVERCLASS();*/

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	virtual int GetShellType() const { return 2; }
public:
	CColt();

	float GetAirSpreadScale( void ) const { return 1.0f; }
	float GetMovingSpreadScale( void ) const { return 1.1f; }
	float GetIdleDelay( void ) { return 6.0f; }

	Activity GetDrawActivity( void ) { return m_iClip1 <= 0 ? ACT_VM_DRAW_EMPTY : ACT_VM_DRAW; }
    Activity GetLastRoundActivity( void ) { return ACT_GLOCK_SHOOTEMPTY; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( Colt, DT_Colt );

BEGIN_NETWORK_TABLE( CColt, DT_Colt )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CColt )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS(weapon_colt, CColt);

PRECACHE_WEAPON_REGISTER(weapon_colt);

//IMPLEMENT_SERVERCLASS_ST(CColt, DT_Colt)
//END_SEND_TABLE();

CColt::CColt()
{
	m_bFiresUnderwater = false;
	m_bReloadsSingly = false;
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_coltmag, CColtMag, ".45ACP" );
#endif
