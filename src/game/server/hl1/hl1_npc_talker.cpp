//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
#include "cbase.h"
#include "hl1_npc_talker.h"
#include "hl1_ai_basenpc.h"
#include "scripted.h"
#include "ai_interactions.h"
#include "doors.h"

#include "te_effect_dispatch.h"

ConVar hl1_debug_sentence_volume( "hl1_debug_sentence_volume", "0" );
ConVar hl1_fixup_sentence_sndlevel( "hl1_fixup_sentence_sndlevel", "1" );

//#define TALKER_LOOK 0

BEGIN_DATADESC( CHL1NPCTalker )

	DEFINE_ENTITYFUNC( Touch ),
	DEFINE_FIELD( m_bInBarnacleMouth,	FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bSaidWounded,		FIELD_BOOLEAN ),
	DEFINE_USEFUNC( FollowerUse ),

END_DATADESC()

void CHL1NPCTalker::RunTask( const Task_t *pTask )
{
	switch ( pTask->iTask )
	{
		case TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS:
			{
				float distance;

				distance = (m_vecLastPosition - GetLocalOrigin()).Length2D();

				// Walk path until far enough away
				if ( distance > pTask->flTaskData || 
					 GetNavigator()->GetGoalType() == GOALTYPE_NONE )
				{
					TaskComplete();
					GetNavigator()->ClearGoal();		// Stop moving
				}
				break;
			}



		case TASK_MOVE_TO_TARGET_RANGE:
			RunMoveToTargetRange( pTask->flTaskData, ACT_WALK, ACT_RUN );
			break;

		case TASK_FACE_PLAYER:
		{
			CBaseEntity *pPlayer = GetPlayerToFace();
			if ( !pPlayer )
			{
				TaskFail( FAIL_NO_PLAYER );
				break;
			}

			GetMotor()->SetIdealYawToTargetAndUpdate( pPlayer->GetAbsOrigin(), AI_KEEP_YAW_SPEED );
			SetTurnActivity();
			IdleHeadTurn( pPlayer );

			if ( IsWaitFinished() && GetMotor()->DeltaIdealYaw() < 10 )
			{
				TaskComplete();
			}
			break;
		}

		case TASK_TALKER_CLIENT_STARE:
		case TASK_TALKER_LOOK_AT_CLIENT:
		{
			CBasePlayer *pPlayer = HL1_GetNearestPlayer( GetAbsOrigin() );
			
			// track head to the client for a while.
			if ( m_NPCState == NPC_STATE_IDLE		&& 
				 !IsMoving()								&&
				 !GetExpresser()->IsSpeaking() )
			{
			
				if ( pPlayer )
				{
					IdleHeadTurn( pPlayer );
				}
			}
			else
			{
				// started moving or talking
				TaskFail( "moved away" );
				return;
			}

			if ( pTask->iTask == TASK_TALKER_CLIENT_STARE )
			{
				if ( !pPlayer )
				{
					TaskFail( FAIL_NO_PLAYER );
					return;
				}

				// fail out if the player looks away or moves away.
				if ( ( pPlayer->GetAbsOrigin() - GetAbsOrigin() ).Length2D() > TALKER_STARE_DIST )
				{
					// player moved away.
					TaskFail( NO_TASK_FAILURE );
				}

				Vector vForward;
				AngleVectors( pPlayer->GetAbsAngles(), &vForward );
				if ( UTIL_DotPoints( pPlayer->GetAbsOrigin(), GetAbsOrigin(), vForward ) < m_flFieldOfView )
				{
					// player looked away
					TaskFail( "looked away" );
				}
			}

			if ( gpGlobals->curtime > m_flWaitFinished )
			{
				TaskComplete( NO_TASK_FAILURE );
			}

			break;
		}

		case TASK_WAIT_FOR_MOVEMENT:
		{
			if ( GetExpresser()->IsSpeaking() && GetSpeechTarget())
			{
				// ALERT(at_console, "walking, talking\n");
				IdleHeadTurn( GetSpeechTarget(), GetExpresser()->GetTimeSpeechComplete() - gpGlobals->curtime );
			}
			else if ( GetEnemy() )
			{
				IdleHeadTurn( GetEnemy() );
			}

			BaseClass::RunTask( pTask );

			break;
		}

		case TASK_TALKER_EYECONTACT:
		{
			if (!IsMoving() && GetExpresser()->IsSpeaking() && GetSpeechTarget())
			{
				// ALERT( at_console, "waiting %f\n", m_flStopTalkTime - gpGlobals->time );
				IdleHeadTurn( GetSpeechTarget(), GetExpresser()->GetTimeSpeechComplete() - gpGlobals->curtime );
			}
			
			BaseClass::RunTask( pTask );
			
			break;

		}

				
		default:
		{
			if ( GetExpresser()->IsSpeaking() && GetSpeechTarget())
			{
				IdleHeadTurn( GetSpeechTarget(), GetExpresser()->GetTimeSpeechComplete() - gpGlobals->curtime );
			}
			else if ( GetEnemy() && m_NPCState == NPC_STATE_COMBAT )
			{
				IdleHeadTurn( GetEnemy() );
			}

			BaseClass::RunTask( pTask );
			break;
		}
	}
}

void CHL1NPCTalker::Event_Killed( const CTakeDamageInfo &info )
{
	// as in Half-Life, friends who see a player kill one of them turn on players
	CBaseEntity *pAttacker = info.GetAttacker();
	if ( pAttacker && pAttacker->IsPlayer() && m_NPCState != NPC_STATE_PRONE )
	{
		for ( int i = 0; i < TLK_CFRIENDS; i++ )
		{
			CBaseEntity *pFriend = nullptr;
			while ( ( pFriend = EnumFriends( pFriend, i, true ) ) )
			{
				CAI_BaseNPC *pNPC = pFriend->MyNPCPointer();
				if ( pNPC && pNPC->IsAlive() )
					pNPC->Remember( bits_MEMORY_PROVOKED );
			}
		}

		LimitHL1Followers( pAttacker, 0 );
	}

	SetUse( NULL );	
	BaseClass::Event_Killed( info );

	if ( UTIL_IsLowViolence() )
	{
		SUB_StartLVFadeOut( 0.0f );
	}
}

bool CHL1NPCTalker::CanBecomeRagdoll( void )
{
	if ( UTIL_IsLowViolence() )
	{
		return false;
	}

	return BaseClass::CanBecomeRagdoll();
}

bool CHL1NPCTalker::ShouldGib( const CTakeDamageInfo &info )
{
	if ( UTIL_IsLowViolence() )
		return false;

	if ( info.GetDamageType() & DMG_NEVERGIB )
		 return false;

	if ( ( g_pGameRules->Damage_ShouldGibCorpse( info.GetDamageType() ) && m_iHealth < GIB_HEALTH_VALUE ) || ( info.GetDamageType() & DMG_ALWAYSGIB ) )
		 return true;
	
	return false;
}

void CHL1NPCTalker::SUB_StartLVFadeOut( float delay, bool bNotSolid )
{
	SetThink( &CHL1NPCTalker::SUB_LVFadeOut );
	SetNextThink( gpGlobals->curtime + delay );
	SetRenderColorA( 255 );
	m_nRenderMode = kRenderNormal;

	if ( bNotSolid )
	{
		AddSolidFlags( FSOLID_NOT_SOLID );
		SetLocalAngularVelocity( vec3_angle );
	}
}

void CHL1NPCTalker::SUB_LVFadeOut( void )
{
	if( VPhysicsGetObject() )
	{
		if( VPhysicsGetObject()->GetGameFlags() & FVPHYSICS_PLAYER_HELD || GetEFlags() & EFL_IS_BEING_LIFTED_BY_BARNACLE )
		{
			// Try again in a few seconds.
			SetNextThink( gpGlobals->curtime + 5 );
			SetRenderColorA( 255 );
			return;
		}
	}

	float dt = gpGlobals->frametime;
	if ( dt > 0.1f )
	{
		dt = 0.1f;
	}
	m_nRenderMode = kRenderTransTexture;
	int speed = Max( 3.0f, 256*dt ); // fade out over 3 seconds
	SetRenderColorA( UTIL_Approach( 0, m_clrRender->a, speed ) );
	NetworkStateChanged();

	if ( m_clrRender->a == 0 )
	{
		UTIL_Remove( this );
	}
	else
	{
		SetNextThink( gpGlobals->curtime );
	}
}

void CHL1NPCTalker::ModifyOrAppendCriteria( AI_CriteriaSet &criteriaSet )
{
	BaseClass::ModifyOrAppendCriteria( criteriaSet );

	bool predisaster = HasSpawnFlags( SF_NPC_PREDISASTER );

	criteriaSet.AppendCriteria( "disaster", predisaster ? "[disaster::pre]" : "[disaster::post]" );
}

void CHL1NPCTalker::StartTask( const Task_t *pTask )
{
	switch( pTask->iTask )
	{
		case TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS:
		{
			GetNavigator()->SetMovementActivity( ACT_WALK );
			break;
		}
		case TASK_MOVE_TO_TARGET_RANGE:
		{
			if ( !GetTarget() )
			{
				TaskFail( FAIL_NO_TARGET );
			}
			else if ( (GetTarget()->GetAbsOrigin() - GetAbsOrigin()).Length2D() < pTask->flTaskData )
			{
				TaskComplete();
			}
			else if ( !MoveToFollowTarget( ACT_WALK, pTask->flTaskData ) )
			{
				TaskFail( FAIL_NO_ROUTE );
			}
			break;
		}
		case TASK_FACE_PLAYER:
			SetWait( pTask->flTaskData );
			break;
		case TASK_HL1TALKER_CANT_FOLLOW:
			StopFollowing( false );
			Speak( TLK_STOP );
			TaskComplete();
			break;
		case TASK_TALKER_SPEAK:
			// ask question or make statement
			FIdleSpeak();
			TaskComplete();
			break;
		default:
			BaseClass::StartTask( pTask );
			break;
	}
}

//=========================================================
// FIdleSpeak
// ask question of nearby friend, or make statement
//=========================================================
int CHL1NPCTalker::FIdleSpeak ( void )
{ 
	if (!IsOkToSpeak())
		return false;

	// player we're following is alive and wounded?
	CBaseEntity *pLeader = GetFollowTarget();
	if ( pLeader && pLeader->IsPlayer() && pLeader->IsAlive() )
	{
		AIConcept_t concept = nullptr;

		if ( pLeader->GetHealth() <= pLeader->GetMaxHealth() / 8 && !GetExpresser()->SpokeConcept( TLK_PLHURT3 ) )
		{
			concept = TLK_PLHURT3;
		}
		else if ( pLeader->GetHealth() <= pLeader->GetMaxHealth() / 4 && !GetExpresser()->SpokeConcept( TLK_PLHURT2 ) )
		{
			concept = TLK_PLHURT2;
		}
		else if ( pLeader->GetHealth() <= pLeader->GetMaxHealth() / 2 && !GetExpresser()->SpokeConcept( TLK_PLHURT1 ) )
		{
			concept = TLK_PLHURT1;
		}

		if ( concept && GetExpresser()->CanSpeakConcept( concept ) )
		{
			SetSpeechTarget( pLeader );
			if ( Speak( concept ) )
				return true;
		}
	}

	// if there is a friend nearby to speak to, play sentence, set friend's response time, return
	// try to talk to any standing or sitting scientists nearby
	CBaseEntity *pentFriend = FindNearestFriend( false );
	CHL1NPCTalker *pentTalker = dynamic_cast<CHL1NPCTalker *>( pentFriend );
	if (pentTalker && RandomInt(0,1) )
	{
		Speak( TLK_QUESTION );
		SetSpeechTarget( pentFriend );

		// virtual so that e.g. sitting scientists can answer in their own way
		pentTalker->SetAnswerQuestion( this );
		pentTalker->GetExpresser()->BlockSpeechUntil( GetExpresser()->GetTimeSpeechComplete() );

		GetExpresser()->BlockSpeechUntil( gpGlobals->curtime + RandomFloat(4.8, 5.2) );

		//DevMsg( "Asking some question!\n" );
		return true;
	}
	else if ( RandomInt(0,1)) 	// otherwise, play an idle statement
	{
		//DevMsg( "Making idle statement!\n" );

		Speak( TLK_IDLE );
		// set global min delay for next conversation
		GetExpresser()->BlockSpeechUntil( gpGlobals->curtime + RandomFloat(4.8, 5.2) );
		return true;
	}

	// never spoke
	GetExpresser()->BlockSpeechUntil( 0 );
	m_flNextIdleSpeechTime = gpGlobals->curtime + 3;
	return false;
}



//=========================================================
// Another talker asked us a question
//=========================================================
void CHL1NPCTalker::SetAnswerQuestion( CNPCSimpleTalker *pSpeaker )
{
	BaseClass::SetAnswerQuestion( pSpeaker );

	if ( !m_hCine )
	{
		SetSchedule( SCHED_TALKER_IDLE_RESPONSE );
	}
}

bool CHL1NPCTalker::IsValidSpeechTarget( int flags, CBaseEntity *pEntity )
{
	if ( pEntity == this )
		return false;

	CHL1NPCTalker *pentTarget = dynamic_cast<CHL1NPCTalker *>( pEntity );
	if ( pentTarget )
	{
		if ( !(flags & AIST_IGNORE_RELATIONSHIP) )
		{
			if ( pEntity->IsPlayer() )
			{
				if ( !IsPlayerAlly( (CBasePlayer *)pEntity ) )
					return false;
			}
			else
			{
				if ( IRelationType( pEntity ) != D_LI )
					return false;
			}
		}		

		if ( !pEntity->IsAlive() )
			// don't dead people
			return false;

		// Ignore no-target entities
		if ( pEntity->GetFlags() & FL_NOTARGET )
			return false;

		CAI_BaseNPC *pNPC = pEntity->MyNPCPointer();
		if ( pNPC )
		{
			// If not a NPC for some reason, or in a script.
			//if ( (pNPC->m_NPCState == NPC_STATE_SCRIPT || pNPC->m_NPCState == NPC_STATE_PRONE))
			//	return false;

			if ( pNPC->IsInAScript() )
				return false;

			// Don't bother people who don't want to be bothered
			if ( !pNPC->CanBeUsedAsAFriend() )
				return false;
		}

		if ( flags & AIST_FACING_TARGET )
		{
			if ( pEntity->IsPlayer() )
				return HasCondition( COND_SEE_PLAYER );
			else if ( !FInViewCone( pEntity ) )
				return false;
		}

		return FVisible( pEntity );
	}
	else
		return BaseClass::IsValidSpeechTarget( flags, pEntity );
}

//-----------------------------------------------------------------------------
// Purpose: Returns the player being followed, if any. As in Half-Life this is
//			simply the target entity, when that is a player.
//-----------------------------------------------------------------------------
CBaseEntity *CHL1NPCTalker::GetFollowTarget( void )
{
	CBaseEntity *pTarget = GetTarget();

	if ( pTarget && pTarget->IsPlayer() )
		return pTarget;

	return nullptr;
}

//-----------------------------------------------------------------------------
// Purpose: Stop following a leader who has died, he may respawn before the
//			schedule is selected again
//-----------------------------------------------------------------------------
void CHL1NPCTalker::PrescheduleThink( void )
{
	BaseClass::PrescheduleThink();

	CBaseEntity *pLeader = GetFollowTarget();
	if ( pLeader && !pLeader->IsAlive() )
	{
		StopFollowing( true );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Build a path to the target entity
//-----------------------------------------------------------------------------
bool CHL1NPCTalker::MoveToFollowTarget( Activity activity, float flRange )
{
	AI_NavGoal_t goal( GetTarget()->GetAbsOrigin(), activity );
	goal.pTarget = GetTarget();

	return GetNavigator()->SetGoal( goal );
}

//-----------------------------------------------------------------------------
// Purpose: Half-Life's TASK_MOVE_TO_TARGET_RANGE, walking when close and
//			running when far behind
//-----------------------------------------------------------------------------
void CHL1NPCTalker::RunMoveToTargetRange( float flRange, Activity walkActivity, Activity runActivity )
{
	CBaseEntity *pTarget = GetTarget();

	if ( !pTarget )
	{
		TaskFail( FAIL_NO_TARGET );
		return;
	}

	if ( GetNavigator()->GetGoalType() == GOALTYPE_NONE )
	{
		TaskComplete();
		return;
	}

	Vector vecGoal = GetNavigator()->GetGoalPos();
	float flDistance = ( vecGoal - GetAbsOrigin() ).Length2D();

	// Re-evaluate when you think you're finished, or the target has moved too far
	if ( GetNavigator()->GetNavType() != NAV_JUMP &&
		 ( flDistance < flRange || ( vecGoal - pTarget->GetAbsOrigin() ).Length() > flRange * 0.5 ) )
	{
		flDistance = ( pTarget->GetAbsOrigin() - GetAbsOrigin() ).Length2D();
		GetNavigator()->UpdateGoalPos( pTarget->GetAbsOrigin() );
	}

	// overlap the range to prevent oscillation
	if ( flDistance < flRange )
	{
		TaskComplete();
		GetNavigator()->StopMoving();
	}
	else if ( flDistance < 190 && GetNavigator()->GetMovementActivity() != walkActivity )
	{
		GetNavigator()->SetMovementActivity( walkActivity );
	}
	else if ( flDistance >= 270 && GetNavigator()->GetMovementActivity() != runActivity )
	{
		GetNavigator()->SetMovementActivity( runActivity );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Who TASK_FACE_PLAYER turns to
//-----------------------------------------------------------------------------
CBaseEntity *CHL1NPCTalker::GetPlayerToFace( void )
{
	if ( GetFollowTarget() )
		return GetFollowTarget();

	return HL1_GetNearestPlayer( GetAbsOrigin() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CHL1NPCTalker::SelectSchedule ( void )
{
	switch( m_NPCState )
	{
	case NPC_STATE_PRONE:
		{
			if (m_bInBarnacleMouth)
			{
				return SCHED_HL1TALKER_BARNACLE_CHOMP;
			}
			else
			{
				return SCHED_HL1TALKER_BARNACLE_HIT;
			}
		}
	}

	// complain once about being wounded, as Half-Life does
	if ( !m_bSaidWounded && m_NPCState == NPC_STATE_IDLE && m_iHealth <= m_iMaxHealth * 0.75f )
	{
		GetExpresser()->ClearSpokeConcept( TLK_WOUND );
		m_bSaidWounded = Speak( TLK_WOUND );
	}

	// CAI_PlayerAlly plays the pain sound on every new schedule while a wounded ally
	// has not spoken TLK_WOUND. HL1 talkers only cry out when they are actually hit.
	if ( !SpokeConcept( TLK_WOUND ) )
	{
		SetSpokeConcept( TLK_WOUND, nullptr, false );
	}

	if ( m_NPCState == NPC_STATE_IDLE || m_NPCState == NPC_STATE_ALERT )
	{
		if ( GetFollowTarget() )
		{
			if ( !GetEnemy() )
			{
				if ( HasCondition( COND_LIGHT_DAMAGE ) || HasCondition( COND_HEAVY_DAMAGE ) )
					return SCHED_SMALL_FLINCH;

				if ( HasCondition( COND_PLAYER_PUSHING ) )
					return SCHED_HL1TALKER_FOLLOW_MOVE_AWAY;

				return SCHED_TARGET_FACE;
			}
		}
		else if ( HasCondition( COND_PLAYER_PUSHING ) )
		{
			// Player wants me to move
			return SCHED_HL1TALKER_MOVE_AWAY;
		}
	}

	return BaseClass::SelectSchedule();
}

void CHL1NPCTalker::Precache()
{
	// the base talker looks for HL2 classnames
	m_szFriends[0] = "monster_scientist";
	m_szFriends[1] = "monster_sitting_scientist";
	m_szFriends[2] = "monster_barney";

	BaseClass::Precache();

	PrecacheScriptSound( "Barney.Close" );
}

bool CHL1NPCTalker::HandleInteraction(int interactionType, void *data, CBaseCombatCharacter* sourceEnt)
{
	if (interactionType == g_interactionBarnacleVictimDangle)
	{
		// Force choosing of a new schedule
		ClearSchedule( "NPC talker being eaten by a barnacle" );
		m_bInBarnacleMouth	= true;
		return true;
	}
	else if ( interactionType == g_interactionBarnacleVictimReleased )
	{
		SetState ( NPC_STATE_IDLE );

		CPASAttenuationFilter filter( this );

		CSoundParameters params;

		if ( GetParametersForSound( "Barney.Close", params, nullptr ) )
		{
			EmitSound_t ep( params );
			ep.m_nPitch = GetExpresser()->GetVoicePitch();

			EmitSound( filter, entindex(), ep );
		}

		m_bInBarnacleMouth	= false;
		SetAbsVelocity( vec3_origin );
		SetMoveType( MOVETYPE_STEP );
		return true;
	}
	else if ( interactionType == g_interactionBarnacleVictimGrab )
	{
		if ( GetFlags() & FL_ONGROUND )
		{
			SetGroundEntity( nullptr );
		}
		
		if ( GetState() == NPC_STATE_SCRIPT )
		{
			if ( m_hCine )
			{
				 m_hCine->CancelScript();
			}
		}

		SetState( NPC_STATE_PRONE );
		ClearSchedule( "NPC talker grabbed by a barnacle" );
		
		CTakeDamageInfo info;
		PainSound( info );
		return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL1NPCTalker::StartFollowing(	CBaseEntity *pLeader )
{
	if ( m_hCine )
	{
		m_hCine->CancelScript();
	}

	if ( GetEnemy() )
	{
		SetIdealState( NPC_STATE_ALERT );
	}

	SetTarget( pLeader );

	if ( !HasSpawnFlags( SF_NPC_GAG ) )
	{
		if ( m_iszUse != NULL_STRING )
		{
			PlaySentence( STRING( m_iszUse ), 0.0f );
		}
		else
		{
			Speak( TLK_STARTFOLLOW );
		}

		SetSpeechTarget( pLeader );
	}

	// Don't say hi after you've started following
	GetExpresser()->SetSpokeConcept( TLK_HELLO, nullptr );
	ClearCondition( COND_PLAYER_PUSHING );
	ClearSchedule( "Started following" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHL1NPCTalker::CanFollow( void )
{
	if ( m_NPCState == NPC_STATE_SCRIPT )
	{
		if ( !m_hCine || !m_hCine->CanInterrupt() )
			return false;
	}

	if ( !IsAlive() )
		return false;

	return !GetFollowTarget();
}

int CHL1NPCTalker::PlayScriptedSentence( const char *pszSentence, float delay, float volume, soundlevel_t soundlevel, bool bConcurrent, CBaseEntity *pListener )
{
	if( hl1_debug_sentence_volume.GetBool() )
	{
		Msg( "SENTENCE: %s Vol:%f SndLevel:%d\n", GetDebugName(), volume, soundlevel );
	}

	if( hl1_fixup_sentence_sndlevel.GetBool() )
	{
		if( soundlevel < SNDLVL_TALKING )
		{
			soundlevel = SNDLVL_TALKING;
		}
	}

	return BaseClass::PlayScriptedSentence( pszSentence, delay, volume, soundlevel, bConcurrent, pListener );
}

Disposition_t CHL1NPCTalker::IRelationType( CBaseEntity *pTarget )
{
	if ( pTarget->IsPlayer() )
	{
		if ( HasMemory( bits_MEMORY_PROVOKED ) )
		{
			return D_HT;
		}
	}

	return BaseClass::IRelationType( pTarget );
}

void CHL1NPCTalker::Touch( CBaseEntity *pOther )
{
	if ( m_NPCState == NPC_STATE_SCRIPT )
		 return;

	BaseClass::Touch(pOther);

	// face whoever is pushing, TASK_MOVE_AWAY_PATH backs away from the ideal yaw
	if ( pOther->IsPlayer() && HasCondition( COND_PLAYER_PUSHING ) )
	{
		GetMotor()->SetIdealYawToTarget( pOther->GetAbsOrigin() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL1NPCTalker::StopFollowing( bool bClearSchedule )
{
	CBaseEntity *pLeader = GetFollowTarget();
	if ( !pLeader )
		return;

	if ( !HasMemory( bits_MEMORY_PROVOKED ) && !HasSpawnFlags( SF_NPC_GAG ) )
	{
		if ( m_iszUnUse != NULL_STRING )
		{
			PlaySentence( STRING( m_iszUnUse ), 0.0f );
		}
		else
		{
			Speak( TLK_STOPFOLLOW );
		}

		SetSpeechTarget( pLeader );
	}

	// Stop him from walking toward the player
	if ( GetNavigator()->GetGoalTarget() == pLeader )
	{
		GetNavigator()->StopMoving();
	}

	SetTarget( nullptr );

	if ( bClearSchedule )
	{
		ClearSchedule( "Stopped following" );
	}

	if ( GetEnemy() )
	{
		SetIdealState( NPC_STATE_COMBAT );
	}
}

void CHL1NPCTalker::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator )
{
	// Skip the HL2 classes in between: CAI_BaseHumanoid makes a head hit from
	// an unseen player lethal, which HL1 doesn't do (helmets count as head hits)
	CAI_BaseNPC::TraceAttack( info, vecDir, ptr, pAccumulator );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHL1NPCTalker::FollowerUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	// Don't allow use during a scripted_sentence
	if ( GetUseTime() > gpGlobals->curtime )
		return;

	if ( pCaller && pCaller->IsPlayer() )
	{
		// Pre-disaster followers can't be used
		if ( m_spawnflags & SF_NPC_PREDISASTER )
		{
			SetSpeechTarget( pCaller );
			DeclineFollowing();
		}
		else if ( CanFollow() )
		{
			// keep at most one existing follower before this one joins
			LimitHL1Followers( pCaller, 1 );

			if ( HasMemory( bits_MEMORY_PROVOKED ) )
			{
				DevMsg( "I'm not following you, you evil person!\n" );
			}
			else
			{
				StartFollowing( pCaller );
			}
		}
		else
		{
			StopFollowing( true );
		}
	}
}

//=========================================================
// The base LimitFollowers searches by HL2 class names
//=========================================================
void CHL1NPCTalker::LimitHL1Followers( CBaseEntity *pPlayer, int maxFollowers )
{
	CAI_BaseNPC **ppAIs = g_AI_Manager.AccessAIs();
	int count = 0;

	for ( int i = 0; i < g_AI_Manager.NumAIs(); i++ )
	{
		CHL1NPCTalker *pTalker = dynamic_cast<CHL1NPCTalker *>( ppAIs[i] );
		if ( !pTalker || pTalker == this || !pTalker->IsAlive() || pTalker->GetFollowTarget() != pPlayer )
			continue;

		if ( ++count > maxFollowers )
		{
			pTalker->StopFollowing();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CHL1NPCTalker::TranslateSchedule( int scheduleType )
{
	switch( scheduleType )
	{
	case SCHED_TARGET_FACE:
		// speak during 'use', rolled once per think as Source can pick several schedules in one
		if ( gpGlobals->curtime >= m_flNextUseSpeakRoll )
		{
			m_flNextUseSpeakRoll = gpGlobals->curtime + 0.1f;

			if ( RandomInt( 0, 99 ) < 2 )
				return SCHED_HL1TALKER_IDLE_SPEAK_WAIT;
		}

		return SCHED_IDLE_STAND;
	}

	return BaseClass::TranslateSchedule( scheduleType );
}

float CHL1NPCTalker::PickLookTarget( bool bExcludePlayers, float minTime, float maxTime )
{
	return RandomFloat( 5.0f, 10.0f );
}

void CHL1NPCTalker::IdleHeadTurn( CBaseEntity *pTarget, float flDuration, float flImportance )
{
	// Must be able to turn our head
	if (!(CapabilitiesGet() & bits_CAP_TURN_HEAD))
		return;

	// If the target is invalid, or we're in a script, do nothing
	if ( ( !pTarget ) || ( m_NPCState == NPC_STATE_SCRIPT ) )
		return;

	// Fill in a duration if we haven't specified one
	if ( flDuration == 0.0f )
	{
		 flDuration = RandomFloat( 2.0, 4.0 );
	}

	// Add a look target
	AddLookTarget( pTarget, 1.0, flDuration );
}

void CHL1NPCTalker::SetHeadDirection( const Vector &vTargetPos, float flInterval)
{
#ifdef TALKER_LOOK
	// Draw line in body, head, and eye directions
	Vector vEyePos = EyePosition();
	Vector vHeadDir = HeadDirection3D();
	Vector vBodyDir = BodyDirection2D();

	//UNDONE <<TODO>>
	// currently eye dir just returns head dir, so use vTargetPos for now
	//Vector vEyeDir;	w
	//EyeDirection3D(&vEyeDir);
	NDebugOverlay::Line( vEyePos, vEyePos+(50*vHeadDir), 255, 0, 0, false, 0.1 );
	NDebugOverlay::Line( vEyePos, vEyePos+(50*vBodyDir), 0, 255, 0, false, 0.1 );
	NDebugOverlay::Line( vEyePos, vTargetPos, 0, 0, 255, false, 0.1 );
#endif

}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CHL1NPCTalker::CorpseGib( const CTakeDamageInfo &info )
{
	CEffectData	data;
	
	data.m_vOrigin = WorldSpaceCenter();
	data.m_vNormal = data.m_vOrigin - info.GetDamagePosition();
	VectorNormalize( data.m_vNormal );
	
	data.m_flScale = RemapVal( m_iHealth, 0, -500, 1, 3 );
	data.m_flScale = clamp( data.m_flScale, 1, 3 );

    data.m_nMaterial = 1;
	data.m_nHitBox = -m_iHealth;

	data.m_nColor = BloodColor();
	
	DispatchEffect( "HL1Gib", data );

	CSoundEnt::InsertSound( SOUND_MEAT, GetAbsOrigin(), 256, 0.5f, this );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHL1NPCTalker::OnObstructingDoor( AILocalMoveGoal_t *pMoveGoal, CBaseDoor *pDoor, float distClear, AIMoveResult_t *pResult )
{
	// If we can't get through the door, try and open it
	if ( BaseClass::OnObstructingDoor( pMoveGoal, pDoor, distClear, pResult ) )
	{
		if  ( IsMoveBlocked( *pResult ) && pMoveGoal->directTrace.vHitNormal != vec3_origin )
		{
			// Can't do anything if the door's locked
			if ( !pDoor->m_bLocked && !pDoor->HasSpawnFlags(SF_DOOR_NONPCS) )
			{
				// Tell the door to open
				variant_t emptyVariant;
				pDoor->AcceptInput( "Open", this, this, emptyVariant, USE_TOGGLE );
				*pResult = AIMR_OK;
			}
		}
		return true;
	}

	return false;
}

// HL1 version - never return Ragdoll as the automatic schedule at the end of a 
// scripted sequence
int CHL1NPCTalker::SelectDeadSchedule()
{
	// Alread dead (by animation event maybe?)
	// Is it safe to set it to SCHED_NONE?
	if ( m_lifeState == LIFE_DEAD )
		 return SCHED_NONE;

	CleanupOnDeath();
	return SCHED_DIE;
}


AI_BEGIN_CUSTOM_NPC( monster_hl1talker, CHL1NPCTalker )

	DECLARE_TASK( TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS )
	DECLARE_TASK( TASK_HL1TALKER_CANT_FOLLOW )

	//=========================================================
	// > SCHED_HL1TALKER_FOLLOW_MOVE_AWAY
	//=========================================================
	DEFINE_SCHEDULE 
	(
		SCHED_HL1TALKER_FOLLOW_MOVE_AWAY,

		"	Tasks"
		"		 TASK_SET_FAIL_SCHEDULE						SCHEDULE:SCHED_TARGET_FACE"
		"		 TASK_STORE_LASTPOSITION					0"
		"		 TASK_MOVE_AWAY_PATH						100"
		"		 TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS	100"
		"		 TASK_STOP_MOVING							0"
		"		 TASK_SET_SCHEDULE							SCHEDULE:SCHED_TARGET_FACE"
		""
		"	Interrupts"
	)

	//=========================================================
	// > SCHED_HL1TALKER_MOVE_AWAY
	//=========================================================
	DEFINE_SCHEDULE 
	(
		SCHED_HL1TALKER_MOVE_AWAY,

		"	Tasks"
		"		 TASK_SET_FAIL_SCHEDULE						SCHEDULE:SCHED_HL1TALKER_MOVE_AWAY_FAIL"
		"		 TASK_STORE_LASTPOSITION					0"
		"		 TASK_MOVE_AWAY_PATH						100"
		"		 TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS	100"
		"		 TASK_STOP_MOVING							0"
		"		 TASK_FACE_PLAYER							0.5"
		""
		"	Interrupts"
	)

	//=========================================================
	// > SCHED_HL1TALKER_MOVE_AWAY_FAIL
	//=========================================================
	DEFINE_SCHEDULE 
	(
		SCHED_HL1TALKER_MOVE_AWAY_FAIL,

		"	Tasks"
		"		TASK_STOP_MOVING			0"
		"		TASK_FACE_PLAYER			0.5"
		""
		"	Interrupts"
	)

	//=========================================================
	// > SCHED_HL1TALKER_IDLE_SPEAK_WAIT
	//=========================================================
	DEFINE_SCHEDULE 
	(
		SCHED_HL1TALKER_IDLE_SPEAK_WAIT,

		"	Tasks"
		"		TASK_SET_ACTIVITY			ACTIVITY:ACT_SIGNAL3"	// Stop and talk
		"		TASK_TALKER_SPEAK			0"
		"		TASK_TALKER_EYECONTACT		0"
		"		TASK_WAIT					2"
		""
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_PLAYER_PUSHING"
		"		COND_LIGHT_DAMAGE"
		"		COND_HEAVY_DAMAGE"
	)

	//=========================================================
	// > SCHED_HL1TALKER_BARNACLE_HIT
	//=========================================================
	DEFINE_SCHEDULE
	(
		SCHED_HL1TALKER_BARNACLE_HIT,

		"	Tasks"
		"		TASK_STOP_MOVING			0"
		"		TASK_PLAY_SEQUENCE			ACTIVITY:ACT_BARNACLE_HIT"
		"		TASK_SET_SCHEDULE			SCHEDULE:SCHED_HL1TALKER_BARNACLE_PULL"
		""
		"	Interrupts"
	)

	//=========================================================
	// > SCHED_HL1TALKER_BARNACLE_PULL
	//=========================================================
	DEFINE_SCHEDULE
	(
		SCHED_HL1TALKER_BARNACLE_PULL,

		"	Tasks"
		"		 TASK_PLAY_SEQUENCE			ACTIVITY:ACT_BARNACLE_PULL"
		""
		"	Interrupts"
	)

	//=========================================================
	// > SCHED_HL1TALKER_BARNACLE_CHOMP
	//=========================================================
	DEFINE_SCHEDULE
	(
		SCHED_HL1TALKER_BARNACLE_CHOMP,

		"	Tasks"
		"		 TASK_PLAY_SEQUENCE			ACTIVITY:ACT_BARNACLE_CHOMP"
		"		 TASK_SET_SCHEDULE			SCHEDULE:SCHED_HL1TALKER_BARNACLE_CHEW"
		""
		"	Interrupts"
	)

	//=========================================================
	// > SCHED_HL1TALKER_BARNACLE_CHEW
	//=========================================================
	DEFINE_SCHEDULE
	(
		SCHED_HL1TALKER_BARNACLE_CHEW,

		"	Tasks"
		"		 TASK_PLAY_SEQUENCE			ACTIVITY:ACT_BARNACLE_CHEW"
	)

AI_END_CUSTOM_NPC()
