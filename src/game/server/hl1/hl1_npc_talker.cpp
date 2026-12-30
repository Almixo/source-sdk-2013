//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "hl1_npc_talker.h"
#include "scripted.h"
#include "ai_interactions.h"
#include "doors.h"

#include "te_effect_dispatch.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar hl1_debug_sentence_volume( "hl1_debug_sentence_volume", "0" );
ConVar hl1_fixup_sentence_sndlevel( "hl1_fixup_sentence_sndlevel", "1" );

BEGIN_DATADESC( CHL1NPCTalker )

	DEFINE_ENTITYFUNC( Touch ),
	DEFINE_FIELD( m_bInBarnacleMouth,	FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flAnswerTime,		FIELD_TIME ),

END_DATADESC()

void CHL1NPCTalker::RunTask( const Task_t *pTask )
{
	switch ( pTask->iTask )
	{
		case TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS:
		{
			float distance;

			distance = ( m_vecLastPosition - GetLocalOrigin() ).Length2D();

			// Walk path until far enough away
			if ( distance > pTask->flTaskData ||
				 GetNavigator()->GetGoalType() == GOALTYPE_NONE )
			{
				TaskComplete();
				GetNavigator()->ClearGoal();		// Stop moving
			}
			break;
		}

		case TASK_TALKER_CLIENT_STARE:
		case TASK_TALKER_LOOK_AT_CLIENT:
		{
			CBasePlayer *pPlayer = UTIL_GetLocalPlayer();

			// track head to the client for a while.
			if ( m_NPCState == NPC_STATE_IDLE &&
				 !IsMoving() &&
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

			if ( pTask->iTask == TASK_TALKER_CLIENT_STARE && pPlayer )
			{
				// fail out if the player looks away or moves away.
				if ( ( pPlayer->GetAbsOrigin() - GetAbsOrigin() ).Length2D() > TALKER_STARE_DIST )
				{
					// player moved away.
					TaskFail( NO_TASK_FAILURE );
				}

				if ( !IsPlayerLookingAtMe( pPlayer ) )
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
			if ( GetExpresser()->IsSpeaking() && GetSpeechTarget() != NULL )
			{
				IdleHeadTurn( GetSpeechTarget(), GetExpresser()->GetTimeSpeechComplete() - gpGlobals->curtime );
			}
			else if ( GetEnemy() )
			{
				IdleHeadTurn( GetEnemy() );
			}

			BaseClass::RunTask( pTask );

			break;
		}

		case TASK_FACE_PLAYER:
		{
			CBasePlayer *pPlayer = UTIL_GetLocalPlayer();

			if ( pPlayer )
			{
				IdleHeadTurn( pPlayer );
				if ( gpGlobals->curtime > m_flWaitFinished && GetMotor()->DeltaIdealYaw() < 10 )
				{
					TaskComplete();
				}
			}
			else
			{
				TaskFail( FAIL_NO_PLAYER );
			}

			break;
		}

		case TASK_TALKER_EYECONTACT:
		{
			if ( !IsMoving() && GetExpresser()->IsSpeaking() && GetSpeechTarget() != NULL )
			{
				IdleHeadTurn( GetSpeechTarget(), GetExpresser()->GetTimeSpeechComplete() - gpGlobals->curtime );
			}

			BaseClass::RunTask( pTask );

			break;
		}

		default:
		{
			if ( GetExpresser()->IsSpeaking() && GetSpeechTarget() != NULL )
			{
				IdleHeadTurn( GetSpeechTarget(), GetExpresser()->GetTimeSpeechComplete() - gpGlobals->curtime );
			}
			else if ( GetEnemy() && m_NPCState == NPC_STATE_COMBAT )
			{
				IdleHeadTurn( GetEnemy() );
			}
			else if ( GetFollowTarget() )
			{
				IdleHeadTurn( GetFollowTarget() );
			}

			BaseClass::RunTask( pTask );
			break;
		}
	}
}

bool CHL1NPCTalker::ShouldGib( const CTakeDamageInfo &info )
{
	if ( info.GetDamageType() & DMG_NEVERGIB )
		return false;

	if ( ( g_pGameRules->Damage_ShouldGibCorpse( info.GetDamageType() ) && m_iHealth < GIB_HEALTH_VALUE ) || ( info.GetDamageType() & DMG_ALWAYSGIB ) )
		return true;

	return false;
}

void CHL1NPCTalker::StartTask( const Task_t *pTask )
{
	switch ( pTask->iTask )
	{
		case TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS:
		{
			GetNavigator()->SetMovementActivity( ACT_WALK );
			break;
		}
		default:
			BaseClass::StartTask( pTask );
			break;
	}
}

int CHL1NPCTalker::SelectSchedule ( void )
{
	switch ( m_NPCState )
	{
	case NPC_STATE_PRONE:
		{
			if ( m_bInBarnacleMouth )
			{
				return SCHED_HL1TALKER_BARNACLE_CHOMP;
			}
			else
			{
				return SCHED_HL1TALKER_BARNACLE_HIT;
			}
		}
	}

	return BaseClass::SelectSchedule();
}

//=========================================================
// IsPlayerLookingAtMe - uses the view, because the player's
// own angles follow his feet.
//=========================================================
bool CHL1NPCTalker::IsPlayerLookingAtMe( CBasePlayer *pPlayer )
{
	if ( !pPlayer )
		return false;

	Vector vecForward;
	AngleVectors( pPlayer->EyeAngles(), &vecForward );

	return ( UTIL_DotPoints( pPlayer->GetAbsOrigin(), GetAbsOrigin(), vecForward ) >= m_flFieldOfView );
}

//=========================================================
// SetAnswerQuestion - someone asked me something. Answer
// once he's had time to say it.
//=========================================================
void CHL1NPCTalker::SetAnswerQuestion( CNPCSimpleTalker *pSpeaker )
{
	m_flAnswerTime = gpGlobals->curtime + RandomFloat( 3.0f, 4.0f );
	SetSpeechTarget( pSpeaker );
}

void CHL1NPCTalker::PrescheduleThink( void )
{
	BaseClass::PrescheduleThink();

	if ( !m_flAnswerTime || gpGlobals->curtime < m_flAnswerTime )
		return;

	m_flAnswerTime = 0;

	if ( ( m_NPCState == NPC_STATE_IDLE || m_NPCState == NPC_STATE_ALERT ) && !IsInAScript() )
	{
		// The one asking holds off everyone's idle talk, so don't check IsOkToSpeak
		Speak( TLK_ANSWER );
	}
}

int CHL1NPCTalker::SelectNonCombatSpeechSchedule( void )
{
	int iSchedule = BaseClass::SelectNonCombatSpeechSchedule();

	if ( iSchedule != SCHED_TALKER_IDLE_WATCH_CLIENT && iSchedule != SCHED_TALKER_IDLE_WATCH_CLIENT_STARE )
		return iSchedule;

	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
	if ( !pPlayer )
		return iSchedule;

	// go into the special STARE schedule if the player is close, and looking at me too.
	if ( ( pPlayer->GetAbsOrigin() - GetAbsOrigin() ).Length2D() < TALKER_STARE_DIST && IsPlayerLookingAtMe( pPlayer ) )
		return SCHED_TALKER_IDLE_WATCH_CLIENT_STARE;

	return SCHED_TALKER_IDLE_WATCH_CLIENT;
}

void CHL1NPCTalker::Precache()
{
	BaseClass::Precache();

	m_szFriends[0] = "monster_scientist";
	m_szFriends[1] = "monster_sitting_scientist";
	m_szFriends[2] = "monster_barney";

	PrecacheScriptSound( "Barney.Close" );
}

bool CHL1NPCTalker::HandleInteraction( int interactionType, void *data, CBaseCombatCharacter* sourceEnt )
{
	if ( interactionType == g_interactionBarnacleVictimDangle )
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

		if ( GetParametersForSound( "Barney.Close", params, NULL ) )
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
			SetGroundEntity( NULL );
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

void CHL1NPCTalker::StartFollowing( CBaseEntity *pLeader )
{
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

	BaseClass::StartFollowing( pLeader );
}

int CHL1NPCTalker::PlayScriptedSentence( const char *pszSentence, float delay, float volume, soundlevel_t soundlevel, bool bConcurrent, CBaseEntity *pListener )
{
	if ( hl1_debug_sentence_volume.GetBool() )
	{
		Msg( "SENTENCE: %s Vol:%f SndLevel:%d\n", GetDebugName(), volume, soundlevel );
	}

	if ( hl1_fixup_sentence_sndlevel.GetBool() )
	{
		if ( soundlevel < SNDLVL_TALKING )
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

	BaseClass::Touch( pOther );
}

void CHL1NPCTalker::StopFollowing( void )
{
	if ( GetFollowTarget() != NULL && !( m_afMemory & bits_MEMORY_PROVOKED ) )
	{
		if ( !HasSpawnFlags( SF_NPC_GAG ) )
		{
			if ( m_iszUnUse != NULL_STRING )
			{
				PlaySentence( STRING( m_iszUnUse ), 0.0f );
			}
			else
			{
				Speak( TLK_STOPFOLLOW );
			}

			SetSpeechTarget( GetFollowTarget() );
		}
	}

	BaseClass::StopFollowing();
}

void CHL1NPCTalker::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator )
{
	if ( info.GetDamage() >= 1.0 && !( info.GetDamageType() & DMG_SHOCK ) )
	{
		UTIL_BloodImpact( ptr->endpos, vecDir, BloodColor(), 4 );
	}

	// Not BaseClass: CAI_BaseHumanoid makes a player's close head shot
	// lethal if the NPC doesn't know about him yet. Half-Life has no
	// such thing, and Barney's helmet counts as his head.
	CAI_BaseNPC::TraceAttack( info, vecDir, ptr, pAccumulator );
}

//=========================================================
// OnTakeDamage_Alive - the base class ignores a hit that
// doesn't add up to a full point of damage. In Half-Life a
// hit that was stopped by armor still hurts, so do
// everything but take the health.
//=========================================================
int CHL1NPCTalker::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	float flDamage = info.GetDamage();

	if ( m_takedamage != DAMAGE_YES || flDamage <= 0 || flDamage + GetDamageAccumulator() >= 1.0 )
	{
		return BaseClass::OnTakeDamage_Alive( info );
	}

	// Add it to the accumulator, so that enough of these still take health
	CBaseCombatCharacter::OnTakeDamage_Alive( info );

	m_takedamage = DAMAGE_EVENTS_ONLY;
	int iResult = BaseClass::OnTakeDamage_Alive( info );
	m_takedamage = DAMAGE_YES;

	return iResult;
}

//=========================================================
// ProvokeFriends - a player killed me. Everyone who saw it
// turns on him, and nobody follows him any longer.
//=========================================================
void CHL1NPCTalker::ProvokeFriends( CBaseEntity *pKiller )
{
	CBaseEntity *pFriend = NULL;
	int i;

	// for each friend in this bsp...
	for ( i = 0; i < TLK_CFRIENDS; i++ )
	{
		while ( ( pFriend = EnumFriends( pFriend, i, true ) ) != NULL )
		{
			CAI_BaseNPC *pNPC = pFriend->MyNPCPointer();
			if ( pNPC )
			{
				pNPC->Remember( bits_MEMORY_PROVOKED );
			}
		}
	}

	StopExtraFollowers( pKiller, 0 );
}

//=========================================================
// StopExtraFollowers - lets this many others keep following
// the leader, and stops the rest. I don't count myself.
//=========================================================
void CHL1NPCTalker::StopExtraFollowers( CBaseEntity *pLeader, int iMaxFollowers )
{
	CBaseEntity *pFriend = NULL;
	int iCount = 0;

	// for each friend in this bsp...
	for ( int i = 0; i < TLK_CFRIENDS; i++ )
	{
		while ( ( pFriend = EnumFriends( pFriend, i, false ) ) != NULL )
		{
			CHL1NPCTalker *pTalker = dynamic_cast<CHL1NPCTalker *>( pFriend );
			if ( pTalker && pTalker->GetFollowTarget() == pLeader )
			{
				iCount++;
				if ( iCount > iMaxFollowers )
				{
					pTalker->StopFollowing();
				}
			}
		}
	}
}

void CHL1NPCTalker::Event_Killed( const CTakeDamageInfo &info )
{
	CBaseEntity *pKiller = info.GetAttacker();

	// If a client killed me (unless I was already Barnacle'd), make everyone else mad/afraid of him
	if ( pKiller && pKiller->IsPlayer() && m_NPCState != NPC_STATE_PRONE )
	{
		ProvokeFriends( pKiller );
	}

	BaseClass::Event_Killed( info );
}

void CHL1NPCTalker::FollowerUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	// Don't allow use during a scripted_sentence
	if ( GetUseTime() > gpGlobals->curtime )
		return;

	if ( m_hCine && !m_hCine->CanInterrupt() )
		return;

	if ( pCaller != NULL && pCaller->IsPlayer() )
	{
		// Pre-disaster followers can't be used
		if ( HasSpawnFlags( SF_NPC_PREDISASTER ) )
		{
			SetSpeechTarget( pCaller );
			DeclineFollowing();
			return;
		}

		// I'm about to follow, so only one other may keep following
		if ( !GetFollowTarget() && IsInterruptable() )
		{
			StopExtraFollowers( pCaller, 1 );
		}
	}

	BaseClass::FollowerUse( pActivator, pCaller, useType, value );
}

int CHL1NPCTalker::TranslateSchedule( int scheduleType )
{
	return BaseClass::TranslateSchedule( scheduleType );
}

float CHL1NPCTalker::PickLookTarget( bool bExcludePlayers, float minTime, float maxTime )
{
	return RandomFloat( 5.0f, 10.0f );
}

void CHL1NPCTalker::IdleHeadTurn( CBaseEntity *pTarget, float flDuration, float flImportance )
{
	// Must be able to turn our head
	if ( !( CapabilitiesGet() & bits_CAP_TURN_HEAD ) )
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

void CHL1NPCTalker::SetHeadDirection( const Vector &vTargetPos, float flInterval )
{
}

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

bool CHL1NPCTalker::OnObstructingDoor( AILocalMoveGoal_t *pMoveGoal, CBaseDoor *pDoor, float distClear, AIMoveResult_t *pResult )
{
	// If we can't get through the door, try and open it
	if ( BaseClass::OnObstructingDoor( pMoveGoal, pDoor, distClear, pResult ) )
	{
		if ( IsMoveBlocked( *pResult ) && pMoveGoal->directTrace.vHitNormal != vec3_origin )
		{
			// Can't do anything if the door's locked
			if ( !pDoor->m_bLocked && !pDoor->HasSpawnFlags( SF_DOOR_NONPCS ) )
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
	// Already dead (by animation event maybe?)
	// Is it safe to set it to SCHED_NONE?
	if ( m_lifeState == LIFE_DEAD )
		return SCHED_NONE;

	CleanupOnDeath();
	return SCHED_DIE;
}

AI_BEGIN_CUSTOM_NPC( monster_hl1talker, CHL1NPCTalker )

	DECLARE_TASK( TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS )

	//=========================================================
	// > SCHED_HL1TALKER_MOVE_AWAY_FOLLOW
	//=========================================================
	DEFINE_SCHEDULE
	(
		SCHED_HL1TALKER_FOLLOW_MOVE_AWAY,

		"	Tasks"
		"		 TASK_SET_FAIL_SCHEDULE					SCHEDULE:SCHED_TARGET_FACE"
		"		 TASK_STORE_LASTPOSITION				0"
		"		 TASK_MOVE_AWAY_PATH					100"
		"		 TASK_HL1TALKER_FOLLOW_WALK_PATH_FOR_UNITS	100"
		"		 TASK_STOP_MOVING						0"
		"		 TASK_FACE_PLAYER						0"
		"		 TASK_SET_ACTIVITY						ACT_IDLE"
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
		"		TASK_SET_ACTIVITY			ACTIVITY:ACT_IDLE"	// Stop and talk
		"		TASK_FACE_PLAYER			0"
		""
		"	Interrupts"
		"		COND_NEW_ENEMY"
		"		COND_LIGHT_DAMAGE"
		"		COND_HEAVY_DAMAGE"
		"		COND_HEAR_DANGER"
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
