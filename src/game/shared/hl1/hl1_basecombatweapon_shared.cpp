//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#ifndef CLIENT_DLL
#include "filesystem.h"
#endif
#include "hl1_basecombatweapon_shared.h"

#ifdef CLIENT_DLL
#include "prediction.h"
#include "hud.h"
#include "hud_crosshair.h"
#include "hl1_hud_numbers.h"
#include "c_te_effect_dispatch.h"
#include "cl_animevent.h"
#else
#include "soundent.h"
#include "te_effect_dispatch.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( basehl1combatweapon, CBaseHL1CombatWeapon );

IMPLEMENT_NETWORKCLASS_ALIASED( BaseHL1CombatWeapon, DT_BaseHL1CombatWeapon )

BEGIN_NETWORK_TABLE( CBaseHL1CombatWeapon, DT_BaseHL1CombatWeapon )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CBaseHL1CombatWeapon )
END_PREDICTION_DATA()

CBaseHL1CombatWeapon::CBaseHL1CombatWeapon( void )
{
	// the client never predicts it without this, whatever ShouldPredict() says
	SetPredictionEligible( true );
}

void CBaseHL1CombatWeapon::Spawn( void )
{
	Precache();

	SetSolid( SOLID_BBOX );
	m_flNextEmptySoundTime = 0.0f;

	// Weapons won't show up in trace calls if they are being carried...
	RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );

	m_iState = WEAPON_NOT_CARRIED;
	m_nViewModelIndex = 0;

	// If I use clips, set my clips to the default
	if ( UsesClipsForAmmo1() )
	{
		m_iClip1 = GetDefaultClip1();
	}
	else
	{
		SetPrimaryAmmoCount( GetDefaultClip1() );
		m_iClip1 = WEAPON_NOCLIP;
	}
	if ( UsesClipsForAmmo2() )
	{
		m_iClip2 = GetDefaultClip2();
	}
	else
	{
		SetSecondaryAmmoCount( GetDefaultClip2() );
		m_iClip2 = WEAPON_NOCLIP;
	}

	SetModel( GetWorldModel() );

#if !defined( CLIENT_DLL )
	FallInit();
	SetCollisionGroup( COLLISION_GROUP_WEAPON );

	m_takedamage = DAMAGE_EVENTS_ONLY;

	SetBlocksLOS( false );

	// Default to non-removeable, because we don't want the
	// game_weapon_manager entity to remove weapons that have
	// been hand-placed by level designers. We only want to remove
	// weapons that have been dropped by NPC's.
	SetRemoveable( false );
#endif

	// Make weapons easier to pick up in MP.
	if ( g_pGameRules->IsMultiplayer() )
	{
		CollisionProp()->UseTriggerBounds( true, 36 );
	}
	else
	{
		CollisionProp()->UseTriggerBounds( true, 24 );
	}

	// Use more efficient bbox culling on the client. Otherwise, it'll setup bones for most
	// characters even when they're not in the frustum.
	AddEffects( EF_BONEMERGE_FASTCULL );
}

#if !defined( CLIENT_DLL )
//-----------------------------------------------------------------------------
// Purpose: Settle map-placed weapons onto the floor, as CHL1Item does for ammo.
//-----------------------------------------------------------------------------
void CBaseHL1CombatWeapon::Activate( void )
{
	BaseClass::Activate();

	if ( GetOwner() || HasSpawnFlags( SF_WEAPON_START_CONSTRAINED ) )
		return;

	UTIL_DropToFloor( this, MASK_SOLID );
}
#endif

#if defined( CLIENT_DLL )

float CBaseHL1CombatWeapon::CalcViewmodelBob( void )
{
	return HL1_CalcBob( ToBasePlayer( GetOwner() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Half-Life's view model movement, from V_CalcNormalRefdef
//-----------------------------------------------------------------------------
void CBaseHL1CombatWeapon::AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles )
{
	Vector	forward;
	AngleVectors( angles, &forward );

	float flBob = CalcViewmodelBob();

	// the origin already rides the camera's bob, the gun is also pushed out and tipped
	VectorMA( origin, flBob * 0.4f, forward, origin );
	origin[2] -= 1.0f;

	angles[ YAW ]	-= flBob * 0.5f;
	angles[ ROLL ]	-= flBob;
	angles[ PITCH ]	+= flBob * 0.3f;
}

//-----------------------------------------------------------------------------
// Purpose: The base choice of crosshair, with the sharper art on a bigger HUD
//-----------------------------------------------------------------------------
void CBaseHL1CombatWeapon::DrawCrosshair( void )
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	CHudCrosshair *pCrosshair = GET_HUDELEMENT( CHudCrosshair );
	if ( !pPlayer || !pCrosshair )
		return;

	bool bOnTarget = ( m_iState == WEAPON_IS_ONTARGET );
	Color clr = gHUD.m_clrNormal;
	clr[3] = 255;

	CHudTexture *pIcon;
	if ( pPlayer->GetFOV() >= 90 )
	{
		pIcon = GetWpnData().iconCrosshair;
		if ( bOnTarget && GetWpnData().iconAutoaim )
			pIcon = GetWpnData().iconAutoaim;
	}
	else
	{
		clr.SetColor( 255, 255, 255, 255 );
		pIcon = GetWpnData().iconZoomedCrosshair;
		if ( bOnTarget && GetWpnData().iconZoomedAutoaim )
			pIcon = GetWpnData().iconZoomedAutoaim;
	}

	if ( pIcon )
	{
		pCrosshair->SetCrosshair( HL1_HudArt( pIcon ), clr );
	}
	else
	{
		pCrosshair->ResetCrosshair();
	}
}

#else

Vector CBaseHL1CombatWeapon::GetSoundEmissionOrigin() const
{
	if ( gpGlobals->maxClients == 1 || !GetOwner() )
		return CBaseCombatWeapon::GetSoundEmissionOrigin();

	// TEMP fix for HL1MP... sounds are sometimes being emitted underneath the ground
	return GetOwner()->GetSoundEmissionOrigin();
}

#endif

bool HL1_IsFirstTimePredicted( void )
{
#ifdef CLIENT_DLL
	return prediction->IsFirstTimePredicted();
#else
	return true;
#endif
}

#ifdef CLIENT_DLL
bool CBaseHL1CombatWeapon::ShouldPredict( void )
{
	if ( GetOwner() && GetOwner() == C_BasePlayer::GetLocalPlayer() )
		return true;

	return BaseClass::ShouldPredict();
}

void CBaseHL1CombatWeapon::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	// stop predicting a weapon we no longer carry
	if ( GetPredictable() && !ShouldPredict() )
		ShutdownPredictable();
}

// only a carried weapon uses the p_ model; lying on the ground it is the w_ model
int CBaseHL1CombatWeapon::GetWorldModelIndex( void )
{
	char szHeld[MAX_PATH];
	if ( GetOwner() && GetHeldModel( szHeld, sizeof( szHeld ) ) )
	{
		int iIndex = modelinfo->GetModelIndex( szHeld );
		if ( iIndex > 0 )
			return iIndex;
	}

	return BaseClass::GetWorldModelIndex();
}
#endif

#define HL1_DRAW_TIME	0.5f

void CBaseHL1CombatWeapon::Precache()
{
	BaseClass::Precache();

	PrecacheScriptSound( "BaseCombatWeapon.WeaponDrop" );

#ifndef CLIENT_DLL
	// without a p_ model the weapon is carried as its w_ model
	char szHeld[MAX_PATH];
	if ( GetHeldModel( szHeld, sizeof( szHeld ) ) && filesystem->FileExists( szHeld, "GAME" ) )
	{
		PrecacheModel( szHeld );
	}
#endif
}

const char *CBaseHL1CombatWeapon::GetHeldModel( char *pszBuffer, int nSize ) const
{
	const char *pszWorld = GetWorldModel();
	if ( !pszWorld || V_strnicmp( pszWorld, "models/w_", 9 ) )
		return NULL;

	V_snprintf( pszBuffer, nSize, "models/p_%s", pszWorld + 9 );
	return pszBuffer;
}

bool CBaseHL1CombatWeapon::DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt )
{
	// the base resets these, but as in Half-Life a weapon's own delay outlasts being put away
	const float flNextPrimary = m_flNextPrimaryAttack;
	const float flNextSecondary = m_flNextSecondaryAttack;

	if ( !BaseClass::DefaultDeploy( szViewModel, szWeaponModel, iActivity, szAnimExt ) )
		return false;

	float flReady = gpGlobals->curtime + HL1_DRAW_TIME;
	if ( GetOwner() )
	{
		GetOwner()->SetNextAttack( flReady );
	}
	m_flNextPrimaryAttack = Max( flNextPrimary, flReady );
	m_flNextSecondaryAttack = Max( flNextSecondary, flReady );
	SetWeaponIdleTime( gpGlobals->curtime + 1.0f );

	return true;
}

bool CBaseHL1CombatWeapon::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	// putting it away calls off a reload, so the wait for that goes too
	if ( m_bInReload )
	{
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime;
	}

	return BaseClass::Holster( pSwitchingTo );
}

bool CBaseHL1CombatWeapon::DefaultReload( int iClipSize1, int iClipSize2, int iActivity )
{
	if ( !BaseClass::DefaultReload( iClipSize1, iClipSize2, iActivity ) )
		return false;

	SetWeaponIdleTime( gpGlobals->curtime + 3.0f );

	if ( GetReloadTime() > 0.0f && GetOwner() )
	{
		float flDone = gpGlobals->curtime + GetReloadTime();
		GetOwner()->SetNextAttack( flDone );
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = flDone;
	}

	return true;
}

bool CBaseHL1CombatWeapon::Reload( void )
{
	return DefaultReload( GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD );
}

void CBaseHL1CombatWeapon::SendWeaponSequence( const char *pszName )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return;

	CBaseViewModel *pViewModel = pOwner->GetViewModel( m_nViewModelIndex );
	if ( !pViewModel )
		return;

	// does nothing if the model has no such animation
	SendViewModelAnim( pViewModel->LookupSequence( pszName ) );
}

static ConVar cl_enable_hl1_bullet_eject( "cl_enable_hl1_bullet_eject", "0", FCVAR_USERINFO | FCVAR_ARCHIVE, "Turns on/off Half-Life Source's coded in bullet eject." );

//-----------------------------------------------------------------------------
// Purpose: Half-Life: Source's casing, thrown from code, for view models that
//			don't eject their own
//-----------------------------------------------------------------------------
void CBaseHL1CombatWeapon::EjectShell( CBaseEntity *pPlayer, int iType )
{
	if ( !cl_enable_hl1_bullet_eject.GetBool() )
		return;

#ifndef CLIENT_DLL
	// in multiplayer each client throws its own
	if ( g_pGameRules->IsMultiplayer() )
		return;
#endif

	QAngle angShellAngles = pPlayer->EyeAngles();	// the body follows the feet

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

	Vector vecShellVelocity = vec3_origin;
	vecShellVelocity += vecRight * RandomFloat( 50, 70 );
	vecShellVelocity += vecUp * RandomFloat( 100, 150 );
	vecShellVelocity += vecForward * 25;

	angShellAngles.x = 0;
	angShellAngles.z = 0;

	CEffectData	data;
	data.m_vStart = vecShellVelocity;
	data.m_vOrigin = vecShellPosition;
	data.m_vAngles = angShellAngles;
	data.m_fFlags = iType;

	DispatchEffect( "HL1ShellEject", data );
}

#ifdef CLIENT_DLL
//-----------------------------------------------------------------------------
// Purpose: With the coded casing turned on, leave out the view model's own, so
//			that there aren't two
//-----------------------------------------------------------------------------
bool CBaseHL1CombatWeapon::OnFireEvent( C_BaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if ( event == CL_EVENT_EJECTBRASS1 && HasCodedShell() && cl_enable_hl1_bullet_eject.GetBool() )
	{
		// only where EjectShell() throws one instead: our own shots, which in
		// multiplayer it can only do while predicting them
		if ( GetOwner() == C_BasePlayer::GetLocalPlayer() && ( !g_pGameRules->IsMultiplayer() || ConVarRef( "cl_predict" ).GetBool() ) )
			return true;
	}

	return BaseClass::OnFireEvent( pViewModel, origin, angles, event, options );
}
#endif

void CBaseHL1CombatWeapon::MakeWeaponNoise( int iVolume )
{
#ifndef CLIENT_DLL
	CBaseEntity *pOwner = GetOwner();
	if ( pOwner )
	{
		CSoundEnt::InsertSound( SOUND_COMBAT, pOwner->GetAbsOrigin(), iVolume, iVolume / 250.0f, pOwner, SOUNDENT_CHANNEL_WEAPON );
	}
#endif
}
