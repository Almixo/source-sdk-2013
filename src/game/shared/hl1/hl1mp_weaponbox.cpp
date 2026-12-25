//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//


#include "cbase.h"
#include "gamerules.h"
#include "hl1mp_weaponbox.h"


#define WEAPONBOX_MODEL "models/w_weaponbox.mdl"


LINK_ENTITY_TO_CLASS(weaponbox, CWeaponBox);
PRECACHE_REGISTER(weaponbox);
// the name some maps still use
LINK_ENTITY_TO_CLASS(w_weaponbox, CWeaponBox);

BEGIN_DATADESC( CWeaponBox )
	DEFINE_ARRAY( m_rgiszAmmo, FIELD_STRING, MAX_AMMO_SLOTS ),
	DEFINE_ARRAY( m_rgAmmo, FIELD_INTEGER, MAX_AMMO_SLOTS ),
	DEFINE_FIELD( m_cAmmoTypes, FIELD_INTEGER ),
	DEFINE_ARRAY( m_hWeapons, FIELD_EHANDLE, MAX_WEAPONS ),
	DEFINE_FIELD( m_cWeapons, FIELD_INTEGER ),

	DEFINE_ENTITYFUNC( BoxTouch ),
END_DATADESC()


bool CWeaponBox::KeyValue( const char *szKeyName, const char *szValue )
{
	if ( !Q_strncmp( szKeyName, "weapon_", 7 ) )
	{
		CBaseCombatWeapon *pWeapon = static_cast<CBaseCombatWeapon *>( CreateEntityByName( szKeyName ) );
		if ( pWeapon )
			StoreWeapon( pWeapon );
		else
			Warning( "weaponbox: unknown weapon \"%s\"\n", szKeyName );
		return true;
	}

	if ( m_cAmmoTypes < MAX_AMMO_SLOTS )
	{
		if ( PackAmmo( szKeyName, atoi( szValue ) ) )
		{
			m_cAmmoTypes++;// count this new ammo type.

			return true;
		}
	}
	else
	{
		Warning( "WeaponBox too full! only %d ammotypes allowed\n", MAX_AMMO_SLOTS );
	}

	return BaseClass::KeyValue( szKeyName, szValue );
}

void CWeaponBox::Spawn( void )
{ 
	Precache();
	SetModel( WEAPONBOX_MODEL );
	BaseClass::Spawn();

	// items slide across floors without friction, so handle landing ourselves
	SetMoveCollide( MOVECOLLIDE_FLY_CUSTOM );

	PrecacheScriptSound( "Item.Pickup" );

	for ( int i = 0; i < m_cWeapons; i++ )
	{
		CBaseCombatWeapon *pWeapon = m_hWeapons[i];
		if ( !pWeapon )
			continue;

		DispatchSpawn( pWeapon );

		// spawning can remove the entity
		if ( m_hWeapons[i] )
			HideWeapon( m_hWeapons[i] );
	}

	SetTouch( &CWeaponBox::BoxTouch );
}


void CWeaponBox::Precache( void )
{
	PrecacheModel( WEAPONBOX_MODEL );
}


void CWeaponBox::BoxTouch( CBaseEntity *pOther )
{
	if ( !( GetFlags() & FL_ONGROUND ) )
	{
		return;
	}

	if ( !pOther->IsPlayer() )
	{
		// only players may touch a weaponbox.
		return;
	}

	if ( !pOther->IsAlive() )
	{
		// no dead guys.
		return;
	}

	CBasePlayer *pPlayer = (CBasePlayer *)pOther;
	int i;

// dole out ammo
	for ( i = 0 ; i < MAX_AMMO_SLOTS ; i++ )
	{
		if ( m_rgiszAmmo[ i ] != NULL_STRING )
		{
			// there's some ammo of this type. 
			pPlayer->GiveAmmo( m_rgAmmo[ i ], (char *)STRING( m_rgiszAmmo[ i ] ) );

			// now empty the ammo from the weaponbox since we just gave it to the player
			m_rgiszAmmo[ i ]	= NULL_STRING;
			m_rgAmmo[ i ]		= 0;
		}
	}

	// then the weapons, so that none is passed over for having no ammo
	for ( i = 0; i < m_cWeapons; i++ )
	{
		CBaseCombatWeapon *pWeapon = m_hWeapons[i];
		if ( !pWeapon )
			continue;

		m_hWeapons[i] = nullptr;

		if ( pPlayer->Weapon_OwnsThisType( pWeapon->GetClassname(), pWeapon->GetSubType() ) )
		{
			// already carried, so only its ammo is of any use
			pPlayer->Weapon_EquipAmmoOnly( pWeapon );
			UTIL_Remove( pWeapon );
		}
		else if ( pPlayer->Weapon_CanUse( pWeapon ) && g_pGameRules->CanHavePlayerItem( pPlayer, pWeapon ) )
		{
			pWeapon->SetParent( nullptr );
			pPlayer->Weapon_Equip( pWeapon );
		}
		else
		{
			UTIL_Remove( pWeapon );
		}
	}

	CPASAttenuationFilter filter( pOther, "Item.Pickup" );
	EmitSound( filter, pOther->entindex(), "Item.Pickup" );

	SetTouch(nullptr);
	// a dropped or placed box is gone once taken, unlike other items
	UTIL_Remove( this );
}


// as in Half-Life, the box stops where it lands, and slides down anything steeper
void CWeaponBox::ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity )
{
	if ( trace.plane.normal.z > 0.7f && trace.m_pEnt && trace.m_pEnt->IsStandable() )
	{
		SetGroundEntity( trace.m_pEnt );
		SetAbsVelocity( vec3_origin );
		return;
	}

	Vector vecClipped;
	PhysicsClipVelocity( GetAbsVelocity(), trace.plane.normal, vecClipped, 1.0f );
	SetAbsVelocity( vecClipped );
}


// takes the weapons nobody picked up with it
void CWeaponBox::UpdateOnRemove( void )
{
	for ( int i = 0; i < m_cWeapons; i++ )
	{
		if ( m_hWeapons[i] )
			UTIL_Remove( m_hWeapons[i] );
	}

	BaseClass::UpdateOnRemove();
}


void CWeaponBox::PackWeapon( CBaseCombatWeapon *pWeapon )
{
	if ( pWeapon && StoreWeapon( pWeapon ) )
		HideWeapon( pWeapon );
}


// one of each kind of weapon; anything else is removed
bool CWeaponBox::StoreWeapon( CBaseCombatWeapon *pWeapon )
{
	bool bDuplicate = false;
	for ( int i = 0; i < m_cWeapons; i++ )
	{
		if ( m_hWeapons[i] && FClassnameIs( m_hWeapons[i], pWeapon->GetClassname() ) )
			bDuplicate = true;
	}

	if ( bDuplicate || m_cWeapons >= MAX_WEAPONS )
	{
		UTIL_Remove( pWeapon );
		return false;
	}

	m_hWeapons[m_cWeapons++] = pWeapon;
	return true;
}


// keeps the weapon inside the box, where it can't be seen or touched
void CWeaponBox::HideWeapon( CBaseCombatWeapon *pWeapon )
{
	pWeapon->VPhysicsDestroyObject();
	pWeapon->SetMoveType( MOVETYPE_NONE );
	pWeapon->AddSolidFlags( FSOLID_NOT_SOLID );
	pWeapon->AddEffects( EF_NODRAW );
	pWeapon->SetTouch( nullptr );
	pWeapon->SetThink( nullptr );
	pWeapon->SetParent( this );
	pWeapon->SetLocalOrigin( vec3_origin );
}


bool CWeaponBox::PackAmmo( const char *szName, int iCount )
{
	char szConvertedName[ 32 ];

	if ( FStrEq( szName, "" ) )
	{
		// error here
		Warning( "NULL String in PackAmmo!\n" );
		return false;
	}
	
	Q_snprintf( szConvertedName, sizeof( szConvertedName ), "%s", szName );
	if ( FStrEq( szName, "bolts" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "XBowBolt" );
	}
	if ( FStrEq( szName, "uranium" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "Uranium" );
	}
	if ( FStrEq( szName, "9mm" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "9mmRound" );
	}
	if ( FStrEq( szName, "Hand Grenade" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "Grenade" );
	}
	if ( FStrEq( szName, "Hornets" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "Hornet" );
	}
	if ( FStrEq( szName, "ARgrenades" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "MP5_Grenade" );
	}
	if ( FStrEq( szName, "357" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "357Round" );
	}
	if ( FStrEq( szName, "rockets" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "RPG_Rocket" );
	}
	if ( FStrEq( szName, "Satchel Charge" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "Satchel" );
	}
	if ( FStrEq( szName, "buckshot" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "Buckshot" );
	}
	if ( FStrEq( szName, "Snarks" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "Snark" );
	}
	if ( FStrEq( szName, "Trip Mine" ) )
	{
		Q_snprintf( szConvertedName, sizeof( szConvertedName ), "TripMine" );
	}

	int iMaxCarry = GetAmmoDef()->MaxCarry( GetAmmoDef()->Index( szConvertedName ) );

	if ( iMaxCarry > 0 && iCount > 0 )
	{
		//ALERT ( at_console, "Packed %d rounds of %s\n", iCount, STRING(iszName) );
		GiveAmmo( iCount, szConvertedName, iMaxCarry );
		return true;
	}

	return false;
}

//=========================================================
// CWeaponBox - GiveAmmo
//=========================================================
int CWeaponBox::GiveAmmo( int iCount, const char *szName, int iMax, int *pIndex )
{
	int i;

	for ( i = 1; ( i < MAX_AMMO_SLOTS ) && ( m_rgiszAmmo[i] != NULL_STRING ); i++ )
	{
		if ( FStrEq( szName, STRING( m_rgiszAmmo[i] ) ) )
		{
			if (pIndex)
				*pIndex = i;

			int iAdd = Min( iCount, iMax - m_rgAmmo[i]);
			if (iCount == 0 || iAdd > 0)
			{
				m_rgAmmo[i] += iAdd;

				return i;
			}
			return -1;
		}
	}

	if (i < MAX_AMMO_SLOTS)
	{
		if (pIndex)
			*pIndex = i;

		m_rgiszAmmo[i]	= AllocPooledString( szName );
		m_rgAmmo[i]		= iCount;

		return i;
	}
	Warning( "out of named ammo slots\n");
	return i;
}
