//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "hl1_basecombatweapon_shared.h"

LINK_ENTITY_TO_CLASS( basehl1combatweapon, CBaseHL1CombatWeapon );

IMPLEMENT_NETWORKCLASS_ALIASED( BaseHL1CombatWeapon, DT_BaseHL1CombatWeapon )

BEGIN_NETWORK_TABLE( CBaseHL1CombatWeapon, DT_BaseHL1CombatWeapon )
#ifndef CLIENT_DLL
 /*   SendPropExclude( "DT_AnimTimeMustBeFirst", "m_flAnimTime" ),
    SendPropExclude( "DT_BaseAnimating", "m_nSequence" ),*/

    SendPropInt( SENDINFO( m_iPlayerModelIndex ) ),
#else
    RecvPropInt( RECVINFO( m_iPlayerModelIndex ) ), 
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CBaseHL1CombatWeapon )
#ifdef CLIENT_DLL
	DEFINE_FIELD( m_bEmptySoundPlayed, FIELD_BOOLEAN ),
#endif
END_PREDICTION_DATA()


//-----------------------------------------------------------------------------
// Purpose: Click on an empty weapon, once for each time fire is held
//-----------------------------------------------------------------------------
bool CBaseHL1CombatWeapon::PlayEmptySound( void )
{
	if ( m_bEmptySoundPlayed )
		return false;

	m_bEmptySoundPlayed = true;
	WeaponSound( EMPTY );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: As in Half-Life, only one of alt fire, fire and reload is acted on
//			each frame, in that order, and an empty weapon is only reloaded or
//			switched away from once the fire buttons are let go
//-----------------------------------------------------------------------------
void CBaseHL1CombatWeapon::ItemPostFrame( void )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return;

	UpdateAutoFire();

	m_fFireDuration = ( pOwner->m_nButtons & IN_ATTACK ) ? ( m_fFireDuration + gpGlobals->frametime ) : 0.0f;

	// finish a reload that has run its time
	if ( UsesClipsForAmmo1() )
		CheckReload();

	const bool bUnderwater = pOwner->GetWaterLevel() == 3;

	if ( ( pOwner->m_nButtons & IN_ATTACK2 ) && CanPerformSecondaryAttack() )
	{
		if ( UsesSecondaryAmmo() && pOwner->GetAmmoCount( m_iSecondaryAmmoType ) <= 0 )
			m_bFireOnEmpty = true;

		if ( bUnderwater && !m_bAltFiresUnderwater )
		{
			PlayEmptySound();
			m_flNextSecondaryAttack = gpGlobals->curtime + 0.15f;
			return;
		}

		SecondaryAttack();

		// secondary ammo has no reload of its own
		if ( UsesClipsForAmmo2() && m_iClip2 < 1 )
		{
			pOwner->RemoveAmmo( 1, m_iSecondaryAmmoType );
			m_iClip2 = m_iClip2 + 1;
		}
	}
	else if ( ( pOwner->m_nButtons & IN_ATTACK ) && m_flNextPrimaryAttack <= gpGlobals->curtime )
	{
		// the weapon decides what firing on empty does
		if ( UsesClipsForAmmo1() ? ( m_iClip1 <= 0 ) : ( pOwner->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 ) )
			m_bFireOnEmpty = true;

		if ( bUnderwater && !m_bFiresUnderwater )
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
			return;
		}

		// a fresh press must not catch up on time spent not firing
		if ( ( pOwner->m_afButtonPressed & IN_ATTACK ) || ( pOwner->m_afButtonReleased & IN_ATTACK2 ) )
			m_flNextPrimaryAttack = gpGlobals->curtime;

		PrimaryAttack();

#ifdef CLIENT_DLL
		pOwner->SetFiredWeapon( true );
#endif
	}
	else if ( ( pOwner->m_nButtons & IN_RELOAD ) && UsesClipsForAmmo1() && !m_bInReload )
	{
		Reload();
		m_fFireDuration = 0.0f;
	}
	else if ( !( pOwner->m_nButtons & ( IN_ATTACK | IN_ATTACK2 ) ) )
	{
		m_bFireOnEmpty = false;
		m_bEmptySoundPlayed = false;

		if ( !HasAnyAmmo() )
		{
			if ( m_flNextPrimaryAttack < gpGlobals->curtime && !( GetWeaponFlags() & ITEM_FLAG_NOAUTOSWITCHEMPTY ) &&
				 g_pGameRules->SwitchToNextBestWeapon( pOwner, this ) )
			{
				m_flNextPrimaryAttack = gpGlobals->curtime + 0.3f;
				return;
			}
		}
		else if ( UsesClipsForAmmo1() && m_iClip1 == 0 && !( GetWeaponFlags() & ITEM_FLAG_NOAUTORELOAD ) &&
				  m_flNextPrimaryAttack < gpGlobals->curtime )
		{
			if ( Reload() )
				return;
		}

		if ( !m_bInReload )
			WeaponIdle();
	}
}

void CBaseHL1CombatWeapon::Spawn( void )
{
	m_bEmptySoundPlayed = false;

	Precache();

	SetSolid( SOLID_BBOX );
	m_flNextEmptySoundTime = 0.0f;

	// Weapons won't show up in trace calls if they are being carried...
	RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );

	m_iState = WEAPON_NOT_CARRIED;
	// Assume 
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

	//Make weapons easier to pick up in MP.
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
	AddEffects( EF_NOSHADOW );
}

bool CBaseHL1CombatWeapon::DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt )
{
	m_bEmptySoundPlayed = false;

	if ( !BaseClass::DefaultDeploy( szViewModel, szWeaponModel, iActivity, szAnimExt ) )
		return false;

	// the base waits for the whole draw animation
	const float flReady = gpGlobals->curtime + GetDeployTime();

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner )
		pOwner->SetNextAttack( flReady );

	m_flNextPrimaryAttack = flReady;
	m_flNextSecondaryAttack = flReady;

	// not the length of the draw animation
	SetWeaponIdleTime( gpGlobals->curtime + 1.0f );

	return true;
}

// hides the base version, which isn't virtual
bool CBaseHL1CombatWeapon::DefaultReload( int iClipSize1, int iClipSize2, int iActivity )
{
	if ( !BaseClass::DefaultReload( iClipSize1, iClipSize2, iActivity ) )
		return false;

	if ( GetReloadTime() > 0.0f )
	{
		const float flReady = gpGlobals->curtime + GetReloadTime();

		CBaseCombatCharacter *pOwner = GetOwner();
		if ( pOwner )
			pOwner->SetNextAttack( flReady );

		m_flNextPrimaryAttack = flReady;
		m_flNextSecondaryAttack = flReady;
	}

	// weapons with a shorter or longer wait set it after this
	SetWeaponIdleTime( gpGlobals->curtime + 3.0f );

	return true;
}

bool CBaseHL1CombatWeapon::Reload( void )
{
	return DefaultReload( GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD );
}

const char *CBaseHL1CombatWeapon::GetPModel(void) const
{
	// weapons without a p_ model are carried as their w_ model
	return GetWpnData().szPModel[0] ? GetWpnData().szPModel : GetWorldModel();
}

void CBaseHL1CombatWeapon::OnPickedUp( CBaseCombatCharacter *pNewOwner )
{
    BaseClass::OnPickedUp( pNewOwner );

    m_iWorldModelIndex = GetPlayerModelIndex();
}

void CBaseHL1CombatWeapon::Detach( void )
{
    BaseClass::Detach();

    m_iWorldModelIndex = GetWorldModelIndex();
}

#if defined( CLIENT_DLL )

#define	HL1_BOB_CYCLE_MIN	1.0f
#define	HL1_BOB_CYCLE_MAX	0.45f
#define	HL1_BOB			0.002f
#define	HL1_BOB_UP		0.5f

float	g_lateralBob;
float	g_verticalBob;

static ConVar	cl_bobcycle( "cl_bobcycle","0.8" );
static ConVar	cl_bob( "cl_bob","0.002" );
static ConVar	cl_bobup( "cl_bobup","0.5" );

// Register these cvars if needed for easy tweaking
static ConVar	v_iyaw_cycle( "v_iyaw_cycle", "2"/*, FCVAR_UNREGISTERED*/ );
static ConVar	v_iroll_cycle( "v_iroll_cycle", "0.5"/*, FCVAR_UNREGISTERED*/ );
static ConVar	v_ipitch_cycle( "v_ipitch_cycle", "1"/*, FCVAR_UNREGISTERED*/ );
static ConVar	v_iyaw_level( "v_iyaw_level", "0.3"/*, FCVAR_UNREGISTERED*/ );
static ConVar	v_iroll_level( "v_iroll_level", "0.1"/*, FCVAR_UNREGISTERED*/ );
static ConVar	v_ipitch_level( "v_ipitch_level", "0.3"/*, FCVAR_UNREGISTERED*/ );

//-----------------------------------------------------------------------------
// Purpose: 
// Output : float
//-----------------------------------------------------------------------------
float CBaseHL1CombatWeapon::CalcViewmodelBob( void )
{
	static	float bobtime;
	static	float lastbobtime;
	float	cycle;
	
	CBasePlayer *player = ToBasePlayer( GetOwner() );
	//Assert( player );

	//NOTENOTE: For now, let this cycle continue when in the air, because it snaps badly without it

	if ( ( !gpGlobals->frametime ) || ( !player ) )
	{
		//NOTENOTE: We don't use this return value in our case (need to restructure the calculation function setup!)
		return 0.0f;// just use old value
	}

	//Find the speed of the player
	float speed = player->GetLocalVelocity().Length2D();

	//FIXME: This maximum speed value must come from the server.
	//		 MaxSpeed() is not sufficient for dealing with sprinting - jdw

	speed = clamp( speed, -320, 320 );

	float bob_offset = RemapVal( speed, 0, 320, 0.0f, 1.0f );
	
	bobtime += ( gpGlobals->curtime - lastbobtime ) * bob_offset;
	lastbobtime = gpGlobals->curtime;

	//Calculate the vertical bob
	cycle = bobtime - (int)(bobtime/HL1_BOB_CYCLE_MAX)*HL1_BOB_CYCLE_MAX;
	cycle /= HL1_BOB_CYCLE_MAX;

	if ( cycle < HL1_BOB_UP )
	{
		cycle = M_PI * cycle / HL1_BOB_UP;
	}
	else
	{
		cycle = M_PI + M_PI*(cycle-HL1_BOB_UP)/(1.0 - HL1_BOB_UP);
	}
	
	g_verticalBob = speed*0.005f;
	g_verticalBob = g_verticalBob*0.3 + g_verticalBob*0.7*sin(cycle);

	g_verticalBob = clamp( g_verticalBob, -7.0f, 4.0f );

	//Calculate the lateral bob
	cycle = bobtime - (int)(bobtime/HL1_BOB_CYCLE_MAX*2)*HL1_BOB_CYCLE_MAX*2;
	cycle /= HL1_BOB_CYCLE_MAX*2;

	if ( cycle < HL1_BOB_UP )
	{
		cycle = M_PI * cycle / HL1_BOB_UP;
	}
	else
	{
		cycle = M_PI + M_PI*(cycle-HL1_BOB_UP)/(1.0 - HL1_BOB_UP);
	}

	g_lateralBob = speed*0.005f;
	g_lateralBob = g_lateralBob*0.3 + g_lateralBob*0.7*sin(cycle);
	g_lateralBob = clamp( g_lateralBob, -7.0f, 4.0f );
	
	//NOTENOTE: We don't use this return value in our case (need to restructure the calculation function setup!)
	return 0.0f;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &origin - 
//			&angles - 
//			viewmodelindex - 
//-----------------------------------------------------------------------------
void CBaseHL1CombatWeapon::AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles )
{
	Vector	forward, right;
	AngleVectors( angles, &forward, &right, nullptr );

	CalcViewmodelBob();

	// Apply bob, but scaled down to 40%
	VectorMA( origin, g_verticalBob * 0.1f, forward, origin );
	
	// Z bob a bit more
	origin[2] += g_verticalBob * 0.1f;
	
	// bob the angles
	angles[ ROLL ]	+= g_verticalBob * 0.5f;
	angles[ PITCH ]	-= g_verticalBob * 0.4f;

	angles[ YAW ]	-= g_lateralBob  * 0.3f;

	VectorMA( origin, g_lateralBob * 0.8f, right, origin );
}
#endif