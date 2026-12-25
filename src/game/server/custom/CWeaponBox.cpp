#include "cbase.h"
#include "gamerules.h"
#include "CWeaponBox.h"

BEGIN_DATADESC( CWpnBox )
	DEFINE_ENTITYFUNC(BoxTouch),
	DEFINE_ARRAY(m_hWeapon, FIELD_EHANDLE, MAX_WEAPONS),
	DEFINE_FIELD(iWpnIndex, FIELD_INTEGER),
	DEFINE_AUTO_ARRAY(szAmmo, FIELD_STRING),
	DEFINE_AUTO_ARRAY(iAmmoCount, FIELD_INTEGER),
END_DATADESC()

LINK_ENTITY_TO_CLASS( w_weaponbox, CWpnBox )

CWpnBox::CWpnBox()
{
	memset( szAmmo, 0, sizeof szAmmo );
	memset( iAmmoCount, 0, sizeof iAmmoCount );
	iWpnIndex = 0;
}
void CWpnBox::Spawn()
{
	Precache();
	SetModel( WEAPONBOX_MODEL );
	BaseClass::Spawn();

	// weapons listed in the map's keyvalues
	for ( int i = 0; i < iWpnIndex; i++ )
	{
		CBaseCombatWeapon *pWpn = m_hWeapon[i];
		if ( !pWpn )
			continue;

		DispatchSpawn( pWpn );

		// spawning can remove the entity
		if ( m_hWeapon[i] )
			HideWeapon( m_hWeapon[i] );
	}

	SetTouch( &CWpnBox::BoxTouch );
}
void CWpnBox::Precache()
{
	BaseClass::Precache();

	PrecacheModel( WEAPONBOX_MODEL );
	PrecacheScriptSound( "Item.Pickup" );
}
// takes the weapons nobody picked up with it
void CWpnBox::UpdateOnRemove()
{
	for ( int i = 0; i < iWpnIndex; i++ )
	{
		if ( m_hWeapon[i] )
			UTIL_Remove( m_hWeapon[i] );
	}

	BaseClass::UpdateOnRemove();
}
bool CWpnBox::KeyValue( const char *szKeyName, const char *szKeyValue )
{
	int index = GetAmmoDef()->Index( szKeyName );
	if ( index >= 0 )
	{
		AddAmmo( index, szKeyName, atoi( szKeyValue ) );
		return true;
	}

	if ( !strncmp( szKeyName, "weapon_", 7 ) )
	{
		const int iCount = atoi( szKeyValue );
		for ( int i = 0; i < iCount && iWpnIndex < MAX_WEAPONS; i++ )
		{
			CBaseCombatWeapon *pWpn = (CBaseCombatWeapon *)CreateEntityByName( szKeyName );
			if ( !pWpn )
			{
				Warning( "w_weaponbox: unknown weapon \"%s\"\n", szKeyName );
				break;
			}

			StoreWeapon( pWpn );
		}
		return true;
	}

	return BaseClass::KeyValue( szKeyName, szKeyValue );
}
void CWpnBox::BoxTouch( CBaseEntity *pOther )
{
	if ( !( GetFlags() & FL_ONGROUND ) )
		return;
	if ( !pOther->IsPlayer() )
		return;
	if ( !pOther->IsAlive() )
		return;

	CBasePlayer *pPlayer = ToBasePlayer( pOther );
	if ( !pPlayer )
		return;

	GiveWeapon( pPlayer );
	GiveAmmo( pPlayer );

	CPASAttenuationFilter filter( pOther );
	EmitSound( filter, pOther->entindex(), "Item.Pickup" );

	SetTouch( nullptr );
	SetThink( &BaseClass::SUB_Remove );
	SetNextThink( gpGlobals->curtime + 0.1f );
}
// adds a weapon that has already spawned
void CWpnBox::AddWeapon( CBaseCombatWeapon *pWpn )
{
	if ( pWpn && StoreWeapon( pWpn ) )
		HideWeapon( pWpn );
}
bool CWpnBox::StoreWeapon( CBaseCombatWeapon *pWpn )
{
	if ( iWpnIndex >= MAX_WEAPONS )
	{
		UTIL_Remove( pWpn );
		return false;
	}

	m_hWeapon[iWpnIndex++] = pWpn;
	return true;
}
// keeps the weapon inside the box, where it can't be seen or touched
void CWpnBox::HideWeapon( CBaseCombatWeapon *pWpn )
{
	pWpn->VPhysicsDestroyObject();
	pWpn->SetMoveType( MOVETYPE_NONE );
	pWpn->AddSolidFlags( FSOLID_NOT_SOLID );
	pWpn->AddEffects( EF_NODRAW );
	pWpn->SetTouch( nullptr );
	pWpn->SetThink( nullptr );
	pWpn->SetParent( this );
	pWpn->SetLocalOrigin( vec3_origin );
}
void CWpnBox::AddAmmo( int index, const char *szName, int count )
{
	if ( index < 0 || index >= MAX_AMMO_TYPES )
		return;

	szAmmo[index] = AllocPooledString( szName );
	iAmmoCount[index] += count;
}
void CWpnBox::GiveWeapon( CBasePlayer *pPlayer )
{
	for ( int i = 0; i < iWpnIndex; i++ )
	{
		CBaseCombatWeapon *pWpn = m_hWeapon[i];
		if ( !pWpn )
			continue;

		m_hWeapon[i] = nullptr;

		if ( pPlayer->Weapon_OwnsThisType( pWpn->GetClassname(), pWpn->GetSubType() ) )
		{
			// already carried, so only its ammo is of any use
			pPlayer->Weapon_EquipAmmoOnly( pWpn );
			UTIL_Remove( pWpn );
		}
		else if ( pPlayer->Weapon_CanUse( pWpn ) && g_pGameRules->CanHavePlayerItem( pPlayer, pWpn ) )
		{
			pWpn->SetParent( nullptr );
			pPlayer->Weapon_Equip( pWpn );
		}
		else
		{
			UTIL_Remove( pWpn );
		}
	}
}
void CWpnBox::GiveAmmo( CBasePlayer *pPlayer )
{
	for ( int i = 0; i < MAX_AMMO_TYPES; i++ )
	{
		if ( szAmmo[i] == NULL_STRING )
			continue;

		pPlayer->GiveAmmo( iAmmoCount[i], STRING(szAmmo[i]), true);
	}
}
