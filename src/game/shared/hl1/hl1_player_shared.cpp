//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
#include "cbase.h"
#include "tier0/vprof.h"
#include "gamerules.h"

#include "hl1_player_shared.h"

#ifdef CLIENT_DLL
#include "c_hl1mp_player.h"
//#define CRecipientFilter C_RecipientFilter
#else
#include "hl1mp_player.h"
#endif

// When moving this fast, he plays run anim.
#define ARBITRARY_RUN_SPEED		220.0f

#define MAX_STANDING_RUN_SPEED	320
#define MAX_CROUCHED_RUN_SPEED	110


// ------------------------------------------------------------------------------------------------ //
// CPlayerAnimState declaration.
// ------------------------------------------------------------------------------------------------ //

class CPlayerAnimState : public IHL1MPPlayerAnimState, public CBasePlayerAnimState
{
public:
	
	DECLARE_CLASS( CPlayerAnimState, CBasePlayerAnimState );

	CPlayerAnimState();
	void Init( CHL1_Player *pPlayer );

	// This is called by both the client and the server in the same way to trigger events for
	// players firing, jumping, throwing grenades, etc.
	virtual void DoAnimationEvent( PlayerAnimEvent_t event, int nData );
	virtual int CalcAimLayerSequence( float *flCycle, float *flAimSequenceWeight, bool bForceIdle );
	virtual float SetOuterBodyYaw( float flValue );
	virtual Activity CalcMainActivity();
	virtual void Update( float eyeYaw, float eyePitch );
	virtual float GetCurrentMaxGroundSpeed();
	virtual void ClearAnimationState();
	virtual bool ShouldUpdateAnimState();
	virtual int SelectWeightedSequence( Activity activity ) ;

	float CalcMovementPlaybackRate( bool *bIsMoving );

	virtual void		ComputePoseParam_BodyPitch( CStudioHdr *pStudioHdr );


private:
	
	const char* GetWeaponSuffix();
	int LookupReloadSequence( const char *pPrefix, const char *pWeaponSuffix );
	virtual void ComputeSequences( CStudioHdr *pStudioHdr );
	bool HandleJumping();
	bool HandleDeath( Activity *deathActivity );


private:
	
	CHL1_Player *m_pOuter;
	
	bool m_bJumping;
	bool m_bLongJump;
	bool m_bFirstJumpFrame;
	float m_flJumpStartTime;

	bool m_bFiring;
	float m_flFireStartTime;

	bool m_bReloading;
	float m_flReloadStartTime;
	CHandle<CBaseCombatWeapon> m_hActionWeapon;	// what is being fired or reloaded
	float m_flLastActionTime;	// when we were last firing or reloading

	bool m_bDying;
	Activity m_DeathActivity;
};


// Half-Life's speeds: below the first there are no footsteps, so Shift-walking is
// silent, and from the second they are running ones
void CHL1_Player::GetStepSoundVelocities( float *velwalk, float *velrun )
{
	if ( ( GetFlags() & FL_DUCKING ) || GetMoveType() == MOVETYPE_LADDER )
	{
		*velwalk = 60;
		*velrun = 80;
	}
	else
	{
		*velwalk = 120;
		*velrun = 210;
	}
}


IHL1MPPlayerAnimState* CreatePlayerAnimState( CHL1_Player *pPlayer )
{
	CPlayerAnimState *pRet = new CPlayerAnimState;
	pRet->Init( pPlayer );
	return pRet;
}


// ----------------------------------------------------------------------------- //
// CPlayerAnimState implementation.
// ----------------------------------------------------------------------------- //

CPlayerAnimState::CPlayerAnimState()
{
	m_pOuter = nullptr;
	m_bJumping = false;
	m_bLongJump = false;
	m_bFirstJumpFrame = false;
	m_bFiring = false;
	m_bReloading = false;
	m_flLastActionTime = 0.0f;
}


void CPlayerAnimState::Init( CHL1_Player *pPlayer )
{
	m_pOuter = pPlayer;
	
	CModAnimConfig config;
	config.m_flMaxBodyYawDegrees = 90;
	config.m_LegAnimType = LEGANIM_GOLDSRC;
	config.m_bUseAimSequences = true;

	BaseClass::Init( pPlayer, config );
}


const char* CPlayerAnimState::GetWeaponSuffix()
{
	CBaseCombatWeapon *pWeapon = m_pOuter->GetActiveWeapon();
	if ( pWeapon )
		return pWeapon->GetWpnData().szAnimationPrefix;
	else
		return "shotgun";
}


// The base class cross-fades between upper body sequences, and gives the one
// fading out the new one's cycle, which replays the end of a shot. Cut straight
// to and from firing and reloading instead.
void CPlayerAnimState::ComputeSequences( CStudioHdr *pStudioHdr )
{
	if ( m_bFiring || m_bReloading )
		m_flLastActionTime = gpGlobals->curtime;

	BaseClass::ComputeSequences( pStudioHdr );

#ifdef CLIENT_DLL
	// long enough for the base class's cross-fade to be over
	if ( gpGlobals->curtime - m_flLastActionTime > 0.3f )
		return;

	float flCycle = m_pOuter->GetCycle();
	float flWeight = 1.0f;
	const int iSequence = CalcAimLayerSequence( &flCycle, &flWeight, true );

	for ( int i = 0; i < NUM_AIMSEQUENCE_LAYERS; i++ )
		m_pOuter->GetAnimOverlay( AIMSEQUENCE_LAYER + i )->m_flWeight = 0.0f;

	CAnimationLayer *pLayer = m_pOuter->GetAnimOverlay( AIMSEQUENCE_LAYER );
	pLayer->m_nSequence = iSequence;
	pLayer->m_flCycle = flCycle;
	pLayer->m_flWeight = flWeight;
	pLayer->m_nOrder = AIMSEQUENCE_LAYER;
#endif
}


// not every model has every reload, or names them the same way; -1 if it has none
int CPlayerAnimState::LookupReloadSequence( const char *pPrefix, const char *pWeaponSuffix )
{
	for ( int i = 0; i < 3; i++ )
	{
		char szName[64];
		if ( i == 0 )
			Q_snprintf( szName, sizeof( szName ), "%s_reload_%s", pPrefix, pWeaponSuffix );
		else
			Q_snprintf( szName, sizeof( szName ), i == 1 ? "ref_reload_%s" : "reload_%s", pWeaponSuffix );

		int iSequence = m_pOuter->LookupSequence( szName );
		if ( iSequence != -1 )
			return iSequence;
	}

	return -1;
}


int CPlayerAnimState::CalcAimLayerSequence( float *flCycle, float *flAimSequenceWeight, bool bForceIdle )
{
	// a long jump takes over the upper body until landing, shooting or not
	if ( m_bJumping && m_bLongJump && !m_bDying )
	{
		const int iLeap = m_pOuter->LookupSequence( "long_jump" );
		if ( iLeap != -1 )
		{
			*flCycle = Min( ( gpGlobals->curtime - m_flJumpStartTime ) / m_pOuter->SequenceDuration( iLeap ), 1.0f );
			return iLeap;
		}
	}

	const char *pWeaponSuffix = GetWeaponSuffix();
	if ( !pWeaponSuffix )
		return 0;

	if ( FStrEq( pWeaponSuffix, "glock" ) )
		pWeaponSuffix = "onehanded";

	// Are we standing or crouching?
	const char *pPrefix = "ref";
	if ( m_bDying )
	{
		// While dying, only play the main sequence.. don't layer this one on top.
		*flAimSequenceWeight = 0;	
	}
	else
	{
		switch ( GetCurrentMainSequenceActivity() )
		{
		case ACT_CROUCHIDLE:
		case ACT_RUN_CROUCH:
			pPrefix = "crouch";
			break;
		}
	}

	// switching weapons abandons the shot or the reload
	if ( m_hActionWeapon.Get() != m_pOuter->GetActiveWeapon() )
		m_bFiring = m_bReloading = false;

	int iSequence = -1;
	float flStartTime = m_flFireStartTime;
	bool *pbPlaying = nullptr;

	if ( m_bFiring )
	{
		pbPlaying = &m_bFiring;
	}
	else if ( m_bReloading )
	{
		iSequence = LookupReloadSequence( pPrefix, pWeaponSuffix );
		if ( iSequence == -1 )
		{
			m_bReloading = false;	// keep aiming
		}
		else
		{
			flStartTime = m_flReloadStartTime;
			pbPlaying = &m_bReloading;
		}
	}

	if ( iSequence == -1 )
	{
		const char *pAction = m_bFiring ? "shoot" : "aim";

		// not every model has a pose for every weapon (rfink has no hive)
		char szName[64];
		Q_snprintf( szName, sizeof( szName ), "%s_%s_%s", pPrefix, pAction, pWeaponSuffix );
		if ( m_pOuter->LookupSequence( szName ) == -1 )
			pWeaponSuffix = "shotgun";

		iSequence = CalcSequenceIndex( "%s_%s_%s", pPrefix, pAction, pWeaponSuffix );
	}

	// Check if we're done firing or reloading.
	if ( pbPlaying )
	{
		float dur = m_pOuter->SequenceDuration( iSequence );
		*flCycle = ( gpGlobals->curtime - flStartTime ) / dur;
		if ( *flCycle >= 1 )
		{
			*flCycle = 1;
			*pbPlaying = false;
		}
	}

	return iSequence;
}


void CPlayerAnimState::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	if ( event == PLAYERANIMEVENT_JUMP )
	{
		// Main animation goes to ACT_HOP.
		m_bJumping = true;
		m_bLongJump = nData != 0;
		m_bFirstJumpFrame = true;
		m_flJumpStartTime = gpGlobals->curtime;
	}
	else if ( event == PLAYERANIMEVENT_FIRE_GUN )
	{
		// The middle part of the aim layer sequence becomes "shoot" until that animation is complete.
		m_bFiring = true;
		m_flFireStartTime = gpGlobals->curtime;
		m_hActionWeapon = m_pOuter->GetActiveWeapon();
		m_bReloading = false;	// e.g. a shotgun interrupted mid-reload
	}
	else if ( event == PLAYERANIMEVENT_RELOAD )
	{
		m_bReloading = true;
		m_flReloadStartTime = gpGlobals->curtime;
		m_hActionWeapon = m_pOuter->GetActiveWeapon();
	}
}


float CPlayerAnimState::SetOuterBodyYaw( float flValue )
{
//	m_pOuter->SetBoneController( 0, flValue );

	float fAcc = flValue / 4;

	for ( int i = 0; i < 4; i++ )
	{
		m_pOuter->SetBoneController( i, fAcc );
	}

	return flValue;
}


bool CPlayerAnimState::HandleJumping()
{
	if ( m_bJumping )
	{
		if ( m_bFirstJumpFrame )
		{
			m_bFirstJumpFrame = false;
			RestartMainSequence();	// Reset the animation.
		}

		// Don't check if he's on the ground for a sec.. sometimes the client still has the
		// on-ground flag set right when the message comes in.
		if ( gpGlobals->curtime - m_flJumpStartTime > 0.2f )
		{
			if ( m_pOuter->GetFlags() & FL_ONGROUND )
			{
				m_bJumping = false;
				RestartMainSequence();	// Reset the animation.
			}
		}
	}

	// Are we still jumping? If so, keep playing the jump animation.
	return m_bJumping;
}

int CPlayerAnimState::SelectWeightedSequence( Activity activity ) 
{
	// swimming once the waist is under; other players' water level isn't sent to us
	if ( UTIL_PointContents( m_pOuter->WorldSpaceCenter() ) & MASK_WATER )
		activity = GetOuterXYSpeed() > 0.1f ? ACT_SWIM : ACT_HOVER;
	else if ( activity == ACT_RUN_CROUCH )
		activity = ACT_CROUCH;

	// there are several idles, and choosing at random would change every frame
	int iSequence = ( activity == ACT_IDLE ) ? m_pOuter->LookupSequence( "look_idle" ) : m_pOuter->SelectWeightedSequence( activity );

	return iSequence == -1 ? 0 : iSequence;
}

bool CPlayerAnimState::HandleDeath( Activity *deathActivity )
{
	if ( m_bDying )
	{
		if ( m_pOuter->IsAlive() )
		{
			m_bDying = false;
		}
		else
		{
			*deathActivity = m_DeathActivity;
		}
	}
	return m_bDying;
}


Activity CPlayerAnimState::CalcMainActivity()
{
	Activity deathActivity = ACT_IDLE;
	if ( HandleDeath( &deathActivity ) )
	{
		return deathActivity;
	}
	// As in Half-Life, the legs follow the speed through ducked jumps and long jumps;
	// the long jump's own animation is played by the upper body alone
	else if ( HandleJumping() && !m_bLongJump && !( m_pOuter->GetFlags() & FL_DUCKING ) )
	{
		return ACT_HOP;
	}
	else
	{
		Activity idealActivity = ACT_IDLE;
		float flOuterSpeed = GetOuterXYSpeed();

		if ( m_pOuter->GetFlags() & FL_DUCKING )
		{
			if ( flOuterSpeed > 0.1f )
				idealActivity = ACT_RUN_CROUCH;
			else
				idealActivity = ACT_CROUCHIDLE;
		}
		else
		{
			if ( flOuterSpeed > 0.1f )
			{
				if ( flOuterSpeed > ARBITRARY_RUN_SPEED )
					idealActivity = ACT_RUN;
				else
					idealActivity = ACT_WALK;
			}
			else
			{
				idealActivity = ACT_IDLE;
			}
		}

		return idealActivity	;
	}
}


// the speed the legs are moving at when played at normal rate; the playback rate
// is scaled by how this compares with how fast the player is really going
void CPlayerAnimState::Update( float eyeYaw, float eyePitch )
{
	BaseClass::Update( eyeYaw, eyePitch );

	// The base class plays the main sequence to match the ground speed, which the
	// jump animation has nothing to do with
	if ( m_bJumping && !m_bLongJump && !( m_pOuter->GetFlags() & FL_DUCKING ) )
		m_pOuter->SetPlaybackRate( 1.0f );
}

float CPlayerAnimState::GetCurrentMaxGroundSpeed()
{
	const float flSequenceSpeed = m_pOuter->GetSequenceGroundSpeed( m_pOuter->GetSequence() );
	if ( flSequenceSpeed > 0.0f )
		return flSequenceSpeed;

	// for animations that don't travel, such as swimming
	Activity act = GetCurrentMainSequenceActivity();
	if ( act == ACT_CROUCHIDLE || act == ACT_RUN_CROUCH )
		return MAX_CROUCHED_RUN_SPEED;
	else
		return MAX_STANDING_RUN_SPEED;
}


void CPlayerAnimState::ClearAnimationState()
{
	m_bJumping = false;
	m_bFiring = false;
	m_bReloading = false;
	m_bDying = false;

	BaseClass::ClearAnimationState();
}


bool CPlayerAnimState::ShouldUpdateAnimState()
{
	return true;
}

float CPlayerAnimState::CalcMovementPlaybackRate( bool *bIsMoving )
{
	// Determine ideal playback rate
	Vector vel;
	GetOuterAbsVelocity( vel );

	float flReturnValue = BaseClass::CalcMovementPlaybackRate( bIsMoving );

	Activity eActivity = GetOuter()->GetSequenceActivity( GetOuter()->GetSequence() ) ;

	if ( eActivity == ACT_RUN || eActivity == ACT_WALK || eActivity == ACT_CROUCH )
	{
		// backwards is a matter of heading alone, not of falling or looking up or down
		vel.z = 0.0f;
		VectorNormalize( vel );

		Vector vForward;
		AngleVectors( QAngle( 0.0f, GetOuter()->EyeAngles()[YAW], 0.0f ), &vForward );

		float flDot = DotProduct( vel, vForward );

		if ( flDot < 0 )
		{
			flReturnValue *= -1;
		}
	}

	return flReturnValue;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CPlayerAnimState::ComputePoseParam_BodyPitch( CStudioHdr *pStudioHdr )
{
	VPROF( "CBasePlayerAnimState::ComputePoseParam_BodyPitch" );

	// Get pitch from v_angle
	float flPitch = -m_flEyePitch;
	if ( flPitch > 180.0f )
	{
		flPitch -= 360.0f;
	}
	flPitch = clamp( flPitch, -50, 45 );

	// See if we have a blender for pitch
	int pitch = GetOuter()->LookupPoseParameter( pStudioHdr, "XR" );
	if ( pitch < 0 )
		return;

	GetOuter()->SetPoseParameter( pStudioHdr, pitch, flPitch );
	g_flLastBodyPitch = flPitch;
}

