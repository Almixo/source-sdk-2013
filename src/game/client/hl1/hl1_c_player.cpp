//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_c_player.h"
#include "bone_setup.h"
#include "hl1_player_shared.h"

extern ConVar fov_desired;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar cl_npc_speedmod_intime( "cl_npc_speedmod_intime", "0.25", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
ConVar cl_npc_speedmod_outtime( "cl_npc_speedmod_outtime", "1.5", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );

// read by the deathmatch rules. The server sets it to keep it matching the team in teamplay
ConVar cl_playermodel( "cl_playermodel", "gordon", FCVAR_USERINFO | FCVAR_ARCHIVE | FCVAR_SERVER_CAN_EXECUTE, "Multiplayer player model" );

static ConVar cl_bobcycle( "cl_bobcycle", "0.8" );
static ConVar cl_bob( "cl_bob", "0.01", FCVAR_ARCHIVE );
static ConVar cl_bobup( "cl_bobup", "0.5" );

//-----------------------------------------------------------------------------
// Purpose: V_CalcBob from Half-Life
//-----------------------------------------------------------------------------
float HL1_CalcBob( C_BasePlayer *pPlayer )
{
	static float s_flBobTime;
	static float s_flLastTime;
	static float s_flBob;

	// one step a frame, and hold still in the air
	if ( !pPlayer || !( pPlayer->GetFlags() & FL_ONGROUND ) || gpGlobals->curtime == s_flLastTime )
		return s_flBob;

	s_flLastTime = gpGlobals->curtime;
	s_flBobTime += gpGlobals->frametime;

	float flPeriod = Max( cl_bobcycle.GetFloat(), 0.01f );
	float flUp = clamp( cl_bobup.GetFloat(), 0.01f, 0.99f );

	float flCycle = s_flBobTime - (int)( s_flBobTime / flPeriod ) * flPeriod;
	flCycle /= flPeriod;

	if ( flCycle < flUp )
	{
		flCycle = M_PI * flCycle / flUp;
	}
	else
	{
		flCycle = M_PI + M_PI * ( flCycle - flUp ) / ( 1.0f - flUp );
	}

	// proportional to horizontal speed
	float flBob = pPlayer->GetAbsVelocity().Length2D() * cl_bob.GetFloat();
	flBob = flBob * 0.3f + flBob * 0.7f * sin( flCycle );
	s_flBob = clamp( flBob, -7.0f, 4.0f );

	return s_flBob;
}

#if defined( CHL1_Player )
#undef CHL1_Player
#endif

// only sent for our own player
BEGIN_RECV_TABLE_NOBASE( C_HL1_Player, DT_HL1LocalPlayerExclusive )
	RecvPropInt( RECVINFO( m_bHasLongJump ) ),
	RecvPropInt( RECVINFO( m_nFlashBattery ) ),
	RecvPropBool( RECVINFO( m_bIsPullingObject ) ),
END_RECV_TABLE()

IMPLEMENT_CLIENTCLASS_DT( C_HL1_Player, DT_HL1Player, CHL1_Player )
	RecvPropDataTable( "hl1localdata", 0, 0, &REFERENCE_RECV_TABLE( DT_HL1LocalPlayerExclusive ) ),
	RecvPropInt( RECVINFO( m_nDeathSequence ) ),
	RecvPropInt( RECVINFO( m_nAnimRestart ) ),

	RecvPropFloat( RECVINFO_NAME( m_angNetEyeAngles[0], m_angAnimEyeAngles[0] ) ),
	RecvPropFloat( RECVINFO_NAME( m_angNetEyeAngles[1], m_angAnimEyeAngles[1] ) ),
	RecvPropInt( RECVINFO( m_nFireEvents ) ),
	RecvPropInt( RECVINFO( m_nReloadEvents ) ),
	RecvPropInt( RECVINFO( m_nJumpEvents ) ),
	RecvPropInt( RECVINFO( m_nLongJumpEvents ) ),
	RecvPropBool( RECVINFO( m_bAnimSwimming ) )
END_RECV_TABLE()

// As in HL2MP: the anim state owns these, so prediction neither checks nor restores them
BEGIN_PREDICTION_DATA( C_HL1_Player )
	DEFINE_PRED_FIELD( m_flCycle, FIELD_FLOAT, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_FIELD( m_nSequence, FIELD_INTEGER, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_FIELD( m_flPlaybackRate, FIELD_FLOAT, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_ARRAY_TOL( m_flEncodedController, FIELD_FLOAT, MAXSTUDIOBONECTRLS, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE, 0.02f ),
	DEFINE_PRED_FIELD( m_nNewSequenceParity, FIELD_INTEGER, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
END_PREDICTION_DATA()

C_HL1_Player::C_HL1_Player() : m_iv_angNetEyeAngles( "C_HL1_Player::m_iv_angNetEyeAngles" )
{
	m_pAnimState = NULL;
	m_bAnimSwimming = false;
	m_angNetEyeAngles.Init();
	AddVar( &m_angNetEyeAngles, &m_iv_angNetEyeAngles, LATCH_SIMULATION_VAR );
	m_nFireEvents = m_nReloadEvents = m_nJumpEvents = m_nLongJumpEvents = 0;
	memset( m_nSeenEvents, 0, sizeof( m_nSeenEvents ) );
	m_flAnimTorsoYaw = 0.0f;
	m_angRender.Init();
	m_nDeathSequence = m_nAnimRestart = 0;
	m_nLastAnimRestart = -1;
	m_flDeathStartTime = 0.0f;
}

// Note when the server starts a death animation, or a shot, jump or reload
void C_HL1_Player::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate( updateType );

	if ( m_nAnimRestart != m_nLastAnimRestart )
	{
		m_nLastAnimRestart = m_nAnimRestart;
		m_flDeathStartTime = gpGlobals->curtime;
	}

	// in the order of PlayerAnimEvent_t
	const int nEvents[4] = { m_nFireEvents, m_nJumpEvents, m_nLongJumpEvents, m_nReloadEvents };
	for ( int i = 0; i < PLAYERANIMEVENT_COUNT; i++ )
	{
		if ( nEvents[i] == m_nSeenEvents[i] )
			continue;

		m_nSeenEvents[i] = nEvents[i];

		// a player just come into view has no events to catch up on
		if ( updateType != DATA_UPDATE_CREATED && GetModelPtr() )
		{
			if ( !m_pAnimState )
				m_pAnimState = CreatePlayerAnimState( this );
			m_pAnimState->DoAnimationEvent( (PlayerAnimEvent_t)i );
		}
	}
}

C_HL1_Player::~C_HL1_Player()
{
	if ( m_pAnimState )
		m_pAnimState->Release();
}

// Half-Life bobs the eyes as well as the gun, and lets the view go wider than 90
void C_HL1_Player::CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov )
{
	BaseClass::CalcView( eyeOrigin, eyeAngles, zNear, zFar, fov );

	if ( !IsObserver() && !IsInAVehicle() )
		eyeOrigin.z += HL1_CalcBob( this );

	// The base player caps the default FOV at 90, so go past it here. Not while zoomed.
	if ( fov == GetDefaultFOV() )
	{
		fov = Max( fov, fov_desired.GetFloat() );
	}
}

// Once a frame, from the client's list of things it animates itself
void C_HL1_Player::UpdateClientSideAnimation()
{
	CStudioHdr *pStudioHdr = GetModelPtr();
	if ( !pStudioHdr )
		return;

	if ( !m_pAnimState )
		m_pAnimState = CreatePlayerAnimState( this );

	// once dead this only clears away the weapon layers
	const QAngle angEyes = IsLocalPlayer() ? EyeAngles() : m_angNetEyeAngles;
	m_pAnimState->Update( angEyes[YAW], angEyes[PITCH] );

	if ( !IsAlive() && m_nDeathSequence >= 0 && m_nDeathSequence < pStudioHdr->GetNumSeq() )
	{
		SetSequence( m_nDeathSequence );
		SetCycle( Min( ( gpGlobals->curtime - m_flDeathStartTime ) * GetSequenceCycleRate( pStudioHdr, m_nDeathSequence ), 1.0f ) );
		SetPlaybackRate( 0.0f );

		int iPitch = LookupPoseParameter( pStudioHdr, "XR" );
		if ( iPitch >= 0 )
		{
			SetPoseParameter( pStudioHdr, iPitch, 0.0f );
		}

		for ( int i = 0; i < 4; i++ )
		{
			SetBoneController( i, 0.0f );
		}
	}

	BaseClass::UpdateClientSideAnimation();
}

// StudioEstimateGait and StudioProcessGait from the original StudioModelRenderer.cpp
const QAngle &C_HL1_Player::GetRenderAngles()
{
	if ( IsRagdoll() )
		return BaseClass::GetRenderAngles();

	if ( IsAlive() && m_pAnimState )
		return m_pAnimState->GetRenderAngles();

	m_angRender.Init( 0, EyeAngles()[YAW], 0 );
	return m_angRender;
}

const Vector &C_HL1_Player::GetRenderOrigin()
{
	m_vecRenderOrigin = BaseClass::GetRenderOrigin();

	// Ducking in mid-air raises the bottom of the box by 36 units, and our origin with it,
	// while the jump animation is still full height. The original's origin was the middle
	// of the box, which left the model reaching 18 units out of each end: do the same.
	if ( !IsRagdoll() && ( GetFlags() & FL_DUCKING ) && !( GetFlags() & FL_ONGROUND ) &&
		GetSequence() == LookupSequence( "jump" ) )
	{
		m_vecRenderOrigin.z -= ( VEC_HULL_MAX.z - VEC_DUCK_HULL_MAX.z ) * 0.5f;
	}

	return m_vecRenderOrigin;
}

// As the original: the legs come from the movement animation and everything from
// the spine up from the weapon animation, whatever bones the latter happens to move.
void C_HL1_Player::AccumulateLayers( IBoneSetup &boneSetup, Vector pos[], Quaternion q[], float currentTime )
{
	CStudioHdr *pStudioHdr = boneSetup.GetStudioHdr();

	// so far this is the movement animation, crossfaded from the one before
	Vector vecLegPos[MAXSTUDIOBONES];
	Quaternion angLegRot[MAXSTUDIOBONES];
	for ( int i = 0; i < pStudioHdr->numbones(); i++ )
	{
		vecLegPos[i] = pos[i];
		angLegRot[i] = q[i];
	}

	BaseClass::AccumulateLayers( boneSetup, pos, q, currentTime );

	if ( IsAlive() )
	{
		HL1_PoseLegs( pStudioHdr, pos, q, vecLegPos, angLegRot, m_flAnimTorsoYaw );
	}
}
