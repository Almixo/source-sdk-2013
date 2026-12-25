//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "hl1mp_basecombatweapon_shared.h"

#include "effect_dispatch_data.h"

#ifdef CLIENT_DLL
	#include "c_te_effect_dispatch.h"
#else
	#include "te_effect_dispatch.h"
#endif

#include "hl1_player_shared.h"

LINK_ENTITY_TO_CLASS( basehl1mpcombatweapon, CBaseHL1MPCombatWeapon );

IMPLEMENT_NETWORKCLASS_ALIASED( BaseHL1MPCombatWeapon , DT_BaseHL1MPCombatWeapon )

BEGIN_NETWORK_TABLE( CBaseHL1MPCombatWeapon , DT_BaseHL1MPCombatWeapon )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CBaseHL1MPCombatWeapon )
END_PREDICTION_DATA()


CBaseHL1MPCombatWeapon::CBaseHL1MPCombatWeapon()
{
	SetPredictionEligible( true );
	AddSolidFlags( FSOLID_TRIGGER ); // Nothing collides with these but it gets touches.
}

static ConVar cl_enable_hl1_bullet_eject( "cl_enable_hl1_bullet_eject", "0", FCVAR_USERINFO | FCVAR_ARCHIVE, "Turns on/off Half-Life Source's coded in bullet eject." );

void CBaseHL1MPCombatWeapon::EjectShell( CBaseEntity *pPlayer, int iType )
{
	if ( !cl_enable_hl1_bullet_eject.GetBool() )
		return;

	// in multiplayer this is only for our own first person view; everyone else's
	// casings come from the player's firing animation event
#ifdef CLIENT_DLL
	if ( C_BasePlayer::ShouldDrawLocalPlayer() )
		return;
#else
	if ( g_pGameRules->IsMultiplayer() )
		return;
#endif

	QAngle angShellAngles = pPlayer->GetAbsAngles();

	Vector vecForward, vecRight, vecUp;
	AngleVectors( angShellAngles, &vecForward, &vecRight, &vecUp );

	Vector vecShellPosition = pPlayer->GetAbsOrigin() + pPlayer->GetViewOffset();
	switch ( iType )
	{
	case 0:
	default:
		vecShellPosition += vecRight * 4;
		vecShellPosition += vecUp * -12;
		vecShellPosition += vecForward * 20;
		break;
	case 1:
		vecShellPosition += vecRight * 6;
		vecShellPosition += vecUp * -12;
		vecShellPosition += vecForward * 32;
		break;
	}

	Vector vecShellVelocity	= vec3_origin; // pPlayer->GetAbsVelocity();
	vecShellVelocity += vecRight * random->RandomFloat( 50, 70 );
	vecShellVelocity += vecUp * random->RandomFloat( 100, 150 );
	vecShellVelocity += vecForward * 25;

	angShellAngles.x = 0;
	angShellAngles.z = 0;

	CEffectData	data;
	data.m_vStart	= vecShellVelocity;
	data.m_vOrigin	= vecShellPosition;
	data.m_vAngles	= angShellAngles;
	data.m_fFlags	= iType;

	DispatchEffect( "HL1ShellEject", data );
}


#ifdef CLIENT_DLL

void CBaseHL1MPCombatWeapon::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( GetPredictable() && !ShouldPredict() )
		ShutdownPredictable();
}


bool CBaseHL1MPCombatWeapon::ShouldPredict()
{
	if ( GetOwner() && GetOwner() == C_BasePlayer::GetLocalPlayer() )
		return true;

	return BaseClass::ShouldPredict();
}


void CBaseHL1MPCombatWeapon::ApplyBoneMatrixTransform( matrix3x4_t& transform )
{
	BaseClass::ApplyBoneMatrixTransform( transform );

	float scale = GetModelScale();
	if ( scale != 1.0f )
	{
		VectorScale( transform[2], scale, transform[2] );
	}
}

#endif


#ifdef CLIENT_DLL
// in third person the viewmodel is hidden but still animating, so keep its flashes
// and casings to first person
bool CBaseHL1MPCombatWeapon::OnFireEvent( C_BaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options )
{
	// 6001 ejects a casing
	if ( ( IsMuzzleFlashAnimEvent( event ) || event == 6001 ) && C_BasePlayer::ShouldDrawLocalPlayer() )
		return true;

	return BaseClass::OnFireEvent( pViewModel, origin, angles, event, options );
}
#endif


bool CBaseHL1MPCombatWeapon::IsPredicted() const
{ 
	return true;
}


CBasePlayer* CBaseHL1MPCombatWeapon::GetPlayerOwner() const
{
	return dynamic_cast< CBasePlayer* >( GetOwner() );
}


void CBaseHL1MPCombatWeapon::WeaponSound( WeaponSound_t sound_type, float soundtime /* = 0.0f */ )
{
#ifdef CLIENT_DLL
	// If we have some sounds from the weapon classname.txt file, play a random one of them
	const char *shootsound = GetWpnData().aShootSounds[ sound_type ]; 
	if ( !shootsound || !shootsound[0] )
		return;

	CBroadcastRecipientFilter filter; // this is client side only
	if ( !te->CanPredict() )
		return;
				
	CBaseEntity::EmitSound( filter, GetPlayerOwner()->entindex(), shootsound, &GetPlayerOwner()->GetAbsOrigin() ); 
#else
	BaseClass::WeaponSound( sound_type, soundtime );
#endif
}
