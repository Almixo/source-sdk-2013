//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//


#include "cbase.h"
#include "c_weapon__stubs.h"
#include "hl1mp_basecombatweapon_shared.h"


STUB_WEAPON_CLASS( foo_weapon_basebludgeonweapon, BaseBludgeonWeapon, C_BaseCombatWeapon );

STUB_WEAPON_CLASS( cycler_weapon, WeaponCycler, C_BaseCombatWeapon );
//STUB_WEAPON_CLASS( weapon_physcannon, PhysgunCannon, C_BaseCombatWeapon );

// HL1 stuff
//STUB_WEAPON_CLASS( weapon_357,			Weapon357,			C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_crossbow,		WeaponCrossbow,		C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_crowbar,		WeaponCrowbar,		C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_egon,			WeaponEgon,			C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_gauss,		WeaponGauss,		C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_glock,		WeaponGlock,		C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_handgrenade,	WeaponHandGrenade,	C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_hornetgun,	WeaponHgun,			C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_mp5,			WeaponMP5,			C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_rpg,			WeaponRPG,			C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_satchel,		WeaponSatchel,		C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_shotgun,		WeaponShotgun,		C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_snark,		WeaponSnark,		C_BaseHL1MPCombatWeapon );
// The stub's base must match the server class: custom builds use hl1mp_weapon_tripmine.cpp,
// HL1 builds use server/hl1/hl1_weapon_tripmine.cpp.
#ifdef CUSTOM_CLIENT_DLL
STUB_WEAPON_CLASS( weapon_tripmine,		WeaponTripMine,		C_BaseHL1MPCombatWeapon );
#else
STUB_WEAPON_CLASS( weapon_tripmine,		WeaponTripMine,		C_BaseHL1CombatWeapon );
#endif
//STUB_WEAPON_CLASS( weapon_cubemap,		WeaponCubemap,		C_BaseCombatWeapon );
STUB_WEAPON_CLASS( weapon_displacer_sv, Displacer_sv,		C_BaseHL1CombatWeapon );

// DoD weps
//STUB_WEAPON_CLASS( weapon_garand,		M1Rifle,			C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_colt,			Colt,				C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_kar98,		Kar98,				C_BaseHL1CombatWeapon );
//STUB_WEAPON_CLASS( weapon_luger,		Luger,				C_BaseHL1CombatWeapon );