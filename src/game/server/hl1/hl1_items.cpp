//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_items.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

void CHL1Item::Spawn( void )
{
	SetMoveType( MOVETYPE_FLYGRAVITY );
	SetSolid( SOLID_BBOX );
	// only a trigger, as in Half-Life, so that shots go through
	AddSolidFlags( FSOLID_NOT_SOLID | FSOLID_NOT_STANDABLE | FSOLID_TRIGGER );
	CollisionProp()->UseTriggerBounds( true, 24.0f );

	SetCollisionGroup( COLLISION_GROUP_DEBRIS );

	SetTouch( &CItem::ItemTouch );

#ifdef HL1_DLL
	if ( g_pGameRules->IsMultiplayer() )
		AddEffects( EF_NOSHADOW );
#endif

}

void CHL1Item::Activate( void )
{
	BaseClass::Activate();

	if ( UTIL_DropToFloor( this, MASK_SOLID ) == 0 )
	{
		Warning( "Item %s fell out of level at %f,%f,%f\n", GetClassname(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
		UTIL_Remove( this );
		return;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Come back after a multiplayer pickup. CItem's version makes a physics
//			object, which would fall out of the world as ours are not solid.
//-----------------------------------------------------------------------------
void CHL1Item::Materialize( void )
{
	if ( IsEffectActive( EF_NODRAW ) )
	{
		EmitSound( "Item.Materialize" );
		RemoveEffects( EF_NODRAW );
		DoMuzzleFlash();
	}

	SetTouch( &CItem::ItemTouch );
}
