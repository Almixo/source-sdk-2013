//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "hl1_c_player.h"
#include "bone_setup.h"
#include "prediction.h"
#include "c_te_legacytempents.h"
#include "hl1/hl1mp_basecombatweapon_shared.h"

ConVar cl_npc_speedmod_intime( "cl_npc_speedmod_intime", "0.25", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
ConVar cl_npc_speedmod_outtime( "cl_npc_speedmod_outtime", "1.5", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );

#if defined( CHL1_Player )
#undef CHL1_Player	
#endif

IMPLEMENT_CLIENTCLASS_DT( C_HL1_Player, DT_HL1Player, CHL1_Player )
	RecvPropInt( RECVINFO( m_bHasLongJump ) ),
	RecvPropInt( RECVINFO( m_nFlashBattery ) ),
	RecvPropBool( RECVINFO( m_bIsPullingObject ) ),

	RecvPropFloat( RECVINFO( m_flStartCharge ) ),
	RecvPropFloat( RECVINFO( m_flAmmoStartCharge ) ),
	RecvPropFloat( RECVINFO( m_flPlayAftershock ) ),
	RecvPropFloat( RECVINFO( m_flNextAmmoBurn ) )
END_RECV_TABLE()

// the sequence and cycle are worked out here, so there's nothing to check them against
BEGIN_PREDICTION_DATA( C_HL1_Player )
	DEFINE_PRED_FIELD( m_flCycle, FIELD_FLOAT, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_FIELD( m_nSequence, FIELD_INTEGER, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_FIELD( m_flStartCharge, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flAmmoStartCharge, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flPlayAftershock, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flNextAmmoBurn, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()

void C_HL1_Player::PostDataUpdate( DataUpdateType_t updateType )
{
	// our angles aren't networked, so don't let the last ones we had be undone
	SetNetworkAngles( GetLocalAngles() );

	BaseClass::PostDataUpdate( updateType );
}

C_HL1_Player::C_HL1_Player()
{
	m_pSPAnimState = nullptr;
}

C_HL1_Player::~C_HL1_Player()
{
	if ( m_pSPAnimState )
		m_pSPAnimState->Release();
}

const QAngle &C_HL1_Player::GetRenderAngles()
{
	if ( m_pSPAnimState && IsAlive() && !IsRagdoll() )
		return m_pSPAnimState->GetRenderAngles();

	return BaseClass::GetRenderAngles();
}

// moves the legs apart from the aiming torso, as GoldSrc did
void C_HL1_Player::UpdateClientSideAnimation()
{
	if ( g_pGameRules && !g_pGameRules->IsMultiplayer() && IsAlive() )
	{
		if ( !m_pSPAnimState )
			m_pSPAnimState = CreatePlayerAnimState( this );

		// keep the model upright; the pose parameter handles aiming up and down
		QAngle angles = GetLocalAngles();
		angles[PITCH] = 0;
		SetLocalAngles( angles );

		m_pSPAnimState->Update( EyeAngles()[YAW], EyeAngles()[PITCH] );
	}

	BaseClass::UpdateClientSideAnimation();
}

void C_HL1_Player::SetAnimation( PLAYER_ANIM playerAnim )
{
	// the weapons are predicted, so there's nothing to wait for from the server
	if ( !prediction->IsFirstTimePredicted() )
		return;

	if ( playerAnim == PLAYER_ATTACK1 )
		DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN );
	else if ( playerAnim == PLAYER_RELOAD )
		DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
}

// As in Half-Life, the aiming and shooting poses only count from the spine up, and
// the root, hips and legs always come from the walk, run or crawl underneath
void C_HL1_Player::StandardBlendingRules( CStudioHdr *hdr, Vector pos[], Quaternion q[], float currentTime, int boneMask )
{
	BaseClass::StandardBlendingRules( hdr, pos, q, currentTime, boneMask );

	if ( !hdr || !hdr->SequencesAvailable() || IsRagdoll() )
		return;

	float poseparam[MAXSTUDIOPOSEPARAM];
	GetPoseParameters( hdr, poseparam );

	Vector posLegs[MAXSTUDIOBONES];
	QuaternionAligned qLegs[MAXSTUDIOBONES];
	IBoneSetup boneSetup( hdr, boneMask, poseparam );
	boneSetup.InitPose( posLegs, qLegs );
	boneSetup.AccumulatePose( posLegs, qLegs, GetSequence(), GetCycle(), 1.0f, currentTime, nullptr );
	// fades out whatever the legs were doing before
	MaintainSequenceTransitions( boneSetup, GetCycle(), posLegs, qLegs );

	bool bCopy = true;

	for ( int i = 0; i < hdr->numbones(); i++ )
	{
		const int iParent = hdr->boneParent( i );

		if ( FStrEq( hdr->pBone( i )->pszName(), "Bip01 Spine" ) )
			bCopy = false;
		else if ( iParent >= 0 && FStrEq( hdr->pBone( iParent )->pszName(), "Bip01 Pelvis" ) )
			bCopy = true;

		if ( bCopy && ( hdr->boneFlags( i ) & boneMask ) )
		{
			pos[i] = posLegs[i];
			q[i] = qLegs[i];
		}
	}
}

// The casing seen from outside, which Half-Life throws from a fixed spot by the
// shooter's eyes. Through our own eyes the viewmodel throws it.
void C_HL1_Player::EjectWorldCasing( void )
{
	if ( IsLocalPlayer() && !C_BasePlayer::ShouldDrawLocalPlayer() )
		return;

	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	if ( pLocal && pLocal->GetObserverMode() == OBS_MODE_IN_EYE && pLocal->GetObserverTarget() == this )
		return;

	CBaseHL1MPCombatWeapon *pWeapon = dynamic_cast<CBaseHL1MPCombatWeapon *>( GetActiveWeapon() );
	if ( !pWeapon || pWeapon->GetShellType() < 0 )
		return;

	const int iShell = pWeapon->GetShellType();
	const QAngle angAim = EyeAngles();
	Vector vecForward, vecRight, vecUp;
	AngleVectors( angAim, &vecForward, &vecRight, &vecUp );

	// other players' view offsets and velocities aren't sent to us
	const Vector vecEyes = GetAbsOrigin() + ( ( GetFlags() & FL_DUCKING ) ? VEC_DUCK_VIEW : VEC_VIEW );
	Vector vecVelocity;
	EstimateAbsVelocity( vecVelocity );

	// shotgun shells come out further along
	const bool bShotgun = iShell == 1;
	const Vector vecShell = vecEyes + vecForward * ( bShotgun ? 32 : 20 ) + vecRight * ( bShotgun ? 6 : 4 ) - vecUp * 12;

	vecVelocity += vecRight * RandomFloat( 50, 70 ) + vecUp * RandomFloat( 100, 150 ) + vecForward * 25;

	tempents->HL1EjectBrass( vecShell, QAngle( 0, angAim[YAW], 0 ), vecVelocity, iShell );
}


// The body's shooting animations flash for whoever is looking at them. Through
// our own eyes, or a spectator's in ours, the viewmodel's flash is the only one.
void C_HL1_Player::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if ( IsMuzzleFlashAnimEvent( event ) )
	{
		if ( IsLocalPlayer() && !C_BasePlayer::ShouldDrawLocalPlayer() )
			return;

		C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
		if ( pLocal && pLocal->GetObserverMode() == OBS_MODE_IN_EYE && pLocal->GetObserverTarget() == this )
			return;
	}

	BaseClass::FireEvent( origin, angles, event, options );
}


void C_HL1_Player::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	if ( m_pSPAnimState )
		m_pSPAnimState->DoAnimationEvent( event, nData );

	if ( event == PLAYERANIMEVENT_FIRE_GUN || event == PLAYERANIMEVENT_SECOND_CASING )
		EjectWorldCasing();
}