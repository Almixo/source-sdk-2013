//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Half-Life's player animation on top of the SDK's anim state. The main
//			sequence is the legs and layers over it hold the weapon.
//
//=============================================================================//

#include "cbase.h"
#include "tier0/vprof.h"
#include "bone_setup.h"
#include "hl1_player_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define HL1_RUN_SPEED		220.0f
#define HL1_STILL_SPEED		5.0f	// below this the player is standing still
#define HL1_MAX_TWIST		120.0f	// past this the legs turn round and run backwards
#define HL1_BLEND_TIME		0.2f	// to fade between weapon poses

ConVar sv_hl1_maxlegrate( "sv_hl1_maxlegrate", "1", FCVAR_REPLICATED,
	"Fastest the legs of models/player.mdl may move, compared with how they were animated" );

void HL1_PoseLegs( CStudioHdr *pStudioHdr, Vector pos[], Quaternion q[],
	const Vector vecLegPos[], const Quaternion angLegRot[], float flTorsoYaw )
{
	const int iSpine = Studio_BoneIndexByName( pStudioHdr, "Bip01 Spine" );
	if ( iSpine < 0 )
		return;

	// parents always come before their children
	bool bUpperBody[MAXSTUDIOBONES];
	for ( int i = 0; i < pStudioHdr->numbones(); i++ )
	{
		const int iParent = pStudioHdr->pBone( i )->parent;
		bUpperBody[i] = ( i == iSpine ) || ( iParent >= 0 && bUpperBody[iParent] );

		if ( !bUpperBody[i] )
		{
			pos[i] = vecLegPos[i];
			q[i] = angLegRot[i];
		}
	}

	// bone controllers turn the spine on the models which have them
	if ( pStudioHdr->numbonecontrollers() > 0 )
		return;

	// turn the spine towards the aim
	Quaternion angParent( 0, 0, 0, 1 );
	for ( int i = pStudioHdr->pBone( iSpine )->parent; i >= 0; i = pStudioHdr->pBone( i )->parent )
	{
		Quaternion angChild = angParent;
		QuaternionMult( q[i], angChild, angParent );
	}

	Quaternion angTwist, angModel, angTwisted, angParentInverse;
	AxisAngleQuaternion( Vector( 0, 0, 1 ), flTorsoYaw, angTwist );
	QuaternionMult( angParent, q[iSpine], angModel );
	QuaternionMult( angTwist, angModel, angTwisted );
	QuaternionConjugate( angParent, angParentInverse );
	QuaternionMult( angParentInverse, angTwisted, q[iSpine] );
}

class CPlayerAnimState : public IHL1MPPlayerAnimState, public CBasePlayerAnimState
{
public:
	DECLARE_CLASS( CPlayerAnimState, CBasePlayerAnimState );

	CPlayerAnimState( CHL1_Player *pPlayer );

	virtual void DoAnimationEvent( PlayerAnimEvent_t event );
	virtual void ClearAnimationState();
	virtual bool ShouldUpdateAnimState();

	virtual void ComputeSequences( CStudioHdr *pStudioHdr );
	virtual Activity CalcMainActivity();
	virtual int CalcAimLayerSequence( float *flCycle, float *flAimSequenceWeight, bool bForceIdle );

	virtual float SetOuterBodyYaw( float flValue );
	virtual float GetCurrentMaxGroundSpeed() { return HL1_MAXSPEED; }
	virtual float CalcMovementPlaybackRate( bool *bIsMoving );

protected:
	virtual void ComputePoseParam_BodyPitch( CStudioHdr *pStudioHdr );
	virtual void ComputePoseParam_BodyYaw();

private:
	static const int HL1_MAXSPEED = 320;

	void SetAimLayer( int iLayer, int iSequence, float flCycle, float flWeight );
	float GetSpeed( Vector &vecVelocity );
	bool IsFullBody() const;	// jumping and swimming leave no room for the weapon
	int LookupAim( const char *pszStance, const char *pszAction, const char *pszSuffix );

	CHL1_Player *m_pPlayer;

	Activity m_MainActivity;

	bool m_bJumping;
	bool m_bLongJump;
	float m_flJumpStartTime;

	bool m_bFiring;
	float m_flFireStartTime;

	bool m_bReloading;
	float m_flReloadStartTime;
	CHandle<CBaseCombatWeapon> m_hReloadWeapon;

	// the weapon pose, and the one it is fading from; -1 for none
	int m_iAimSequence;
	int m_iLastAimSequence;
	float m_flAimCycle;
	float m_flLastAimCycle;
	float m_flAimChangeTime;

	float m_flFeetYaw;
	float m_flLegCycle;
	float m_flLastTime;
	bool m_bBackwards;
};

IHL1MPPlayerAnimState* CreatePlayerAnimState( CHL1_Player *pPlayer )
{
	return new CPlayerAnimState( pPlayer );
}

CPlayerAnimState::CPlayerAnimState( CHL1_Player *pPlayer )
{
	m_pPlayer = pPlayer;
	m_MainActivity = ACT_IDLE;
	m_flFeetYaw = m_flLegCycle = m_flLastTime = 0.0f;
	m_flJumpStartTime = m_flFireStartTime = m_flReloadStartTime = 0.0f;
	m_bBackwards = false;

	CModAnimConfig config;
	config.m_flMaxBodyYawDegrees = HL1_MAX_TWIST;
	config.m_LegAnimType = LEGANIM_GOLDSRC;
	config.m_bUseAimSequences = true;
	Init( pPlayer, config );
}

void CPlayerAnimState::ClearAnimationState()
{
	m_bJumping = m_bLongJump = m_bFiring = m_bReloading = false;
	m_iAimSequence = m_iLastAimSequence = -1;
	m_flAimCycle = m_flLastAimCycle = m_flAimChangeTime = 0.0f;
	BaseClass::ClearAnimationState();
}

bool CPlayerAnimState::ShouldUpdateAnimState()
{
	// death is a single full body animation, which SetAnimation() handles
	return m_pPlayer->IsAlive();
}

void CPlayerAnimState::DoAnimationEvent( PlayerAnimEvent_t event )
{
	switch ( event )
	{
	case PLAYERANIMEVENT_JUMP:
	case PLAYERANIMEVENT_LONG_JUMP:
		m_bJumping = true;
		m_bLongJump = ( event == PLAYERANIMEVENT_LONG_JUMP );
		m_flJumpStartTime = gpGlobals->curtime;

		// a long jump leaves the legs running
		if ( !m_bLongJump )
		{
			m_flLegCycle = 0.0f;
		}
		break;

	case PLAYERANIMEVENT_FIRE_GUN:
		m_bFiring = true;
		m_flFireStartTime = gpGlobals->curtime;
		m_bReloading = false;	// e.g. a shotgun interrupted mid-reload
		break;

	case PLAYERANIMEVENT_RELOAD:
		m_bReloading = true;
		m_flReloadStartTime = gpGlobals->curtime;
		m_hReloadWeapon = m_pPlayer->GetActiveWeapon();
		break;

	default:
		break;
	}
}

float CPlayerAnimState::GetSpeed( Vector &vecVelocity )
{
	GetOuterAbsVelocity( vecVelocity );

	// riding a train is not walking
	if ( m_pPlayer->GetFlags() & ( FL_FROZEN | FL_ATCONTROLS ) )
		vecVelocity.Init();

	return vecVelocity.Length2D();
}

Activity CPlayerAnimState::CalcMainActivity()
{
	// give the player a moment to leave the ground before looking for a landing
	if ( m_bJumping && gpGlobals->curtime - m_flJumpStartTime > 0.2f && ( m_pPlayer->GetFlags() & FL_ONGROUND ) )
		m_bJumping = false;

	Vector vecVelocity;
	const float flSpeed = GetSpeed( vecVelocity );

	// as in Half-Life, the legs follow the speed through a long jump, whose own
	// animation is played by the upper body alone
	if ( m_bJumping && !m_bLongJump )
		return ACT_HOP;

	if ( m_pPlayer->m_bAnimSwimming )
		return ( flSpeed > HL1_STILL_SPEED ) ? ACT_SWIM : ACT_HOVER;

	if ( m_pPlayer->GetFlags() & FL_DUCKING )
		return ( flSpeed > HL1_STILL_SPEED ) ? ACT_CROUCH : ACT_CROUCHIDLE;

	if ( flSpeed > HL1_RUN_SPEED )
		return ACT_RUN;

	return ( flSpeed > HL1_STILL_SPEED ) ? ACT_WALK : ACT_IDLE;
}

bool CPlayerAnimState::IsFullBody() const
{
	return m_MainActivity == ACT_HOP || m_MainActivity == ACT_SWIM || m_MainActivity == ACT_HOVER;
}

void CPlayerAnimState::ComputeSequences( CStudioHdr *pStudioHdr )
{
	m_MainActivity = CalcMainActivity();

	const int iMain = Max( m_MainActivity == ACT_IDLE ? m_pPlayer->LookupSequence( "deep_idle" )
		: m_pPlayer->SelectWeightedSequence( m_MainActivity ), 0 );

	// the legs carry on from the same point in the cycle, as in Half-Life
	m_pPlayer->SetSequence( iMain );

	float flCycle = 0.0f, flWeight = 1.0f;
	int iAim = CalcAimLayerSequence( &flCycle, &flWeight, false );
	if ( IsFullBody() )
	{
		iAim = -1;	// the main sequence has the whole body
	}

	// as Half-Life, fade from one weapon pose to the next, but start a shot at once
	if ( iAim != m_iAimSequence )
	{
		m_iLastAimSequence = m_iAimSequence;
		m_flLastAimCycle = m_flAimCycle;
		m_iAimSequence = iAim;

		m_flAimChangeTime = gpGlobals->curtime;
		if ( m_bFiring && iAim >= 0 )
		{
			m_flAimChangeTime -= HL1_BLEND_TIME;
		}
	}
	m_flAimCycle = flCycle;

	const float flFade = clamp( ( gpGlobals->curtime - m_flAimChangeTime ) / HL1_BLEND_TIME, 0.0f, 1.0f );

	// the old pose underneath and the new one over it
	float flLastWeight = 1.0f;
	if ( flFade >= 1.0f )
	{
		flLastWeight = 0.0f;
	}
	else if ( m_iAimSequence < 0 )
	{
		flLastWeight = 1.0f - flFade;
	}

	SetAimLayer( 0, m_iLastAimSequence, m_flLastAimCycle, flLastWeight );
	SetAimLayer( 1, m_iAimSequence, m_flAimCycle, flFade );
}

void CPlayerAnimState::SetAimLayer( int iLayer, int iSequence, float flCycle, float flWeight )
{
	if ( iSequence < 0 )
	{
		iSequence = 0;
		flWeight = 0.0f;
	}

	CAnimationLayer *pLayer = m_pPlayer->GetAnimOverlay( iLayer );
	pLayer->m_nSequence = iSequence;
	pLayer->m_flCycle = flCycle;
	pLayer->m_flWeight = flWeight;
	pLayer->m_nOrder = iLayer;
	pLayer->m_flPlaybackRate = 0.0f;
#ifndef CLIENT_DLL
	pLayer->m_fFlags = ANIM_LAYER_ACTIVE;
#endif
}

int CPlayerAnimState::LookupAim( const char *pszStance, const char *pszAction, const char *pszSuffix )
{
	char szName[64];
	Q_snprintf( szName, sizeof( szName ), "%s_%s_%s", pszStance, pszAction, pszSuffix );
	return m_pPlayer->LookupSequence( szName );
}

int CPlayerAnimState::CalcAimLayerSequence( float *flCycle, float *flAimSequenceWeight, bool bForceIdle )
{
	// a long jump takes over the upper body until landing, shooting or not
	if ( m_bJumping && m_bLongJump )
	{
		const int iLeap = m_pPlayer->LookupSequence( "long_jump" );
		if ( iLeap >= 0 )
		{
			const float flLeapTime = m_pPlayer->SequenceDuration( iLeap );
			*flCycle = flLeapTime > 0.0f ? Min( ( gpGlobals->curtime - m_flJumpStartTime ) / flLeapTime, 1.0f ) : 1.0f;
			return iLeap;
		}
	}

	CBaseCombatWeapon *pWeapon = m_pPlayer->GetActiveWeapon();
	const char *pszSuffix = pWeapon ? pWeapon->GetWpnData().szAnimationPrefix : "onehanded";
	const char *pszStance = ( m_pPlayer->GetFlags() & FL_DUCKING ) ? "crouch" : "ref";

	if ( m_bReloading && m_hReloadWeapon.Get() != pWeapon )
		m_bReloading = false;

	int iSequence = -1;
	float flStartTime = 0.0f;
	bool *pbPlaying = NULL;

	if ( m_bFiring )
	{
		iSequence = LookupAim( pszStance, "shoot", pszSuffix );
		flStartTime = m_flFireStartTime;
		pbPlaying = &m_bFiring;
	}
	else if ( m_bReloading )
	{
		// not every model has every reload, or names them the same way
		iSequence = LookupAim( pszStance, "reload", pszSuffix );
		if ( iSequence < 0 )
			iSequence = LookupAim( "ref", "reload", pszSuffix );
		if ( iSequence < 0 )	// models/player.mdl
		{
			char szName[64];
			Q_snprintf( szName, sizeof( szName ), "reload_%s", pszSuffix );
			iSequence = m_pPlayer->LookupSequence( szName );
		}

		if ( iSequence < 0 )
		{
			m_bReloading = false;
		}
		else
		{
			flStartTime = m_flReloadStartTime;
			pbPlaying = &m_bReloading;
		}
	}

	if ( iSequence < 0 )
	{
		iSequence = LookupAim( pszStance, m_bFiring ? "shoot" : "aim", pszSuffix );

		// not every model has a pose for every weapon (rfink has no hive)
		if ( iSequence < 0 )
			iSequence = Max( LookupAim( pszStance, m_bFiring ? "shoot" : "aim", "onehanded" ), 0 );
	}

	const float flDuration = m_pPlayer->SequenceDuration( iSequence );

	if ( pbPlaying )
	{
		*flCycle = flDuration > 0.0f ? ( gpGlobals->curtime - flStartTime ) / flDuration : 1.0f;
		if ( *flCycle >= 1.0f )
		{
			*flCycle = 1.0f;
			*pbPlaying = false;
		}
	}
	else
	{
		*flCycle = flDuration > 0.0f ? fmodf( gpGlobals->curtime / flDuration, 1.0f ) : 0.0f;
	}

	return iSequence;
}

void CPlayerAnimState::ComputePoseParam_BodyPitch( CStudioHdr *pStudioHdr )
{
	const int iPitch = m_pPlayer->LookupPoseParameter( pStudioHdr, "XR" );
	if ( iPitch >= 0 )
	{
		m_pPlayer->SetPoseParameter( pStudioHdr, iPitch, IsFullBody() ? 0.0f : -m_flEyePitch );
	}
}

// As Half-Life turns and advances the legs
void CPlayerAnimState::ComputePoseParam_BodyYaw()
{
	const float dt = clamp( gpGlobals->curtime - m_flLastTime, 0.0f, 1.0f );
	m_flLastTime = gpGlobals->curtime;

	if ( !m_bCurrentFeetYawInitialized )
	{
		m_bCurrentFeetYawInitialized = true;
		m_flFeetYaw = m_flEyeYaw;
	}

	Vector vecVelocity;
	const float flSpeed = GetSpeed( vecVelocity );
	float flMovement = flSpeed * dt;
	float flTwist = 0.0f;
	m_bBackwards = false;

	if ( IsFullBody() )
	{
		m_flFeetYaw = m_flEyeYaw;
	}
	else
	{
		if ( flSpeed < HL1_STILL_SPEED )
		{
			const float flDiff = AngleNormalize( m_flEyeYaw - m_flFeetYaw );
			m_flFeetYaw += flDiff * ( dt < 0.25f ? dt * 4 : dt );
			flMovement = 0.0f;
		}
		else
		{
			m_flFeetYaw = RAD2DEG( atan2( vecVelocity.y, vecVelocity.x ) );
		}
		m_flFeetYaw = AngleNormalize( m_flFeetYaw );

		flTwist = AngleNormalize( m_flEyeYaw - m_flFeetYaw );
		if ( fabs( flTwist ) > HL1_MAX_TWIST )
		{
			// standing, the feet are turned round; moving, they run backwards
			const float flHalf = flTwist > 0 ? -180.0f : 180.0f;
			m_flFeetYaw = AngleNormalize( m_flFeetYaw - flHalf );
			flTwist += flHalf;
			flMovement = -flMovement;
			m_bBackwards = true;
		}
	}

	m_flCurrentFeetYaw = m_flFeetYaw;	// the base class turns the server's model to this
	m_angRender.Init( 0, m_flFeetYaw, 0 );
	SetOuterBodyYaw( flTwist );

	const int iSequence = m_pPlayer->GetSequence();

	const float flDuration = m_pPlayer->SequenceDuration( iSequence );
	const float flStride = IsFullBody() ? 0.0f : m_pPlayer->GetSequenceGroundSpeed( iSequence ) * flDuration;

	if ( m_bJumping && !m_bLongJump )
	{
		m_flLegCycle = flDuration > 0.0f ? Min( ( gpGlobals->curtime - m_flJumpStartTime ) / flDuration, 1.0f ) : 1.0f;
	}
	else
	{
		// walking advances with the distance covered, everything else with time
		if ( flStride > 0.0f )
		{
			float flStep = flMovement / flStride;

			// Half-Life's speeds outrun the short strides of models/player.mdl: rather
			// let its feet slide than hurry the animation
			if ( m_pPlayer->GetModelPtr()->numbonecontrollers() == 0 )
			{
				const float flMaxStep = sv_hl1_maxlegrate.GetFloat() * dt / flDuration;
				flStep = clamp( flStep, -flMaxStep, flMaxStep );
			}

			m_flLegCycle += flStep;
		}
		else if ( flDuration > 0.0f )
			m_flLegCycle += dt / flDuration;

		m_flLegCycle -= floorf( m_flLegCycle );
	}

	m_pPlayer->SetCycle( m_flLegCycle );
}

float CPlayerAnimState::SetOuterBodyYaw( float flValue )
{
	// remembered for HL1_PoseLegs(), as jumping and swimming need no twist
	m_pPlayer->m_flAnimTorsoYaw = flValue;

	for ( int i = 0; i < 4; i++ )
	{
		m_pPlayer->SetBoneController( i, flValue / 4.0f );
	}
	return flValue;
}

// the cycle is set by hand above, so nothing else may advance it
float CPlayerAnimState::CalcMovementPlaybackRate( bool *bIsMoving )
{
	*bIsMoving = true;
	return 0.0f;
}
