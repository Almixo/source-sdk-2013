//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
//
//=============================================================================

#include "cbase.h"
#ifndef CLIENT_DLL
#include "soundent.h"
#endif
#include "in_buttons.h"
#include "hl1_weapon_rpg.h"
#ifndef CLIENT_DLL
#include "saverestore_utlvector.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar sk_plr_dmg_rpg;

#ifndef CLIENT_DLL
void TE_BeamFollow( IRecipientFilter& filter, float delay,
	int iEntIndex, int modelIndex, int haloIndex, float life, float width, float endWidth,
	float fadeLength, float r, float g, float b, float a );

//=============================================================================
// RPG Rocket
//=============================================================================

BEGIN_DATADESC( CRpgRocket )
	DEFINE_FIELD( m_hOwner,			FIELD_EHANDLE ),
	DEFINE_FIELD( m_vecAbsVelocity,	FIELD_VECTOR ),
	DEFINE_FIELD( m_flIgniteTime,	FIELD_TIME ),

	// Function Pointers
	DEFINE_ENTITYFUNC( RocketTouch ),
	DEFINE_THINKFUNC( IgniteThink ),
	DEFINE_THINKFUNC( SeekThink ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( rpg_rocket, CRpgRocket );

IMPLEMENT_SERVERCLASS_ST( CRpgRocket, DT_RpgRocket )
END_SEND_TABLE()

CRpgRocket::CRpgRocket()
{
}

void CRpgRocket::Precache( void )
{
	PrecacheModel( "models/rpgrocket.mdl" );
	PrecacheModel( "sprites/animglow01.vmt" );

	PrecacheScriptSound( "Weapon_RPG.RocketIgnite" );

	m_iTrail = PrecacheModel( "sprites/smoke.vmt" );
}

void CRpgRocket::Spawn( void )
{
	Precache();

	SetSolid( SOLID_BBOX );
	SetModel( "models/rpgrocket.mdl" );
	UTIL_SetSize( this, -Vector( 0, 0, 0 ), Vector( 0, 0, 0 ) );

	SetTouch( &CRpgRocket::RocketTouch );

	SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );
	SetThink( &CRpgRocket::IgniteThink );

	SetNextThink( gpGlobals->curtime + 0.4f );

	QAngle angAngs;
	Vector vecFwd;

	angAngs = GetAbsAngles();
	angAngs.x -= 30;
	AngleVectors( angAngs, &vecFwd );
	SetAbsVelocity( vecFwd * 250 );

	SetGravity( 0.5 );

	m_flDamage	= sk_plr_dmg_rpg.GetFloat();
	m_DmgRadius	= m_flDamage * 2.5;
}

void CRpgRocket::RocketTouch( CBaseEntity *pOther )
{
	if ( !pOther->IsSolid() || pOther->IsSolidFlagSet( FSOLID_VOLUME_CONTENTS ) )
		return;

	if ( m_hOwner != NULL )
	{
		m_hOwner->NotifyRocketDied( this );
	}

	StopSound( entindex(), "Weapon_RPG.RocketIgnite" );

	// flew out of the level: gone without going off against the sky
	if ( GetTouchTrace().surface.flags & SURF_SKY )
	{
		UTIL_Remove( this );
		return;
	}

	ExplodeTouch( pOther );
}

void CRpgRocket::IgniteThink( void )
{
	SetMoveType( MOVETYPE_FLY );

	AddEffects( EF_DIMLIGHT );

	CPASAttenuationFilter filter( this );
	EmitSound( filter, entindex(), "Weapon_RPG.RocketIgnite" );

	SetThink( &CRpgRocket::SeekThink );
	SetNextThink( gpGlobals->curtime + 0.1f );

	CBroadcastRecipientFilter filter1;
	TE_BeamFollow( filter1, 0.0,
		entindex(),
		m_iTrail,
		0,
		4,
		5,
		5,
		0,
		224,
		224,
		255,
		255 );

	m_flIgniteTime = gpGlobals->curtime;
}

#define	RPG_HOMING_SPEED	0.125f

void CRpgRocket::SeekThink( void )
{
	CBaseEntity *pOther = NULL;
	Vector vecTarget;
	Vector vecFwd;
	Vector vecDir;
	float flDist, flMax, flDot;
	trace_t tr;

	AngleVectors( GetAbsAngles(), &vecFwd );

	vecTarget = vecFwd;
	flMax = 4096;

	// Only players aim rockets. A func_tankrocket's flies straight, instead of
	// chasing whichever RPG dot it can see.
	CBaseEntity *pShooter = GetOwnerEntity();
	bool bSeekDots = ( pShooter == NULL || pShooter->IsPlayer() );

	// Examine all entities within a reasonable radius
	while ( bSeekDots && ( pOther = gEntList.FindEntityByClassname( pOther, "laser_spot" ) ) != NULL )
	{
		CLaserDot *pDot = static_cast<CLaserDot*>( pOther );

		if ( pDot->IsActive() )
		{
			UTIL_TraceLine( GetAbsOrigin(), pDot->GetAbsOrigin(), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );
			if ( tr.fraction >= 0.90 )
			{
				vecDir = pDot->GetAbsOrigin() - GetAbsOrigin();
				flDist = VectorLength( vecDir );
				VectorNormalize( vecDir );
				flDot = DotProduct( vecFwd, vecDir );
				if ( ( flDot > 0 ) && ( flDist * ( 1 - flDot ) < flMax ) )
				{
					flMax = flDist * (1 - flDot);
					vecTarget = vecDir;
				}
			}
		}
	}

	QAngle vecAng;
	VectorAngles( vecTarget, vecAng );
	SetAbsAngles( vecAng );

	// this acceleration and turning math is totally wrong, but it seems to respond well so don't change it.
	float flSpeed = GetAbsVelocity().Length();
	if ( gpGlobals->curtime - m_flIgniteTime < 1.0 )
	{
		SetAbsVelocity( GetAbsVelocity() * 0.2 + vecTarget * (flSpeed * 0.8 + 400) );
		if ( GetWaterLevel() == 3 )
		{
			// go slow underwater
			if ( GetAbsVelocity().Length() > 300 )
			{
				Vector vecVel = GetAbsVelocity();
				VectorNormalize( vecVel );
				SetAbsVelocity( vecVel * 300 );
			}

			UTIL_BubbleTrail( GetAbsOrigin() - GetAbsVelocity() * 0.1, GetAbsOrigin(), 4 );
		}
		else
		{
			if ( GetAbsVelocity().Length() > 2000 )
			{
				Vector vecVel = GetAbsVelocity();
				VectorNormalize( vecVel );
				SetAbsVelocity( vecVel * 2000 );
			}
		}
	}
	else
	{
		if ( IsEffectActive( EF_DIMLIGHT ) )
		{
			ClearEffects();
			StopSound( entindex(), "Weapon_RPG.RocketIgnite" );
		}

		SetAbsVelocity( GetAbsVelocity() * 0.2 + vecTarget * flSpeed * 0.798 );

		if ( GetWaterLevel() == 0 && GetAbsVelocity().Length() < 1500 )
		{
			Detonate();
		}
	}

	if ( m_hOwner != NULL && m_hOwner->GetOwner() != NULL )
	{
		float flDistance = ( GetAbsOrigin() - m_hOwner->GetOwner()->GetAbsOrigin() ).Length();
		if ( flDistance > 8192.0f || gpGlobals->curtime - m_flIgniteTime > 6.0f )
		{
			// stop holding up the launcher's reload
			m_hOwner->NotifyRocketDied( this );
			m_hOwner = NULL;
		}
	}

	SetNextThink( gpGlobals->curtime + 0.1f );
}

CRpgRocket *CRpgRocket::Create( const Vector &vecOrigin, const QAngle &angAngles, CBasePlayer *pentOwner )
{
	CRpgRocket *pRocket = (CRpgRocket *)CreateEntityByName( "rpg_rocket" );
	UTIL_SetOrigin( pRocket, vecOrigin );
	pRocket->SetAbsAngles( angAngles );
	pRocket->Spawn();
	pRocket->SetOwnerEntity( pentOwner );

	return pRocket;
}

//=============================================================================
// Laser Dot
//=============================================================================

LINK_ENTITY_TO_CLASS( laser_spot, CLaserDot );

void CLaserDot::Precache( void )
{
	PrecacheModel( "sprites/laserdot.vmt" );
}

CLaserDot *CLaserDot::Create( const Vector &origin, CBaseEntity *pOwner )
{
	CLaserDot *pNewLaserDot = (CLaserDot *)CreateEntityByName( "laser_spot" );

	if ( pNewLaserDot == NULL )
		return NULL;

	pNewLaserDot->SpriteInit( "sprites/laserdot.vmt", origin );
	UTIL_SetSize( pNewLaserDot, vec3_origin, vec3_origin );
	pNewLaserDot->AddSolidFlags( FSOLID_NOT_SOLID );
	pNewLaserDot->SetTransparency( kRenderGlow, 255, 255, 255, 255, kRenderFxNoDissipation );
	pNewLaserDot->SetScale( 1.0 );
	pNewLaserDot->AddSpawnFlags( SF_SPRITE_TEMPORARY );	// Don't save it
	pNewLaserDot->SetOwnerEntity( pOwner );

	return pNewLaserDot;
}

void CLaserDot::SetLaserPosition( const Vector &origin, const Vector &normal )
{
	SetAbsOrigin( origin );
	m_vecSurfaceNormal = normal;
}

Vector CLaserDot::GetChasePosition()
{
	return GetAbsOrigin() - m_vecSurfaceNormal * 10;
}

bool CLaserDot::IsActive( void )
{
	return !IsEffectActive( EF_NODRAW );
}
#endif // !CLIENT_DLL

IMPLEMENT_NETWORKCLASS_ALIASED( LaserDot, DT_LaserDot )

BEGIN_NETWORK_TABLE( CLaserDot, DT_LaserDot )
END_NETWORK_TABLE()

//-----------------------------------------------------------------------------
// Purpose: Where the dot goes for a player's aim. The server and the client's
//			own dot both use this, so that they agree.
//-----------------------------------------------------------------------------
static Vector LaserDotPosition( CBasePlayer *pPlayer, const CBaseEntity *pWeapon, trace_t &tr )
{
	Vector	forward;
	AngleVectors( pPlayer->EyeAngles() + pPlayer->m_Local.m_vecPunchAngle, &forward );

	Vector	muzzlePos = pPlayer->Weapon_ShootPosition();
	Vector	endPos = muzzlePos + ( forward * MAX_TRACE_LENGTH );

	UTIL_TraceLine( muzzlePos, endPos, MASK_SHOT, pWeapon, COLLISION_GROUP_NONE, &tr );

	return tr.endpos + ( tr.plane.normal * 2.0f );
}

#ifdef CLIENT_DLL
//-----------------------------------------------------------------------------
// Purpose: Run our own dot without waiting for the server, whose position and
//			on/off state trail by the interpolation delay and the ping.
//-----------------------------------------------------------------------------
void C_LaserDot::ClientThink( void )
{
	BaseClass::ClientThink();

	// only our own: other players' dots stay where the server puts them
	C_WeaponRPG *pWeapon = dynamic_cast<C_WeaponRPG *>( GetOwnerEntity() );
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || !pWeapon || pWeapon->GetOwner() != pPlayer )
		return;

	// a mounted gun holsters the launcher but leaves it selected, hence the last check
	if ( pWeapon->IsDotShown() && pPlayer->IsAlive() && pPlayer->GetActiveWeapon() == pWeapon && pWeapon->IsWeaponVisible() )
	{
		RemoveEffects( EF_NODRAW );
	}
	else
	{
		AddEffects( EF_NODRAW );
	}

	trace_t tr;
	SetAbsOrigin( LaserDotPosition( pPlayer, pWeapon, tr ) );
}
#endif // CLIENT_DLL

//=============================================================================
// RPG Weapon
//=============================================================================

LINK_ENTITY_TO_CLASS( weapon_rpg, CWeaponRPG );

PRECACHE_WEAPON_REGISTER( weapon_rpg );

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponRPG, DT_WeaponRPG )

BEGIN_NETWORK_TABLE( CWeaponRPG, DT_WeaponRPG )
#ifdef CLIENT_DLL
	RecvPropBool( RECVINFO( m_bGuiding ) ),
	RecvPropInt( RECVINFO( m_cActiveRockets ) ),
	RecvPropBool( RECVINFO( m_bReloading ) ),
	RecvPropBool( RECVINFO( m_bIntialStateUpdate ) ),
	RecvPropBool( RECVINFO( m_bLaserDotSuspended ) ),
	RecvPropFloat( RECVINFO( m_flLaserDotReviveTime ) ),
#else
	SendPropBool( SENDINFO( m_bGuiding ) ),
	SendPropInt( SENDINFO( m_cActiveRockets ) ),
	SendPropBool( SENDINFO( m_bReloading ) ),
	SendPropBool( SENDINFO( m_bIntialStateUpdate ) ),
	SendPropBool( SENDINFO( m_bLaserDotSuspended ) ),
	SendPropFloat( SENDINFO( m_flLaserDotReviveTime ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponRPG )
	DEFINE_PRED_FIELD( m_bGuiding, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_cActiveRockets, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bReloading, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bIntialStateUpdate, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bLaserDotSuspended, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flLaserDotReviveTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CWeaponRPG )
	DEFINE_FIELD( m_bIntialStateUpdate,		FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bGuiding,				FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hLaserDot,				FIELD_EHANDLE ),
	DEFINE_UTLVECTOR( m_hMissiles,			FIELD_EHANDLE ),
	DEFINE_FIELD( m_cActiveRockets,			FIELD_INTEGER ),
	DEFINE_FIELD( m_bReloading,				FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bLaserDotSuspended,		FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flLaserDotReviveTime,	FIELD_TIME ),
END_DATADESC()
#endif

CWeaponRPG::CWeaponRPG( void )
{
	m_bReloadsSingly		= false;
	m_bFiresUnderwater		= true;
	m_bAltFiresUnderwater	= true;
	m_bGuiding				= true;
	m_bIntialStateUpdate	= false;
	m_bLaserDotSuspended	= false;
	m_bReloading			= false;
	m_cActiveRockets		= 0;
}

void CWeaponRPG::ItemPostFrame( void )
{
	// The client isn't sent m_bInReload. Without this it misses a reload that the
	// server starts first, after a rocket dies, and starts a second one.
	m_bInReload = m_bReloading;
	BaseClass::ItemPostFrame();
	m_bReloading = m_bInReload;

	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );

	if ( pPlayer == NULL )
		return;

#ifndef CLIENT_DLL
	// a rocket can go away without telling us
	for ( int i = m_hMissiles.Count() - 1; i >= 0; i-- )
	{
		if ( m_hMissiles[i] == NULL )
			m_hMissiles.Remove( i );
	}

	m_cActiveRockets = m_hMissiles.Count();
#endif

	// If we're pulling the weapon out for the first time, wait to draw the laser
	if ( m_bIntialStateUpdate )
	{
		if ( GetActivity() != ACT_VM_DRAW )
		{
			if ( IsGuiding() && !m_bLaserDotSuspended )
			{
#ifndef CLIENT_DLL
				if ( m_hLaserDot != NULL )
				{
					m_hLaserDot->TurnOn();
				}
#endif
			}

			m_bIntialStateUpdate = false;
		}
		else
		{
			return;
		}
	}

	if ( pPlayer->m_afButtonPressed & IN_ATTACK2 )
	{
		if ( IsGuiding() )
		{
			StopGuiding();
		}
		else
		{
			StartGuiding();
		}
	}

	UpdateSpot();
}

int CWeaponRPG::GetDefaultClip1( void ) const
{
	if ( g_pGameRules->IsMultiplayer() )
	{
		// more default ammo in multiplay.
		return BaseClass::GetDefaultClip1() * 2;
	}
	else
	{
		return BaseClass::GetDefaultClip1();
	}
}

void CWeaponRPG::Precache( void )
{
#ifndef CLIENT_DLL
	UTIL_PrecacheOther( "laser_spot" );
	UTIL_PrecacheOther( "rpg_rocket" );
#endif

	BaseClass::Precache();
}

bool CWeaponRPG::Deploy( void )
{
	m_bIntialStateUpdate = true;
	m_bLaserDotSuspended = false;
	m_bReloading = false;
#ifndef CLIENT_DLL
	CreateLaserPointer();
	if ( m_hLaserDot != NULL )
	{
		m_hLaserDot->TurnOff();
	}
#endif

	if ( m_iClip1 <= 0 )
	{
		return DefaultDeploy( (char*)GetViewModel(), (char*)GetWorldModel(), ACT_RPG_DRAW_UNLOADED, (char*)GetAnimPrefix() );
	}

	return DefaultDeploy( (char*)GetViewModel(), (char*)GetWorldModel(), ACT_VM_DRAW, (char*)GetAnimPrefix() );
}

void CWeaponRPG::PrimaryAttack( void )
{
	if ( m_iClip1 <= 0 )
	{
		if ( !m_bFireOnEmpty )
		{
			Reload();
		}
		else
		{
			WeaponSound( EMPTY );
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
		}
		return;
	}

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );

	if ( pOwner == NULL )
		return;

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	WeaponSound( SINGLE );
	MakeWeaponNoise( 1000 );
	pOwner->DoMuzzleFlash();

	// Register a muzzleflash for the AI
#ifndef CLIENT_DLL
	pOwner->SetMuzzleFlashTime( gpGlobals->curtime + 0.5 );
#endif

	Vector	vForward, vRight, vUp;

	pOwner->EyeVectors( &vForward, &vRight, &vUp );

	Vector	muzzlePoint = pOwner->Weapon_ShootPosition() + vForward * 16.0f + vRight * 8.0f + vUp * -8.0f;

	QAngle vecAngles;
	VectorAngles( vForward, vecAngles );
#ifndef CLIENT_DLL
	CRpgRocket *pRocket = CRpgRocket::Create( muzzlePoint, vecAngles, pOwner );
	pRocket->m_hOwner = this;
	pRocket->SetAbsVelocity( pRocket->GetAbsVelocity() + vForward * DotProduct( pOwner->GetAbsVelocity(), vForward ) );
	m_hMissiles.AddToTail( pRocket );
#endif
	m_cActiveRockets++;

	pOwner->ViewPunch( QAngle( -5, 0, 0 ) );

	m_iClip1--;

	m_flNextPrimaryAttack = gpGlobals->curtime + 1.5;
	SetWeaponIdleTime( gpGlobals->curtime + 1.5 );

	UpdateSpot();
}

void CWeaponRPG::WeaponIdle( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();

	if ( pOwner == NULL )
		return;

	if ( !HasWeaponIdleTimeElapsed() )
		return;

	int iAnim;
	float flRand = SharedRandomFloat( "rpg1", 0, 1 );
	const bool bStill = ( flRand <= 0.75 || IsGuiding() );
	if ( bStill )
	{
		if ( m_iClip1 <= 0 )
			iAnim = ACT_RPG_IDLE_UNLOADED;
		else
			iAnim = ACT_VM_IDLE;
	}
	else
	{
		if ( m_iClip1 <= 0 )
			iAnim = ACT_RPG_FIDGET_UNLOADED;
		else
			iAnim = ACT_VM_FIDGET;
	}

	SendWeaponAnim( iAnim );
	SetWeaponIdleTime( gpGlobals->curtime + ( bStill ? 6.0f : 3.0f ) );
}

#ifndef CLIENT_DLL
void CWeaponRPG::NotifyRocketDied( CRpgRocket *pRocket )
{
	m_hMissiles.FindAndRemove( pRocket );
	m_cActiveRockets = m_hMissiles.Count();

	// As in HL1, the launcher reloads from its own next frame, if it's out
}
#endif

bool CWeaponRPG::Reload( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();

	if ( pOwner == NULL )
		return false;

	if ( m_iClip1 > 0 )
		return false;

	if ( pOwner->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return false;

	// because the RPG waits to autoreload when no missiles are active while the LTD is on, the
	// weapons code is constantly calling into this function, but is often denied because
	// a) missiles are in flight, but the LTD is on
	// or
	// b) player is totally out of ammo and has nothing to switch to, and should be allowed to
	//    shine the designator around
	//
	// Set the next attack time into the future so that WeaponIdle will get called more often
	// than reload, allowing the RPG LTD to be updated

	if ( m_cActiveRockets > 0 && IsGuiding() )
	{
		// no reloading when there are active missiles tracking the designator.
		// ward off future autoreload attempts by setting next attack time into the future for a bit.
		return false;
	}

#ifndef CLIENT_DLL
	if ( m_hLaserDot != NULL )
	{
		m_hLaserDot->TurnOff();
	}
#endif
	m_bLaserDotSuspended = true;
	m_flLaserDotReviveTime = gpGlobals->curtime + 2.1;
	m_flNextSecondaryAttack = gpGlobals->curtime + 2.1;

	bool fResult = DefaultReload( GetMaxClip1(), GetMaxClip2(), ACT_VM_RELOAD );

	if ( fResult )
	{
		SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat( "rpg2", 10, 15 ) );
	}

	return fResult;
}

bool CWeaponRPG::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	// can't put away while guiding a missile.
	if ( IsGuiding() && m_cActiveRockets > 0 )
		return false;

#ifndef CLIENT_DLL
	if ( m_hLaserDot != NULL )
	{
		m_hLaserDot->TurnOff();
	}
#endif

	m_bLaserDotSuspended = false;

	return BaseClass::Holster( pSwitchingTo );
}

void CWeaponRPG::UpdateSpot( void )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );

	if ( pPlayer == NULL )
		return;

#ifndef CLIENT_DLL
	CreateLaserPointer();

	if ( m_hLaserDot == NULL )
		return;
#endif

	// the client ends the reload pause itself too
	if ( IsGuiding() && m_bLaserDotSuspended && ( m_flLaserDotReviveTime <= gpGlobals->curtime ) )
	{
#ifndef CLIENT_DLL
		m_hLaserDot->TurnOn();
#endif
		m_bLaserDotSuspended = false;
	}

#ifndef CLIENT_DLL
	trace_t	tr;
	Vector	laserPos = LaserDotPosition( pPlayer, this, tr );
	m_hLaserDot->SetLaserPosition( laserPos, tr.plane.normal );
#endif
}

#ifndef CLIENT_DLL
//-----------------------------------------------------------------------------
// Purpose: The dot is an entity of its own, so it goes when the launcher leaves
//			its owner or the world. CreateLaserPointer() makes a new one.
//-----------------------------------------------------------------------------
void CWeaponRPG::RemoveLaserDot( void )
{
	if ( m_hLaserDot != NULL )
	{
		UTIL_Remove( m_hLaserDot );
		m_hLaserDot = NULL;
	}
}

void CWeaponRPG::Drop( const Vector &vecVelocity )
{
	RemoveLaserDot();
	BaseClass::Drop( vecVelocity );
}

// weapons packed up on death are detached without being holstered
void CWeaponRPG::Detach( void )
{
	RemoveLaserDot();
	BaseClass::Detach();
}

void CWeaponRPG::UpdateOnRemove( void )
{
	RemoveLaserDot();
	BaseClass::UpdateOnRemove();
}
#endif

void CWeaponRPG::CreateLaserPointer( void )
{
#ifndef CLIENT_DLL
	if ( m_hLaserDot != NULL )
		return;

	m_hLaserDot = CLaserDot::Create( GetAbsOrigin(), this );
	if ( !IsGuiding() )
	{
		if ( m_hLaserDot )
		{
			m_hLaserDot->TurnOff();
		}
	}
#endif
}

bool CWeaponRPG::IsGuiding( void )
{
	return m_bGuiding;
}

void CWeaponRPG::StartGuiding( void )
{
	m_bGuiding = true;
	m_bLaserDotSuspended = false;	// switching it on shows it, even in a reload pause

#ifndef CLIENT_DLL
	if ( m_hLaserDot != NULL )
	{
		m_hLaserDot->TurnOn();
	}
#endif

	UpdateSpot();
}

void CWeaponRPG::StopGuiding( void )
{
	m_bGuiding = false;

#ifndef CLIENT_DLL
	if ( m_hLaserDot != NULL )
	{
		m_hLaserDot->TurnOff();
	}
#endif
}