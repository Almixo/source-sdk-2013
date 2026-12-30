//====== Copyright © 1996-2003, Valve Corporation, All rights reserved. =======
//
//
//=============================================================================

#include "cbase.h"
#include "hl1_items.h"
#include "ammodef.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define WEAPONBOX_MODEL "models/w_weaponbox.mdl"

class CWeaponBox : public CHL1Item
{
public:
	DECLARE_CLASS( CWeaponBox, CHL1Item );

	void Spawn( void );
	void Precache( void );
	bool KeyValue( const char *szKeyName, const char *szValue );
	void BoxTouch( CBaseEntity *pPlayer );
	virtual void ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );
	void UpdateOnRemove( void );

	// Used when a player dies
	bool PackWeapon( CBaseCombatWeapon *pWeapon );
	void PackPlayerAmmo( CBasePlayer *pPlayer, int iAmmoType );

	DECLARE_DATADESC();

private:
	bool		PackAmmo( char *szName, int iCount );
	int			GiveAmmo( int iCount, char *szName, int iMax, int *pIndex = NULL );

	int			m_cAmmoTypes;	// how many ammo types packed into this box (if packed by a level designer)
	string_t	m_rgiszAmmo[MAX_AMMO_SLOTS];	// ammo names
	int			m_rgAmmo[MAX_AMMO_SLOTS];		// ammo quantities

	CHandle<CBaseCombatWeapon> m_hWeapons[MAX_WEAPONS];	// weapons held by the box

	void GiveWeapon( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
	void GiveThrownWeapons( CBasePlayer *pPlayer );
};
LINK_ENTITY_TO_CLASS( weaponbox, CWeaponBox );
PRECACHE_REGISTER( weaponbox );

BEGIN_DATADESC( CWeaponBox )
	DEFINE_ARRAY( m_rgiszAmmo, FIELD_STRING, MAX_AMMO_SLOTS ),
	DEFINE_ARRAY( m_rgAmmo, FIELD_INTEGER, MAX_AMMO_SLOTS ),
	DEFINE_FIELD( m_cAmmoTypes, FIELD_INTEGER ),
	DEFINE_ARRAY( m_hWeapons, FIELD_EHANDLE, MAX_WEAPONS ),

	DEFINE_ENTITYFUNC( BoxTouch ),
END_DATADESC()

bool CWeaponBox::KeyValue( const char *szKeyName, const char *szValue )
{
	// Source passes every map key through here (classname, origin, angles...),
	// so let the base class claim its own before treating a key as an ammo name.
	if ( BaseClass::KeyValue( szKeyName, szValue ) )
		return true;

	if ( m_cAmmoTypes < MAX_AMMO_SLOTS )
	{
		PackAmmo( (char *)szKeyName, atoi( szValue ) );
		m_cAmmoTypes++;// count this new ammo type.

		return true;
	}
	else
	{
		Warning( "WeaponBox too full! only %d ammotypes allowed\n", MAX_AMMO_SLOTS );
	}

	return false;
}

void CWeaponBox::Spawn( void )
{
	Precache();
	SetModel( WEAPONBOX_MODEL );
	BaseClass::Spawn();

	SetMoveCollide( MOVECOLLIDE_FLY_CUSTOM );
	SetTouch( &CWeaponBox::BoxTouch );
}

//-----------------------------------------------------------------------------
// Purpose: Stop dead on landing, as Half-Life's MOVETYPE_TOSS does. Sliding, the
//			box would never be on the ground and so never be picked up.
//-----------------------------------------------------------------------------
void CWeaponBox::ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity )
{
	if ( trace.plane.normal.z > 0.7f && trace.m_pEnt && trace.m_pEnt->IsStandable() )
	{
		SetAbsVelocity( vec3_origin );
		SetGroundEntity( trace.m_pEnt );
		return;
	}

	ResolveFlyCollisionSlide( trace, vecVelocity );
}

void CWeaponBox::Precache( void )
{
	engine->PrecacheModel( WEAPONBOX_MODEL );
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

	CBasePlayer *pPlayer = ToBasePlayer( pOther );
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

	// ...and the weapons
	for ( i = 0 ; i < MAX_WEAPONS ; i++ )
	{
		CBaseCombatWeapon *pWeapon = m_hWeapons[ i ];
		if ( pWeapon )
		{
			m_hWeapons[ i ] = NULL;
			GiveWeapon( pPlayer, pWeapon );
		}
	}

	GiveThrownWeapons( pPlayer );

	CPASAttenuationFilter filter( pOther, "Item.Pickup" );
	EmitSound( filter, pOther->entindex(), "Item.Pickup" );

	SetTouch( NULL );
	UTIL_Remove( this );
}

bool CWeaponBox::PackAmmo( char *szName, int iCount )
{
	char szConvertedName[ 32 ];

	if ( FStrEq( szName, "" ) )
	{
		Warning( "NULL String in PackAmmo!\n" );
		return false;
	}

	Q_snprintf( szConvertedName, 32, "%s", szName );
	if ( !Q_stricmp( szName, "bolts" ) )
	{
		Q_snprintf( szConvertedName, 32, "XBowBolt" );
	}
	if ( !Q_stricmp( szName, "uranium" ) )
	{
		Q_snprintf( szConvertedName, 32, "Uranium" );
	}
	if ( !Q_stricmp( szName, "9mm" ) )
	{
		Q_snprintf( szConvertedName, 32, "9mmRound" );
	}
	if ( !Q_stricmp( szName, "Hand Grenade" ) )
	{
		Q_snprintf( szConvertedName, 32, "Grenade" );
	}
	if ( !Q_stricmp( szName, "Hornets" ) )
	{
		Q_snprintf( szConvertedName, 32, "Hornet" );
	}
	if ( !Q_stricmp( szName, "ARgrenades" ) )
	{
		Q_snprintf( szConvertedName, 32, "MP5_Grenade" );
	}
	if ( !Q_stricmp( szName, "357" ) )
	{
		Q_snprintf( szConvertedName, 32, "357Round" );
	}
	if ( !Q_stricmp( szName, "rockets" ) )
	{
		Q_snprintf( szConvertedName, 32, "RPG_Rocket" );
	}
	if ( !Q_stricmp( szName, "Satchel Charge" ) )
	{
		Q_snprintf( szConvertedName, 32, "Satchel" );
	}
	if ( !Q_stricmp( szName, "buckshot" ) )
	{
		Q_snprintf( szConvertedName, 32, "Buckshot" );
	}
	if ( !Q_stricmp( szName, "Snarks" ) )
	{
		Q_snprintf( szConvertedName, 32, "Snark" );
	}
	if ( !Q_stricmp( szName, "Trip Mine" ) )
	{
		Q_snprintf( szConvertedName, 32, "TripMine" );
	}

	int iMaxCarry = GetAmmoDef()->MaxCarry( GetAmmoDef()->Index( szConvertedName ) );

	if ( iMaxCarry > 0 && iCount > 0 )
	{
		GiveAmmo( iCount, szConvertedName, iMaxCarry );
		return true;
	}

	return false;
}

//=========================================================
// CWeaponBox - GiveAmmo
//=========================================================
int CWeaponBox::GiveAmmo( int iCount, char *szName, int iMax, int *pIndex )
{
	int i;

	for ( i = 1; ( i < MAX_AMMO_SLOTS ) && ( m_rgiszAmmo[i] != NULL_STRING ); i++ )
	{
		if ( Q_stricmp( szName, STRING( m_rgiszAmmo[i] ) ) == 0 )
		{
			if ( pIndex )
				*pIndex = i;

			int iAdd = Min( iCount, iMax - m_rgAmmo[i] );
			if ( iCount == 0 || iAdd > 0 )
			{
				m_rgAmmo[i] += iAdd;

				return i;
			}
			return -1;
		}
	}

	if ( i < MAX_AMMO_SLOTS )
	{
		if ( pIndex )
			*pIndex = i;

		m_rgiszAmmo[i]	= AllocPooledString( szName );
		m_rgAmmo[i]		= iCount;

		return i;
	}
	Warning( "out of named ammo slots\n" );
	return i;
}

//-----------------------------------------------------------------------------
// Purpose: Take a weapon off its owner and keep it, hidden, inside the box.
//			The box holds at most one of each weapon type.
//-----------------------------------------------------------------------------
bool CWeaponBox::PackWeapon( CBaseCombatWeapon *pWeapon )
{
	int iSlot = -1;
	for ( int i = 0 ; i < MAX_WEAPONS ; i++ )
	{
		if ( !m_hWeapons[ i ] )
		{
			if ( iSlot < 0 )
				iSlot = i;
		}
		else if ( FClassnameIs( m_hWeapons[ i ], pWeapon->GetClassname() ) )
		{
			return false;
		}
	}

	if ( iSlot < 0 )
		return false;

	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();
	if ( pOwner )
	{
		pWeapon->Holster();	// stops beams, charge sounds, zoom
		if ( !pOwner->Weapon_Detach( pWeapon ) )
			return false;
	}

	pWeapon->StopFollowingEntity();
	pWeapon->SetOwner( NULL );
	pWeapon->SetOwnerEntity( this );
	pWeapon->m_iState = WEAPON_NOT_CARRIED;
	pWeapon->SetThink( NULL );
	pWeapon->SetTouch( NULL );
	pWeapon->SetMoveType( MOVETYPE_NONE );
	pWeapon->AddSolidFlags( FSOLID_NOT_SOLID );
	pWeapon->RemoveSolidFlags( FSOLID_TRIGGER );
	pWeapon->AddEffects( EF_NODRAW );
	pWeapon->AddSpawnFlags( SF_NORESPAWN );
	pWeapon->SetAbsOrigin( GetAbsOrigin() );

	// Loose ammo goes into the box by type, so the weapon itself carries none.
	// (A clip stays loaded in its weapon.)
	if ( !pWeapon->UsesClipsForAmmo1() )
		pWeapon->SetPrimaryAmmoCount( 0 );
	if ( !pWeapon->UsesClipsForAmmo2() )
		pWeapon->SetSecondaryAmmoCount( 0 );

	m_hWeapons[ iSlot ] = pWeapon;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Hand a held weapon to the player who touched the box
//-----------------------------------------------------------------------------
void CWeaponBox::GiveWeapon( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon )
{
	pWeapon->SetOwnerEntity( NULL );

	if ( pPlayer->Weapon_OwnsThisType( pWeapon->GetClassname(), pWeapon->GetSubType() ) )
	{
		// already carried: just take what was loaded
		pPlayer->Weapon_EquipAmmoOnly( pWeapon );
		UTIL_Remove( pWeapon );
		return;
	}

	if ( !g_pGameRules->CanHavePlayerItem( pPlayer, pWeapon ) )
	{
		UTIL_Remove( pWeapon );
		return;
	}

	// Weapon_Equip treats this as a factory-new weapon and hands out its default
	// ammo again, so put the clip and the player's reserves back afterwards.
	int iClip1 = pWeapon->m_iClip1;
	int iClip2 = pWeapon->m_iClip2;
	int iType1 = pWeapon->GetPrimaryAmmoType();
	int iType2 = pWeapon->GetSecondaryAmmoType();
	int iHad1 = pPlayer->GetAmmoCount( iType1 );
	int iHad2 = pPlayer->GetAmmoCount( iType2 );

	pPlayer->Weapon_Equip( pWeapon );

	pWeapon->m_iClip1 = iClip1;
	pWeapon->m_iClip2 = iClip2;
	if ( pPlayer->GetAmmoCount( iType1 ) > iHad1 )
		pPlayer->RemoveAmmo( pPlayer->GetAmmoCount( iType1 ) - iHad1, iType1 );
	if ( pPlayer->GetAmmoCount( iType2 ) > iHad2 )
		pPlayer->RemoveAmmo( pPlayer->GetAmmoCount( iType2 ) - iHad2, iType2 );
}

void CWeaponBox::PackPlayerAmmo( CBasePlayer *pPlayer, int iAmmoType )
{
	int iCount = pPlayer->GetAmmoCount( iAmmoType );
	Ammo_t *pAmmo = GetAmmoDef()->GetAmmoOfIndex( iAmmoType );
	if ( pAmmo && iCount > 0 )
		PackAmmo( pAmmo->pName, iCount );
}

//-----------------------------------------------------------------------------
// Purpose: These are thrown by hand, so their ammo is no use without the weapon
//-----------------------------------------------------------------------------
void CWeaponBox::GiveThrownWeapons( CBasePlayer *pPlayer )
{
	static const char *s_pszThrown[][2] =
	{
		{ "Grenade",	"weapon_handgrenade" },
		{ "Satchel",	"weapon_satchel" },
		{ "Snark",		"weapon_snark" },
		{ "TripMine",	"weapon_tripmine" },
	};

	for ( int i = 0 ; i < ARRAYSIZE( s_pszThrown ) ; i++ )
	{
		if ( pPlayer->GetAmmoCount( GetAmmoDef()->Index( s_pszThrown[ i ][ 0 ] ) ) <= 0 )
			continue;

		if ( pPlayer->Weapon_OwnsThisType( s_pszThrown[ i ][ 1 ] ) )
			continue;

		CBaseCombatWeapon *pWeapon = (CBaseCombatWeapon *)CBaseEntity::Create( s_pszThrown[ i ][ 1 ], pPlayer->GetAbsOrigin(), vec3_angle );
		if ( pWeapon )
		{
			pWeapon->AddSpawnFlags( SF_NORESPAWN );
			pWeapon->AddSolidFlags( FSOLID_NOT_SOLID );	// as a pickup would
			pWeapon->AddEffects( EF_NODRAW );
			GiveWeapon( pPlayer, pWeapon );	// without the ammo a new one comes with
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Don't leave hidden weapons behind when the box goes away
//-----------------------------------------------------------------------------
void CWeaponBox::UpdateOnRemove( void )
{
	for ( int i = 0 ; i < MAX_WEAPONS ; i++ )
	{
		if ( m_hWeapons[ i ] )
			UTIL_Remove( m_hWeapons[ i ] );
	}

	BaseClass::UpdateOnRemove();
}

//-----------------------------------------------------------------------------
// Purpose: Multiplayer death drop, after CBasePlayer::PackDeadPlayerItems in
//			the original HL1
//-----------------------------------------------------------------------------
void HL1_DropPlayerWeaponBox( CBasePlayer *pPlayer )
{
	int iWeaponRules = g_pGameRules->DeadPlayerWeapons( pPlayer );
	int iAmmoRules = g_pGameRules->DeadPlayerAmmo( pPlayer );

	if ( iWeaponRules == GR_PLR_DROP_GUN_NO && iAmmoRules == GR_PLR_DROP_AMMO_NO )
		return;

	CBaseCombatWeapon *pActive = pPlayer->GetActiveWeapon();

	// Note these before packing the weapon, which clears the active weapon
	int iActive1 = pActive ? pActive->GetPrimaryAmmoType() : -1;
	int iActive2 = pActive ? pActive->GetSecondaryAmmoType() : -1;

	if ( iWeaponRules == GR_PLR_DROP_GUN_ACTIVE && iAmmoRules == GR_PLR_DROP_AMMO_ACTIVE )
	{
		if ( !pActive || ( FClassnameIs( pActive, "weapon_satchel" ) && pPlayer->GetAmmoCount( iActive1 ) <= 0 ) )
			return;
	}

	// top up the clip of the dropped weapon from the player's reserve
	if ( iWeaponRules == GR_PLR_DROP_GUN_ACTIVE && pActive && pActive->UsesClipsForAmmo1() )
	{
		int iAdd = Min( pActive->GetMaxClip1() - pActive->Clip1(), pPlayer->GetAmmoCount( iActive1 ) );
		if ( iAdd > 0 )
		{
			pActive->m_iClip1 += iAdd;
			pPlayer->RemoveAmmo( iAdd, iActive1 );
		}
	}

	CWeaponBox *pBox = (CWeaponBox *)CBaseEntity::Create( "weaponbox", pPlayer->GetAbsOrigin(), QAngle( 0, pPlayer->EyeAngles().y, 0 ) );
	if ( !pBox )
		return;

	pBox->SetAbsVelocity( pPlayer->GetAbsVelocity() * 1.2 );	// the player's velocity, then some
	pBox->SetThink( &CBaseEntity::SUB_Remove );
	pBox->SetNextThink( gpGlobals->curtime + 120 );

	if ( iAmmoRules == GR_PLR_DROP_AMMO_ALL )
	{
		for ( int i = 1 ; i < MAX_AMMO_SLOTS ; i++ )
			pBox->PackPlayerAmmo( pPlayer, i );
	}
	else if ( iAmmoRules == GR_PLR_DROP_AMMO_ACTIVE )
	{
		if ( iActive1 >= 0 )
			pBox->PackPlayerAmmo( pPlayer, iActive1 );
		if ( iActive2 >= 0 && iActive2 != iActive1 )
			pBox->PackPlayerAmmo( pPlayer, iActive2 );
	}

	if ( iWeaponRules == GR_PLR_DROP_GUN_ACTIVE && pActive )
	{
		pBox->PackWeapon( pActive );
	}
	else if ( iWeaponRules == GR_PLR_DROP_GUN_ALL )
	{
		for ( int i = 0 ; i < pPlayer->WeaponCount() ; i++ )
		{
			if ( pPlayer->GetWeapon( i ) )
				pBox->PackWeapon( pPlayer->GetWeapon( i ) );
		}
	}
}
