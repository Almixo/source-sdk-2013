#include "cbase.h"
#include "dod_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CM1Rifle C_M1Rifle
#endif // CLIENT_DLL

class CM1Rifle : public CBaseDoDCombatWeapon
{
	DECLARE_CLASS( CM1Rifle, CBaseDoDCombatWeapon );

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	virtual int GetShellType() const { return 4; }
public:
	CM1Rifle();

	float GetIdleDelay( void ) { return RandomInt( 5, 10 ); }
	void OnClipEmptied( void ) { WeaponSound( SPECIAL1 ); }	// the clip ping

    Activity GetDrawActivity( void ) { return m_iClip1 <= 0 ? ACT_VM_DRAW_EMPTY : ACT_VM_DRAW; }
	Activity GetLastRoundActivity( void ) { return ACT_GLOCK_SHOOTEMPTY; }

    Activity GetReloadActivity( void ) { return ACT_VM_RELOAD; }

	bool Reload( void );
};

IMPLEMENT_NETWORKCLASS_ALIASED( M1Rifle, DT_M1Rifle );

BEGIN_NETWORK_TABLE( CM1Rifle, DT_M1Rifle )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CM1Rifle )
//DEFINE_PRED_FIELD_TOL( m_flNextPrimaryAttack, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_garand, CM1Rifle );

PRECACHE_WEAPON_REGISTER( weapon_garand );

CM1Rifle::CM1Rifle()
{
	m_bReloadsSingly = false;
	m_bFiresUnderwater = false;
}

bool CM1Rifle::Reload( void )
{
	if ( m_iClip1 > 0 )
		return false;
	else
		return BaseClass::Reload();
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_garandclip, CM1RifleClip, "GarandRound" );
#endif
