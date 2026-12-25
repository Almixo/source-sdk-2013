#include "cbase.h"
#include "dod_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#define CKar98 C_Kar98
#endif

class CKar98 : public CBaseDoDCombatWeapon
{
	DECLARE_CLASS(CKar98, CBaseDoDCombatWeapon);
	/*DECLARE_SERVERCLASS();*/

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	virtual int GetShellType() const { return 4; }
public:
	CKar98();

	void FinishReload( void );

    Activity GetLastRoundActivity( void ) { return ACT_GLOCK_SHOOTEMPTY; }
    Activity GetReloadActivity( void ) { return ACT_VM_RELOAD; }
};

IMPLEMENT_NETWORKCLASS_ALIASED( Kar98, DT_Kar98 );

BEGIN_NETWORK_TABLE( CKar98, DT_Kar98 )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CKar98 )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS(weapon_kar98, CKar98);

PRECACHE_WEAPON_REGISTER(weapon_kar98);

//IMPLEMENT_SERVERCLASS_ST(CKar98, DT_Kar98)
//END_SEND_TABLE();

CKar98::CKar98()
{
	m_bFiresUnderwater = false;
	m_bReloadsSingly = false;
}

// reloads by the clip: whatever was left in the old one is thrown away
void CKar98::FinishReload( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
		return;

	int primary = Min( GetMaxClip1(), pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) );
	m_iClip1 = primary;
	pPlayer->RemoveAmmo( primary, m_iPrimaryAmmoType );
}

#ifndef CLIENT_DLL
LINK_DOD_AMMO( ammo_kar98clip, CKar98Clip, "Kar98Round" );
#endif
