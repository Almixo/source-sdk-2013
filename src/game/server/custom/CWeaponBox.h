#include "cbase.h"
#include "hl1_items.h"
#include "ammodef.h"

#define WEAPONBOX_MODEL "models/w_weaponbox.mdl"

class CWpnBox : public CHL1Item
{
    DECLARE_CLASS( CWpnBox, CHL1Item );
    DECLARE_DATADESC();
public:
    CWpnBox();

    void Spawn();
    void Precache();
    void UpdateOnRemove();

    bool KeyValue( const char *szKeyName, const char *szKeyValue );

    void BoxTouch( CBaseEntity *pOther );

    // Add-s
    void AddWeapon( CBaseCombatWeapon *pWeapon );
    void AddAmmo( int index, const char *szName, int count );

private:
    //Give-s
    void GiveWeapon( CBasePlayer *pPlayer );
    void GiveAmmo( CBasePlayer *pPlayer );

    bool StoreWeapon( CBaseCombatWeapon *pWeapon );
    void HideWeapon( CBaseCombatWeapon *pWeapon );

    CHandle<CBaseCombatWeapon> m_hWeapon[MAX_WEAPONS];
    int iWpnIndex;

    string_t szAmmo[MAX_AMMO_TYPES];
    int iAmmoCount[MAX_AMMO_TYPES];
};
