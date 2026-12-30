//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//
#include	"cbase.h"
#include	"ai_route.h"
#include	"ammodef.h"
#include	"soundenvelope.h"
#include	"hl1_ai_basehelicopter.h"
#include	"grenade_homer.h"
#include	"hl1_ai_basenpc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define	 HOMER_TRAIL0_LIFE		0.1
#define	 HOMER_TRAIL1_LIFE		0.2
#define	 HOMER_TRAIL2_LIFE		3.0//	1.0

#define  SF_NOTRANSITION 128

extern short g_sModelIndexFireball;

ConVar sk_apache_health( "sk_apache_health", "100", FCVAR_REPLICATED );

#define APACHE_SF_WAITFORTRIGGER	(0x04 | 0x40)	// original apache.cpp SF_WAITFORTRIGGER
class CNPC_Apache : public CHL1BaseHelicopter
{
	DECLARE_CLASS( CNPC_Apache, CHL1BaseHelicopter );
public:
	void	StartupUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	NullThink( void );
	DECLARE_DATADESC();

	void Spawn( void );
	void Precache( void );

	int  BloodColor( void ) { return DONT_BLEED; }
	Class_T  Classify( void ) { return CLASS_HUMAN_MILITARY; };
	void InitializeRotorSound( void );
	void LaunchRocket( Vector &viewDir, int damage, int radius, Vector vecLaunchPoint );

	void Flight( void );

	bool FireGun( void );
	void AimRocketGun( void );
	void FireRocket( void );
	void DyingThink( void );

	int  ObjectCaps( void );

	void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator );

	int m_iRockets;
	float m_flForce;
	float m_flNextRocket;

	int m_iAmmoType;

	Vector m_vecTarget;
	Vector m_posTarget;

	Vector m_vecDesired;
	Vector m_posDesired;

	Vector m_vecGoal;

	Vector m_angGun;

	int m_iSoundState; // don't save this

	int m_iExplode;
	int m_iBodyGibs;
	int	m_nDebrisModel;

	float m_flGoalSpeed;

	int m_iDoSmokePuff;
	CBeam *m_pBeam;
};

BEGIN_DATADESC( CNPC_Apache )
	DEFINE_USEFUNC( StartupUse ),
	DEFINE_THINKFUNC( NullThink ),
	DEFINE_FIELD( m_iRockets, FIELD_INTEGER ),
	DEFINE_FIELD( m_flForce, FIELD_FLOAT ),
	DEFINE_FIELD( m_flNextRocket, FIELD_TIME ),
	DEFINE_FIELD( m_vecTarget, FIELD_VECTOR ),
	DEFINE_FIELD( m_posTarget, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_vecDesired, FIELD_VECTOR ),
	DEFINE_FIELD( m_posDesired, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_vecGoal, FIELD_VECTOR ),
	DEFINE_FIELD( m_angGun, FIELD_VECTOR ),
	DEFINE_FIELD( m_flLastSeen, FIELD_TIME ),
	DEFINE_FIELD( m_flPrevSeen, FIELD_TIME ),
	DEFINE_FIELD( m_pBeam, FIELD_CLASSPTR ),
	DEFINE_FIELD( m_flGoalSpeed, FIELD_FLOAT ),
	DEFINE_FIELD( m_iDoSmokePuff, FIELD_INTEGER ),
END_DATADESC()

void CNPC_Apache::Spawn( void )
{
	Precache( );
	SetModel( "models/apache.mdl" );

	UTIL_SetSize( this, Vector( -32, -32, -32 ), Vector( 32, 32, 32 ) );

	Vector vecSurroundingMins( -300, -300, -172 );
	Vector vecSurroundingMaxs( 300, 300, 8 );
	CollisionProp()->SetSurroundingBoundsType( USE_SPECIFIED_BOUNDS, &vecSurroundingMins, &vecSurroundingMaxs );

	BaseClass::Spawn();
	m_iHealth			= sk_apache_health.GetFloat();

	m_flFieldOfView = -0.707; // 270 degrees

	m_fHelicopterFlags	= BITS_HELICOPTER_MISSILE_ON | BITS_HELICOPTER_GUN_ON;

	InitBoneControllers();

	SetRenderColor( 255, 255, 255, 255 );

	m_iRockets = 10;

	// Original apache.cpp: SF_WAITFORTRIGGER waits for StartupUse before hunting
	if ( HasSpawnFlags( APACHE_SF_WAITFORTRIGGER ) )
	{
		SetThink( &CNPC_Apache::NullThink );
		SetNextThink( gpGlobals->curtime + 0.1f );
		SetUse( &CNPC_Apache::StartupUse );
	}
}

LINK_ENTITY_TO_CLASS ( monster_apache, CNPC_Apache );

int CNPC_Apache::ObjectCaps( void )
{
	if ( HasSpawnFlags( SF_NOTRANSITION ) )
		return BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION;
	else
		return BaseClass::ObjectCaps();
}

void CNPC_Apache::Precache( void )
{
	// Get to tha chopper!
	PrecacheModel( "models/apache.mdl" );
	PrecacheScriptSound( "Apache.Rotor" );
	m_nDebrisModel = PrecacheModel(   "models/metalplategibs_green.mdl" );

	// Gun
	PrecacheScriptSound( "Apache.FireGun" );
	m_iAmmoType = GetAmmoDef()->Index( "12mmRound" );

	// Rockets
	UTIL_PrecacheOther( "grenade_homer" );
	PrecacheScriptSound( "Apache.RPG" );
	PrecacheModel( "models/weapons/w_missile.mdl" );

	BaseClass::Precache();
}

void CNPC_Apache::InitializeRotorSound( void )
{
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	CPASAttenuationFilter filter( this );
	m_pRotorSound	= controller.SoundCreate( filter, entindex(), "Apache.Rotor" );

	BaseClass::InitializeRotorSound();
}

void CNPC_Apache::Flight( void )
{
	StudioFrameAdvance( );

	float flDistToDesiredPosition = ( GetAbsOrigin() - m_vecDesiredPosition ).Length();

	if ( m_flGoalSpeed < 800 )
		m_flGoalSpeed += GetAcceleration();

	if ( flDistToDesiredPosition > 250 ) // 500
	{
		Vector v1 = ( m_vecTargetPosition - GetAbsOrigin() );
		Vector v2 = ( m_vecDesiredPosition - GetAbsOrigin() );

		VectorNormalize( v1 );
		VectorNormalize( v2 );

		if ( m_flLastSeen + 90 > gpGlobals->curtime && DotProduct( v1, v2 ) > 0.25 )
		{
			m_vecGoalOrientation = ( m_vecTargetPosition - GetAbsOrigin() );
		}
		else
		{
			m_vecGoalOrientation = ( m_vecDesiredPosition - GetAbsOrigin() );
		}
		VectorNormalize( m_vecGoalOrientation );
	}
	else if ( GetGoalEnt() )
	{
		AngleVectors( GetGoalEnt()->GetAbsAngles(), &m_vecGoalOrientation );
	}

	if ( GetGoalEnt() )
	{
		if ( HasReachedTarget() )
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

				AngleVectors( GetGoalEnt()->GetAbsAngles(), &m_vecGoalOrientation );

				flDistToDesiredPosition = ( GetAbsOrigin() - m_vecDesiredPosition ).Length();
			}
		}
	}
	else
	{
		// If we can't find a new target, just stay where we are.
		m_vecDesiredPosition = GetAbsOrigin();
	}

	// tilt model 5 degrees
	QAngle angAdj = QAngle( 5.0, 0, 0 );

	// estimate where I'll be facing in one seconds
	Vector forward, right, up;
	AngleVectors( GetAbsAngles() + GetLocalAngularVelocity() * 2 + angAdj, &forward, &right, &up );

	QAngle angVel = GetLocalAngularVelocity();
	float flSide = DotProduct( m_vecGoalOrientation, right );

	if ( flSide < 0 )
	{
		if ( angVel.y < 60 )
		{
			angVel.y += 8; // 9 * (3.0/2.0);
		}
	}
	else
	{
		if ( angVel.y > -60 )
		{
			angVel.y -= 8; // 9 * (3.0/2.0);
		}
	}
	angVel.y *= 0.98;
	SetLocalAngularVelocity( angVel );

	Vector vecVel = GetAbsVelocity();

	// estimate where I'll be in two seconds
	AngleVectors( GetAbsAngles() + GetLocalAngularVelocity() * 1 + angAdj, &forward, &right, &up );
	Vector vecEst = GetAbsOrigin() + vecVel * 2.0 + up * m_flForce * 20 - Vector( 0, 0, 384 * 2 );

	// add immediate force
	AngleVectors( GetAbsAngles() + angAdj, &forward, &right, &up );

	vecVel.x += up.x * m_flForce;
	vecVel.y += up.y * m_flForce;
	vecVel.z += up.z * m_flForce;
	// add gravity
	vecVel.z -= 38.4; // 32ft/sec

	float flSpeed = vecVel.Length();
	float flDir = DotProduct( Vector( forward.x, forward.y, 0 ), Vector( vecVel.x, vecVel.y, 0 ) );
	if ( flDir < 0 )
		flSpeed = -flSpeed;

	float flDist = DotProduct( m_vecDesiredPosition - vecEst, forward );

	float flSlip = -DotProduct( m_vecDesiredPosition - vecEst, right );

	angVel = GetLocalAngularVelocity();
	// fly sideways
	if ( flSlip > 0 )
	{
		if ( GetAbsAngles().z > -30 && angVel.z > -15 )
			angVel.z -= 4;
		else
			angVel.z += 2;
	}
	else
	{
		if ( GetAbsAngles().z < 30 && angVel.z < 15 )
			angVel.z += 4;
		else
			angVel.z -= 2;
	}
	SetLocalAngularVelocity( angVel );

	// sideways drag
	vecVel.x = vecVel.x * ( 1.0 - fabs( right.x ) * 0.05 );
	vecVel.y = vecVel.y * ( 1.0 - fabs( right.y ) * 0.05 );
	vecVel.z = vecVel.z * ( 1.0 - fabs( right.z ) * 0.05 );

	// general drag
	vecVel = vecVel * 0.995;

	// Set final computed velocity
	SetAbsVelocity( vecVel );

	// apply power to stay correct height
	if ( m_flForce < 80 && vecEst.z < m_vecDesiredPosition.z )
	{
		m_flForce += 12;
	}
	else if ( m_flForce > 30 )
	{
		if ( vecEst.z > m_vecDesiredPosition.z )
			m_flForce -= 8;
	}

	angVel = GetLocalAngularVelocity();
	// pitch forward or back to get to target
	if ( flDist > 0 && flSpeed < m_flGoalSpeed && GetAbsAngles().x + angVel.x < 40 )
	{
		// lean forward
		angVel.x += 12.0;
	}
	else if ( flDist < 0 && flSpeed > -50 && GetAbsAngles().x + angVel.x  > -20 )
	{
		// lean backward
		angVel.x -= 12.0;
	}
	else if ( GetAbsAngles().x + angVel.x < 0 )
	{
		angVel.x += 4.0;
	}
	else if ( GetAbsAngles().x + angVel.x > 0 )
	{
		angVel.x -= 4.0;
	}

	// Set final computed angular velocity
	SetLocalAngularVelocity( angVel );
}

// Input   :
// Output  :

#define CHOPPER_AP_GUN_TIP			0
#define CHOPPER_AP_GUN_BASE			1

#define CHOPPER_BC_GUN_YAW			0
#define CHOPPER_BC_GUN_PITCH		1
#define CHOPPER_BC_POD_PITCH		2

bool CNPC_Apache::FireGun( )
{
	Vector vForward, vRight, vUp;

	AngleVectors( GetAbsAngles(), &vForward, &vUp, &vRight );

	Vector posGun;
	QAngle angGun;
	GetAttachment( 1, posGun, angGun );

	Vector vecTarget = ( m_vecTargetPosition - posGun );

	VectorNormalize( vecTarget );

	Vector vecOut;

	vecOut.x = DotProduct( vForward, vecTarget );
	vecOut.y = -DotProduct( vUp, vecTarget );
	vecOut.z = DotProduct( vRight, vecTarget );

	QAngle angles;

	VectorAngles( vecOut, angles );

	angles.y = AngleNormalize( angles.y );
	angles.x = AngleNormalize( angles.x );

	if ( angles.x > m_angGun.x )
		m_angGun.x = Min( angles.x, m_angGun.x + 12 );
	if ( angles.x < m_angGun.x )
		m_angGun.x = Max( angles.x, m_angGun.x - 12 );
	if ( angles.y > m_angGun.y )
		m_angGun.y = Min( angles.y, m_angGun.y + 12 );
	if ( angles.y < m_angGun.y )
		m_angGun.y = Max( angles.y, m_angGun.y - 12 );

	// hacks - shouldn't be hardcoded, oh well.
	// limit it so it doesn't pop if you try to set it to the max value
	m_angGun.y = clamp( m_angGun.y, -89.9, 89.9 );
	m_angGun.x = clamp( m_angGun.x, -9.9, 44.9 );

	m_angGun.y = SetBoneController( 0, m_angGun.y );
	m_angGun.x = SetBoneController( 1, m_angGun.x );

	Vector posBarrel;
	QAngle angBarrel;
	GetAttachment( 2, posBarrel, angBarrel );
	Vector vecGun = ( posGun - posBarrel );

	VectorNormalize( vecGun );

	if ( DotProduct( vecGun, vecTarget ) > 0.98 )
	{
		CPASAttenuationFilter filter( this, 0.2f );

		EmitSound( filter, entindex(), "Apache.FireGun" );//<<TEMP>>temp sound

		// gun is a bit dodgy, just fire at the target if we are close
		FireBullets( 1, posBarrel, vecTarget, VECTOR_CONE_4DEGREES, 8192, m_iAmmoType, 2 );

		return true;
	}

	return false;
}

void CNPC_Apache::FireRocket( void )
{
	static float side = 1.0;
	Vector vForward, vRight, vUp;

	AngleVectors( GetAbsAngles(), &vForward, &vRight, &vUp );
	Vector vecSrc = GetAbsOrigin() + 1.5 * ( vForward * 21 + vRight * 70 * side + vUp * -79 );

	// pick firing pod to launch from
	switch ( m_iRockets % 5 )
	{
	case 0:	vecSrc = vecSrc + vRight * 10; break;
	case 1: vecSrc = vecSrc - vRight * 10; break;
	case 2: vecSrc = vecSrc + vUp * 10; break;
	case 3: vecSrc = vecSrc - vUp * 10; break;
	case 4: break;
	}

	Vector vTargetDir = m_vecTargetPosition - GetAbsOrigin();
	VectorNormalize ( vTargetDir );
	LaunchRocket( vTargetDir, 100, 150, vecSrc );

	m_iRockets--;

	side = - side;
}
void CNPC_Apache::AimRocketGun( void )
{
	Vector vForward, vRight, vUp;

	if ( m_iRockets <= 0 )
		return;

	Vector vTargetDir = m_vecTargetPosition - GetAbsOrigin();
	VectorNormalize ( vTargetDir );

	AngleVectors( GetAbsAngles(), &vForward, &vRight, &vUp );
	Vector vecEst = ( vForward * 800 + GetAbsVelocity() );
	VectorNormalize ( vecEst );

	trace_t tr1;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + vecEst * 4096, MASK_ALL, this, COLLISION_GROUP_NONE, &tr1 );

	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + vTargetDir * 4096, MASK_ALL, this, COLLISION_GROUP_NONE, &tr1 );

	if ( ( m_iRockets % 2 ) == 1 )
	{
		FireRocket( );
		m_flNextRocket = gpGlobals->curtime + 0.5;
		if ( m_iRockets <= 0 )
		{
			m_flNextRocket = gpGlobals->curtime + 10;
			m_iRockets = 10;
		}
	}
	else if ( DotProduct( GetAbsVelocity(), vForward ) > -100 && m_flNextRocket < gpGlobals->curtime )
	{
		if ( m_flLastSeen + 60 > gpGlobals->curtime )
		{
			if ( GetEnemy() != NULL )
			{
				// make sure it's a good shot
				{
					trace_t tr;

					UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + vecEst * 4096, MASK_ALL, this, COLLISION_GROUP_NONE, &tr );

					if ( ( tr.endpos - m_vecTargetPosition ).Length() < 1024 )
						FireRocket( );
				}
			}
			else
			{
				trace_t tr;

				UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + vecEst * 4096, MASK_ALL, this, COLLISION_GROUP_NONE, &tr );
				// just fire when close
				if ( ( tr.endpos - m_vecTargetPosition ).Length() < 512 )
					FireRocket( );
			}
		}
	}
}

#define MISSILE_HOMING_STRENGTH		0.3
#define MISSILE_HOMING_DELAY		5.0
#define MISSILE_HOMING_RAMP_UP		0.5
#define MISSILE_HOMING_DURATION		1.0
#define MISSILE_HOMING_RAMP_DOWN	0.5

void CNPC_Apache::LaunchRocket( Vector &viewDir, int damage, int radius, Vector vecLaunchPoint )
{
	CGrenadeHomer *pGrenade = CGrenadeHomer::CreateGrenadeHomer(
		MAKE_STRING( "models/weapons/w_missile.mdl" ),
		MAKE_STRING( "Apache.RPG" ),
		vecLaunchPoint, vec3_angle, edict() );
	pGrenade->Spawn( );
	pGrenade->SetHoming( MISSILE_HOMING_STRENGTH, MISSILE_HOMING_DELAY,
						MISSILE_HOMING_RAMP_UP,	MISSILE_HOMING_DURATION,
						MISSILE_HOMING_RAMP_DOWN );
	pGrenade->SetDamage( damage );
	pGrenade->m_DmgRadius = radius;

	pGrenade->Launch( this, GetEnemy(), viewDir * 1500, 500, 0, HOMER_SMOKE_TRAIL_ON );
}

void CNPC_Apache::DyingThink( void )
{
	StudioFrameAdvance( );
	SetNextThink( gpGlobals->curtime + 0.1f );

	if ( gpGlobals->curtime > m_flNextCrashExplosion )
	{
		CPASFilter pasFilter( GetAbsOrigin() );
		Vector pos;

		pos = GetAbsOrigin();
		pos.x += RandomFloat( -150, 150 );
		pos.y += RandomFloat( -150, 150 );
		pos.z += RandomFloat( -150, -50 );

		te->Explosion( pasFilter, 0.0,	&pos, g_sModelIndexFireball, 10, 15, TE_EXPLFLAG_NONE, 100, 0 );

		Vector vecSize = Vector( 500, 500, 60 );
		CPVSFilter pvsFilter( GetAbsOrigin() );

		te->BreakModel( pvsFilter, 0.0, GetAbsOrigin(), vec3_angle, vecSize, vec3_origin,
			m_nDebrisModel, 100, 0, 2.5, BREAK_METAL );

		m_flNextCrashExplosion = gpGlobals->curtime + RandomFloat( 0.3, 0.5 );
	}

	QAngle angVel = GetLocalAngularVelocity();
	if ( angVel.y < 400 )
	{
		angVel.y *= 1.1;
		SetLocalAngularVelocity( angVel );
	}

	Vector vecImpulse( 0, 0, -38.4 );	// gravity - 32ft/sec
	ApplyAbsVelocityImpulse( vecImpulse );
}

// Original apache.cpp StartupUse: starts the hunt AI when triggered (SF_WAITFORTRIGGER)
void CNPC_Apache::StartupUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	Startup();
	SetUse( NULL );
}

void CNPC_Apache::NullThink( void )
{
	// Waiting for trigger; keep the think loop alive without flying
	SetNextThink( gpGlobals->curtime + 0.1f );
}

void CNPC_Apache::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator )
{
	// ignore blades
	if ( ptr->hitgroup == 6 && ( info.GetDamageType() & ( DMG_ENERGYBEAM|DMG_BULLET|DMG_CLUB ) ) )
		return;

	// hit hard, hits cockpit, hits engines
	if ( info.GetDamage() > 50 || ptr->hitgroup == 1 || ptr->hitgroup == 2 )
	{
		if ( pAccumulator )
			pAccumulator->AccumulateMultiDamage( info, this );
		else
			AddMultiDamage( info, this );
	}
	else
	{
		UTIL_Ricochet( ptr->endpos, ptr->plane.normal );
	}
}
