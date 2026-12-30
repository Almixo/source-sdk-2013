//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//
#include	"cbase.h"
#include	"ai_senses.h"
#include	"hl1_npc_hgrunt.h"
#include	"soundenvelope.h"
#include	"hl1_ai_basehelicopter.h"
#include	"IEffects.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern short	g_sModelIndexFireball;

#define HELICOPTER_THINK_INTERVAL		0.1

// Shared helicopter base (moved from hl1_npc_osprey.cpp)

BEGIN_DATADESC( CHL1BaseHelicopter )

	DEFINE_THINKFUNC( HelicopterThink ),
	DEFINE_THINKFUNC( CallDyingThink ),
	DEFINE_ENTITYFUNC( CrashTouch ),
	DEFINE_ENTITYFUNC( FlyTouch ),

	DEFINE_SOUNDPATCH( m_pRotorSound ),

	DEFINE_FIELD( m_flForce,			FIELD_FLOAT ),
	DEFINE_FIELD( m_fHelicopterFlags,	FIELD_INTEGER ),
	DEFINE_FIELD( m_vecDesiredFaceDir,	FIELD_VECTOR ),
	DEFINE_FIELD( m_vecDesiredPosition,FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_vecGoalOrientation,FIELD_VECTOR ),
	DEFINE_FIELD( m_flLastSeen,		FIELD_TIME ),
	DEFINE_FIELD( m_flPrevSeen,		FIELD_TIME ),
//	DEFINE_FIELD( m_iSoundState,		FIELD_INTEGER ),		// Don't save, precached
	DEFINE_FIELD( m_vecTarget,			FIELD_VECTOR ),
	DEFINE_FIELD( m_vecTargetPosition,	FIELD_POSITION_VECTOR ),

	DEFINE_FIELD( m_angleVelocity, FIELD_VECTOR ),
	DEFINE_FIELD( m_flNextCrashExplosion, FIELD_TIME ),

	DEFINE_FIELD( m_flMaxSpeed,		FIELD_FLOAT ),
	DEFINE_FIELD( m_flMaxSpeedFiring,	FIELD_FLOAT ),
	DEFINE_FIELD( m_flGoalSpeed,		FIELD_FLOAT ),
	DEFINE_KEYFIELD( m_flInitialSpeed, FIELD_FLOAT, "InitialSpeed" ),

	// Inputs
	DEFINE_INPUTFUNC( FIELD_STRING, "ChangePathCorner", InputChangePathCorner ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Activate", InputActivate ),

	// Outputs
	DEFINE_OUTPUT( m_AtTarget,			"AtPathCorner" ),
	DEFINE_OUTPUT( m_LeaveTarget,		"LeavePathCorner" ),//<<TEMP>> Undone

END_DATADESC()

// Notes   : Have your derived Helicopter's Spawn() function call this one FIRST
void CHL1BaseHelicopter::Precache( void )
{
}

// Notes   : Have your derived Helicopter's Spawn() function call this one FIRST
void CHL1BaseHelicopter::Spawn( void )
{
	Precache( );

	SetSolid( SOLID_BBOX );
	SetMoveType( MOVETYPE_STEP );
	AddFlag( FL_FLY );

	m_lifeState			= LIFE_ALIVE;

	// This base class assumes the helicopter has no guns or missiles.
	// Set the appropriate flags in your derived class' Spawn() function.
	m_fHelicopterFlags &= ~BITS_HELICOPTER_MISSILE_ON;
	m_fHelicopterFlags &= ~BITS_HELICOPTER_GUN_ON;

	m_pRotorSound = NULL;

	SetCycle( 0 );
	ResetSequenceInfo();

	AddFlag( FL_NPC );

	m_flMaxSpeed = BASECHOPPER_MAX_SPEED;
	m_flMaxSpeedFiring = BASECHOPPER_MAX_FIRING_SPEED;
	m_takedamage = DAMAGE_AIM;

	// Don't start up if the level designer has asked the
	// helicopter to start disabled.
	if ( !HasSpawnFlags( SF_AWAITINPUT ) )
	{
		Startup();
		SetNextThink( gpGlobals->curtime + 1.0f );
	}

}

bool CHL1BaseHelicopter::FireGun( void )
{
	return true;
}

void CHL1BaseHelicopter::HelicopterThink( void )
{
	SetNextThink( gpGlobals->curtime + HELICOPTER_THINK_INTERVAL );

	// Don't keep this around for more than one frame.
	ClearCondition( COND_ENEMY_DEAD );

	// Animate and dispatch animation events.
	DispatchAnimEvents( this );

	PrescheduleThink();

	ShowDamage( );

	// -----------------------------------------------
	// If AI is disabled, kill any motion and return
	// -----------------------------------------------
	if ( CAI_BaseNPC::m_nDebugBits & bits_debugDisableAI )
	{
		SetAbsVelocity( vec3_origin );
		SetLocalAngularVelocity( vec3_angle );
		SetNextThink( gpGlobals->curtime + HELICOPTER_THINK_INTERVAL );
		return;
	}

	Hunt();

	HelicopterPostThink();
}

void CHL1BaseHelicopter::Hunt( void )
{
	FlyPathCorners( );

	if( HasCondition( COND_ENEMY_DEAD ) )
	{
		SetEnemy( NULL );
	}

	// Look for my best enemy. If I change enemies,
	// be sure and change my prevseen/lastseen timers.
	if( m_lifeState == LIFE_ALIVE )
	{
		GetSenses()->Look( 4092 );

		ChooseEnemy();

		if( HasEnemy() )
		{
			CheckEnemy( GetEnemy() );

			if ( FVisible( GetEnemy() ) )
			{
				if ( m_flLastSeen < gpGlobals->curtime - 2 )
				{
					m_flPrevSeen = gpGlobals->curtime;
				}

				m_flLastSeen = gpGlobals->curtime;
				m_vecTargetPosition = GetEnemy()->WorldSpaceCenter();
			}
		}
		else
		{
			// look at where we're going instead
			m_vecTargetPosition = m_vecDesiredPosition;
		}
	}
	else
	{
		// If we're dead or dying, forget our enemy and don't look for new ones(sjb)
		SetEnemy( NULL );
	}

	if ( 1 )
	{
		Vector targetDir = m_vecTargetPosition - GetAbsOrigin();
		Vector desiredDir = m_vecDesiredPosition - GetAbsOrigin();

		VectorNormalize( targetDir );
		VectorNormalize( desiredDir );

		if ( !IsCrashing() && m_flLastSeen + 5 > gpGlobals->curtime )
		{
			// If we've seen the target recently, face the target.
			m_vecDesiredFaceDir = targetDir;
		}
		else
		{
			// Face our desired position.
			m_vecDesiredFaceDir = desiredDir;
		}
	}
	else
	{
		// Face the way the path corner tells us to.
		m_vecDesiredFaceDir = m_vecGoalOrientation;
	}

	Flight();

	UpdatePlayerDopplerShift( );

	if ( m_fHelicopterFlags & BITS_HELICOPTER_GUN_ON )
	{
		if ( (m_flLastSeen + 1 > gpGlobals->curtime) && (m_flPrevSeen + 2 < gpGlobals->curtime) )
		{
			if ( FireGun( ) )
			{
				// slow down if we're firing
				if ( m_flGoalSpeed > m_flMaxSpeedFiring )
				{
					m_flGoalSpeed = m_flMaxSpeedFiring;
				}
			}
		}
	}

	if ( m_fHelicopterFlags & BITS_HELICOPTER_MISSILE_ON )
	{
		AimRocketGun();
	}

	// Finally, forget dead enemies.
	if( GetEnemy() != NULL && !GetEnemy()->IsAlive() )
	{
		SetEnemy( NULL );
	}
}

void CHL1BaseHelicopter::FlyPathCorners( void )
{

	if ( GetGoalEnt() == NULL && m_target != NULL_STRING )// this monster has a target
	{
		SetGoalEnt( gEntList.FindEntityByName( NULL, m_target ) );
		if ( GetGoalEnt() )
		{
			m_vecDesiredPosition = GetGoalEnt()->GetLocalOrigin();

			// FIXME: orientation removed from path_corners!
			AngleVectors( GetGoalEnt()->GetLocalAngles(), &m_vecGoalOrientation );
		}
	}

	// walk route
	if ( GetGoalEnt() )
	{
		if ( HasReachedTarget( ) )
		{
			// If we get this close to the desired position, it's assumed that we've reached
			// the desired position, so move on.

			// Fire target that I've reached my goal
			m_AtTarget.FireOutput( GetGoalEnt(), this );

			OnReachedTarget( GetGoalEnt() );

			SetGoalEnt( gEntList.FindEntityByName( NULL, GetGoalEnt()->m_target ) );

			if ( GetGoalEnt() )
			{
				m_vecDesiredPosition = GetGoalEnt()->GetAbsOrigin();

				// FIXME: orientation removed from path_corners!
				AngleVectors( GetGoalEnt()->GetLocalAngles(), &m_vecGoalOrientation );
			}
		}
	}
	else
	{
		// If we can't find a new target, just stay where we are.
		m_vecDesiredPosition = GetAbsOrigin();
	}

}

void CHL1BaseHelicopter::UpdatePlayerDopplerShift( )
{
	// -----------------------------
	// make rotor, engine sounds
	// -----------------------------
	if ( m_iSoundState == 0 )
	{
		// Sound startup.
		InitializeRotorSound();
	}
	else
	{
		CBaseEntity *pPlayer = NULL;

		// UNDONE: this needs to send different sounds to every player for multiplayer.
		// FIXME: this isn't the correct way to find a player!!!
		pPlayer = gEntList.FindEntityByName( NULL, "!player" );
		if ( pPlayer )
		{
			Vector dir = pPlayer->GetLocalOrigin() - GetLocalOrigin();
			VectorNormalize( dir );

			float velReceiver = -DotProduct( pPlayer->GetAbsVelocity(), dir );
			float velTransmitter = -DotProduct( GetAbsVelocity(), dir );
			// speed of sound == 13049in/s
			int iPitch = 100 * ((1 - velReceiver / 13049) / (1 + velTransmitter / 13049));

			// clamp pitch shifts
			if ( iPitch > 250 )
				iPitch = 250;
			if ( iPitch < 50 )
				iPitch = 50;

			UpdateRotorSoundPitch( iPitch );
		}
		else
		{
			Msg( "Chopper didn't find a player!\n" );
		}
	}
}

void CHL1BaseHelicopter::Flight( void )
{
	if( GetFlags() & FL_ONGROUND )
	{
		//This would be really bad.
		SetGroundEntity( NULL );
	}

	// Generic speed up
	if ( m_flGoalSpeed < m_flMaxSpeed )
	{
		m_flGoalSpeed += GetAcceleration();
	}

	// estimate where I'll be facing in one seconds
	Vector forward, right, up;
	AngleVectors( GetLocalAngles() + GetLocalAngularVelocity() * 2, &forward, &right, &up );

	QAngle angVel = GetLocalAngularVelocity();
	float flSide = DotProduct( m_vecDesiredFaceDir, right );
	if ( flSide < 0 )
	{
		if ( angVel.y < 8 )
		{
			angVel.y += 2;
		}
		else if ( angVel.y < 60 )
		{
			angVel.y += 8;
		}
	}
	else
	{
		if ( angVel.y > -8 )
		{
			angVel.y -= 2;
		}
		else if ( angVel.y > -60 )
		{
			angVel.y -= 8;
		}
	}

	angVel.y *= ( 0.98 ); // why?! (sjb)

	// estimate where I'll be in two seconds
	AngleVectors( GetLocalAngles() + angVel, NULL, NULL, &up );
	Vector vecEst = GetAbsOrigin() + GetAbsVelocity() * 2.0 + up * m_flForce * 20 - Vector( 0, 0, 384 * 2 );

	// add immediate force
	AngleVectors( GetLocalAngles(), &forward, &right, &up );

	Vector vecImpulse( 0, 0, 0 );
	vecImpulse.x += up.x * m_flForce;
	vecImpulse.y += up.y * m_flForce;
	vecImpulse.z += up.z * m_flForce;

	// add gravity
	vecImpulse.z -= 38.4; // 32ft/sec
	ApplyAbsVelocityImpulse( vecImpulse );

	float flSpeed = GetAbsVelocity().Length();
	float flDir = DotProduct( Vector( forward.x, forward.y, 0 ), Vector( GetAbsVelocity().x, GetAbsVelocity().y, 0 ) );
	if ( flDir < 0 )
	{
		flSpeed = -flSpeed;
	}

	float flDist = DotProduct( m_vecDesiredPosition - vecEst, forward );

	float flSlip = -DotProduct( m_vecDesiredPosition - vecEst, right );

	// fly sideways
	if ( flSlip > 0 )
	{
		if ( GetLocalAngles().z > -30 && angVel.z > -15 )
			angVel.z -= 4;
		else
			angVel.z += 2;
	}
	else
	{
		if ( GetLocalAngles().z < 30 && angVel.z < 15 )
			angVel.z += 4;
		else
			angVel.z -= 2;
	}

	// These functions contain code Ken wrote that used to be right here as part of the flight model,
	// but we want different helicopter vehicles to have different drag characteristics, so I made
	// them virtual functions (sjb)
	ApplySidewaysDrag( right );
	ApplyGeneralDrag();

	// apply power to stay correct height
	// FIXME: these need to be per class variables
#define MAX_FORCE		80
#define FORCE_POSDELTA	12
#define FORCE_NEGDELTA	8

	if ( m_flForce < MAX_FORCE && vecEst.z < m_vecDesiredPosition.z )
	{
		m_flForce += FORCE_POSDELTA;
	}
	else if ( m_flForce > 30 )
	{
		if ( vecEst.z > m_vecDesiredPosition.z )
			m_flForce -= FORCE_NEGDELTA;
	}

	// pitch forward or back to get to target
	//-----------------------------------------
	// Pitch is reversed since Half-Life! (sjb)
	//-----------------------------------------

	m_angleVelocity = GetLocalAngles().x + angVel.x;
	float angleX = angVel.x;

	if ( flDist > 128 && flSpeed < m_flGoalSpeed && m_angleVelocity < 30 )
	{
		// lean forward
		angleX += 6;
	}
	else if ( flDist < -128 && flSpeed > -50 && m_angleVelocity  > -20 )
	{
		// lean backward
		angleX -= 12.0;
	}
	else if ( (m_angleVelocity < -20) || (m_angleVelocity < 0 && flDist < 128) )
	{
		if ( abs( m_angleVelocity ) < 5 )
		{
			angleX += 1.0;
		}
		else
		{
			angleX += 4.0;
		}
	}
	else if ( (m_angleVelocity > 20) || (m_angleVelocity > 0 && flDist < 128) )
	{
		if ( abs( m_angleVelocity ) < 5 )
		{
			angleX -= 1.0;
		}
		else
		{
			angleX -= 4.0;
		}
	}

	angVel.x = angleX;

	SetLocalAngularVelocity( angVel );
}

void CHL1BaseHelicopter::InitializeRotorSound( void )
{
	if ( m_pRotorSound )
	{
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

		// Get the rotor sound started up.
		controller.Play( m_pRotorSound, 0.0, 100 );
		controller.SoundChangeVolume( m_pRotorSound, GetRotorVolume(), 2.0 );
	}

	m_iSoundState = SND_CHANGE_PITCH; // hack for going through level transitions
}

void CHL1BaseHelicopter::UpdateRotorSoundPitch( int iPitch )
{
	if ( m_pRotorSound )
	{
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		controller.SoundChangePitch( m_pRotorSound, iPitch, 0.1 );
		controller.SoundChangeVolume( m_pRotorSound, GetRotorVolume(), 0.1 );
	}
}

void CHL1BaseHelicopter::FlyTouch( CBaseEntity *pOther )
{
	// bounce if we hit something solid
	if ( pOther->GetSolid() == SOLID_BSP )
	{
		const trace_t &tr = GetTouchTrace( );

		// UNDONE, do a real bounce
		ApplyAbsVelocityImpulse( tr.plane.normal * (GetAbsVelocity().Length() + 200) );
	}
}

void CHL1BaseHelicopter::CrashTouch( CBaseEntity *pOther )
{
	// only crash if we hit something solid
	if ( pOther->GetSolid() == SOLID_BSP )
	{
		SetTouch( NULL );
		SetNextThink( gpGlobals->curtime );

		CPASFilter filter( GetAbsOrigin() );
		for ( int i = 0; i < 5; i++ )
		{
			Vector pos = GetAbsOrigin();

			pos.x += RandomFloat( -150, 150 );
			pos.y += RandomFloat( -150, 150 );
			pos.z += RandomFloat( -150, -50 );
			te->Explosion( filter, Min( 0.99, i * 0.2 ),	&pos, g_sModelIndexFireball,	10, 15, TE_EXPLFLAG_NONE, 100, 0 );
		}

		UTIL_Remove( this );
	}
}

void CHL1BaseHelicopter::DyingThink( void )
{
	StudioFrameAdvance( );
	SetNextThink( gpGlobals->curtime + 0.1f );

	SetLocalAngularVelocity( GetLocalAngularVelocity() * 1.02 );
}

int CHL1BaseHelicopter::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	return BaseClass::OnTakeDamage_Alive( info );
}

void CHL1BaseHelicopter::DrawDebugGeometryOverlays( void )
{
	if ( m_pfnThink!= NULL )
	{
		// ------------------------------
		// Draw route if requested
		// ------------------------------
		if ( m_debugOverlays & OVERLAY_NPC_ROUTE_BIT )
		{
			NDebugOverlay::Line( GetAbsOrigin(), m_vecDesiredPosition, 0,0,255, true, 0 );
		}
	}
	BaseClass::DrawDebugGeometryOverlays();
}

void CHL1BaseHelicopter::NullThink( void )
{
	StudioFrameAdvance( );
	SetNextThink( gpGlobals->curtime + 0.5f );
}

void CHL1BaseHelicopter::Startup( void )
{
	m_flGoalSpeed = m_flInitialSpeed;
	SetThink( &CHL1BaseHelicopter::HelicopterThink );
	SetTouch( &CHL1BaseHelicopter::FlyTouch );
	SetNextThink( gpGlobals->curtime + 0.1f );
}

void CHL1BaseHelicopter::Event_Killed( const CTakeDamageInfo &info )
{
	m_lifeState			= LIFE_DYING;

	SetMoveType( MOVETYPE_FLYGRAVITY );
	SetGravity( UTIL_ScaleForGravity( 240 ) );	// use a lower gravity

	UTIL_SetSize( this, Vector( -32, -32, -64 ), Vector( 32, 32, 0 ) );
	SetThink( &CHL1BaseHelicopter::CallDyingThink );
	SetTouch( &CHL1BaseHelicopter::CrashTouch );

	m_flNextCrashExplosion = gpGlobals->curtime + 0.0f;

	SetNextThink( gpGlobals->curtime + 0.1f );
	m_iHealth = 0;
	m_takedamage = DAMAGE_NO;

	m_OnDeath.FireOutput( info.GetAttacker(), this );
}

void CHL1BaseHelicopter::StopLoopingSounds()
{
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
	controller.SoundDestroy( m_pRotorSound );
	m_pRotorSound = NULL;

	BaseClass::StopLoopingSounds();
}

void CHL1BaseHelicopter::GibMonster( void )
{
}

void CHL1BaseHelicopter::ChangePathCorner( const char *pszName )
{
	if( m_lifeState != LIFE_ALIVE )
	{
		// Disregard this if dead or dying.
		return;
	}

	if ( GetGoalEnt() )
	{
		SetGoalEnt( gEntList.FindEntityByName( NULL, pszName ) );

		// I don't think we need to do this. The FLIGHT() code will do it for us (sjb)
		if ( GetGoalEnt() )
		{
			m_vecDesiredPosition = GetGoalEnt()->GetLocalOrigin();
			AngleVectors( GetGoalEnt()->GetLocalAngles(), &m_vecGoalOrientation );
		}
	}
}

//          This code does NOT check that the path from the current position
//			to the wished path corner is clear!
void CHL1BaseHelicopter::InputChangePathCorner( inputdata_t &inputdata )
{
	ChangePathCorner( inputdata.value.String() );
}

void CHL1BaseHelicopter::InputActivate( inputdata_t &inputdata )
{
	if ( HasSpawnFlags( SF_AWAITINPUT ) )
	{
		Startup();

		// Now clear the spawnflag to protect from
		// subsequent calls.
		RemoveSpawnFlags( SF_AWAITINPUT );
	}
}

void CHL1BaseHelicopter::ApplySidewaysDrag( const Vector &vecRight )
{
	Vector vecNewVelocity = GetAbsVelocity();
	vecNewVelocity.x *= 1.0 - fabs( vecRight.x ) * 0.05;
	vecNewVelocity.y *= 1.0 - fabs( vecRight.y ) * 0.05;
	vecNewVelocity.z *= 1.0 - fabs( vecRight.z ) * 0.05;
	SetAbsVelocity( vecNewVelocity );
}

void CHL1BaseHelicopter::ApplyGeneralDrag( void )
{
	Vector vecNewVelocity = GetAbsVelocity();
	vecNewVelocity *= 0.995;
	SetAbsVelocity( vecNewVelocity );
}

bool CHL1BaseHelicopter::ChooseEnemy( void )
{
	// See if there's a new enemy.
	CBaseEntity *pNewEnemy;

	pNewEnemy = BestEnemy();

	if( ( pNewEnemy != GetEnemy() ) && pNewEnemy != NULL )
	{
		//New enemy! Clear the timers and set conditions.
		SetEnemy( pNewEnemy );
		m_flLastSeen = m_flPrevSeen = gpGlobals->curtime;
		return true;
	}
	else
	{
		ClearCondition( COND_NEW_ENEMY );
		return false;
	}
}

void CHL1BaseHelicopter::CheckEnemy( CBaseEntity *pEnemy )
{
	// -------------------
	// If enemy is dead
	// -------------------
	if ( !pEnemy->IsAlive() )
	{
		SetCondition( COND_ENEMY_DEAD );
		ClearCondition( COND_SEE_ENEMY );
		ClearCondition( COND_ENEMY_OCCLUDED );
		return;
	}
}

bool CHL1BaseHelicopter::HasReachedTarget( void )
{
	float flDist = (WorldSpaceCenter() - m_vecDesiredPosition).Length();

	if( GetGoalEnt()->m_flSpeed <= 0 )
		return ( flDist < 145 );
	else
		return( flDist < 512 );
}
