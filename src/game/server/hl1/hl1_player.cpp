//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "ilagcompensationmanager.h"
#include "hl1_gamerules.h"
#include "hl1mp_gamerules.h"
#include "hl1_player.h"
#include "trains.h"
#include "in_buttons.h"
#include "info_camera_link.h"
#include "ai_interactions.h"
#include "vphysics/player_controller.h"
#include "vphysics/constraints.h"
#include "predicted_viewmodel.h"
#include "bone_setup.h"
#include "hl1_player_shared.h"
#include "physics_saverestore.h"
#include "gamestats.h"

#define DMG_FREEZE		DMG_VEHICLE
#define DMG_SLOWFREEZE	DMG_DISSOLVE

// TIME BASED DAMAGE AMOUNT
// tweak these values based on gameplay feedback:
#define PARALYZE_DURATION	2		// number of 2 second intervals to take damage
#define PARALYZE_DAMAGE		1.0		// damage to take each 2 second interval

#define NERVEGAS_DURATION	2
#define NERVEGAS_DAMAGE		5.0

#define POISON_DURATION		5
#define POISON_DAMAGE		2.0

#define RADIATION_DURATION	2
#define RADIATION_DAMAGE	1.0

#define ACID_DURATION		2
#define ACID_DAMAGE			5.0

#define SLOWBURN_DURATION	2
#define SLOWBURN_DAMAGE		1.0

#define SLOWFREEZE_DURATION	2
#define SLOWFREEZE_DAMAGE	1.0

#define	FLASH_DRAIN_TIME	 1.2 //100 units/3 minutes
#define	FLASH_CHARGE_TIME	 0.2 // 100 units/20 seconds  (seconds per unit)

ConVar player_showpredictedposition( "player_showpredictedposition", "0" );
ConVar player_showpredictedposition_timestep( "player_showpredictedposition_timestep", "1.0" );

ConVar sv_hl1_allowpickup( "sv_hl1_allowpickup", "0" );

LINK_ENTITY_TO_CLASS( player, CHL1_Player );
PRECACHE_REGISTER( player );

BEGIN_DATADESC( CHL1_Player )
	DEFINE_FIELD( m_nControlClass, FIELD_INTEGER ),
	DEFINE_AUTO_ARRAY( m_vecMissPositions, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( m_nNumMissPositions, FIELD_INTEGER ),

	DEFINE_FIELD( m_flIdleTime, FIELD_TIME ),
	DEFINE_FIELD( m_flMoveTime, FIELD_TIME ),
	DEFINE_FIELD( m_flLastDamageTime, FIELD_TIME ),
	DEFINE_FIELD( m_flTargetFindTime, FIELD_TIME ),
	DEFINE_FIELD( m_bHasLongJump, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_nFlashBattery, FIELD_INTEGER ),
	DEFINE_FIELD( m_flFlashLightTime, FIELD_TIME ),

	DEFINE_PHYSPTR( m_pPullConstraint ),
	DEFINE_FIELD( m_hPullObject, FIELD_EHANDLE ),
	DEFINE_FIELD( m_bIsPullingObject, FIELD_BOOLEAN ),

END_DATADESC()

// only sent to the player themselves
BEGIN_SEND_TABLE_NOBASE( CHL1_Player, DT_HL1LocalPlayerExclusive )
	SendPropInt( SENDINFO( m_bHasLongJump ), 1, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nFlashBattery ), 8, SPROP_UNSIGNED ),
	SendPropBool( SENDINFO( m_bIsPullingObject ) ),
END_SEND_TABLE()

IMPLEMENT_SERVERCLASS_ST( CHL1_Player, DT_HL1Player )
	SendPropDataTable( "hl1localdata", 0, &REFERENCE_SEND_TABLE( DT_HL1LocalPlayerExclusive ), SendProxy_SendLocalDataTable ),
	// animated on the client
	SendPropExclude( "DT_BaseAnimating", "m_nSequence" ),
	SendPropExclude( "DT_BaseAnimating", "m_flPlaybackRate" ),
	SendPropExclude( "DT_BaseAnimating", "m_flPoseParameter" ),
	SendPropExclude( "DT_BaseAnimating", "m_flEncodedController" ),
	SendPropExclude( "DT_ServerAnimationData", "m_flCycle" ),
	SendPropExclude( "DT_AnimTimeMustBeFirst", "m_flAnimTime" ),

	SendPropInt( SENDINFO( m_nDeathSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nAnimRestart ), 3, SPROP_UNSIGNED ),

	// each machine builds its own animation layers
	SendPropExclude( "DT_BaseAnimatingOverlay", "overlay_vars" ),
	SendPropAngle( SENDINFO_VECTORELEM( m_angAnimEyeAngles, 0 ), 11, SPROP_CHANGES_OFTEN ),
	SendPropAngle( SENDINFO_VECTORELEM( m_angAnimEyeAngles, 1 ), 11, SPROP_CHANGES_OFTEN ),
	SendPropInt( SENDINFO( m_nFireEvents ), 3, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nReloadEvents ), 3, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nJumpEvents ), 3, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nLongJumpEvents ), 3, SPROP_UNSIGNED ),
	SendPropBool( SENDINFO( m_bAnimSwimming ) )
END_SEND_TABLE()

CHL1_Player::CHL1_Player()
{
	UseClientSideAnimation();
	m_pAnimState = NULL;
	m_nDeathSequence = 0;
	m_flAnimTorsoYaw = 0.0f;
	m_angAnimEyeAngles.Init();
	m_nNumMissPositions	= 0;
	m_SbarString0[0] = 0;
	m_SbarString1[0] = 0;
	memset( m_izSBarState, 0, sizeof( m_izSBarState ) );
	m_flStatusBarDisappearDelay = 0;
	m_flNextSBarUpdateTime = 0;
	m_flNextTeamChangeTime = 0;
	m_flNextModelChangeTime = 0;
}

void CHL1_Player::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Player.FlashlightOn" );
	PrecacheScriptSound( "Player.FlashlightOff" );
	PrecacheScriptSound( "Player.UseTrain" );
}

void CHL1_Player::PreThink( void )
{
	if ( player_showpredictedposition.GetBool() )
	{
		Vector	predPos;

		UTIL_PredictedPosition( this, player_showpredictedposition_timestep.GetFloat(), &predPos );

		NDebugOverlay::Box( predPos, NAI_Hull::Mins( GetHullType() ), NAI_Hull::Maxs( GetHullType() ), 0, 255, 0, 0, 0.01f );
		NDebugOverlay::Line( GetAbsOrigin(), predPos, 0, 255, 0, 0, 0.01f );
	}

	UpdatePullingObject();

	g_pGameRules->PlayerThink( this );

	if ( g_fGameOver || IsPlayerLockedInPlace() )
		return;         // intermission or finale

	ItemPreFrame( );
	WaterMove();

	if ( g_pGameRules && g_pGameRules->FAllowFlashlight() )
		m_Local.m_iHideHUD &= ~HIDEHUD_FLASHLIGHT;
	else
		m_Local.m_iHideHUD |= HIDEHUD_FLASHLIGHT;

	// checks if new client data (for HUD and view control) needs to be sent to the client
	UpdateClientData();

	CheckTimeBasedDamage();

	CheckSuitUpdate();

	if ( m_lifeState >= LIFE_DYING )
	{
		PlayerDeathThink();
		return;
	}

	// So the correct flags get sent to client asap.
	//
	if ( m_afPhysicsFlags & PFLAG_DIROVERRIDE )
		AddFlag( FL_ONTRAIN );
	else
		RemoveFlag( FL_ONTRAIN );

	// Train speed control
	if ( m_afPhysicsFlags & PFLAG_DIROVERRIDE )
	{
		CBaseEntity *pTrain = GetGroundEntity();
		float vel;

		if ( pTrain )
		{
			if ( !(pTrain->ObjectCaps() & FCAP_DIRECTIONAL_USE) )
				pTrain = NULL;
		}

		if ( !pTrain )
		{
			if ( GetActiveWeapon() && (GetActiveWeapon()->ObjectCaps() & FCAP_DIRECTIONAL_USE) )
			{
				m_iTrain = TRAIN_ACTIVE | TRAIN_NEW;

				if ( m_nButtons & IN_FORWARD )
				{
					m_iTrain |= TRAIN_FAST;
				}
				else if ( m_nButtons & IN_BACK )
				{
					m_iTrain |= TRAIN_BACK;
				}
				else
				{
					m_iTrain |= TRAIN_NEUTRAL;
				}
				return;
			}
			else
			{
				trace_t trainTrace;
				// Maybe this is on the other side of a level transition
				UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() + Vector( 0,0,-38 ),
					MASK_PLAYERSOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &trainTrace );

				if ( trainTrace.fraction != 1.0 && trainTrace.m_pEnt )
					pTrain = trainTrace.m_pEnt;

				if ( !pTrain || !(pTrain->ObjectCaps() & FCAP_DIRECTIONAL_USE) || !pTrain->OnControls( this ) )
				{
					m_afPhysicsFlags &= ~PFLAG_DIROVERRIDE;
					m_iTrain = TRAIN_NEW|TRAIN_OFF;
					return;
				}
			}
		}
		else if ( !( GetFlags() & FL_ONGROUND ) || pTrain->HasSpawnFlags( SF_TRACKTRAIN_NOCONTROL ) || (m_nButtons & (IN_MOVELEFT|IN_MOVERIGHT) ) )
		{
			// Turn off the train if you jump, strafe, or the train controls go dead
			m_afPhysicsFlags &= ~PFLAG_DIROVERRIDE;
			m_iTrain = TRAIN_NEW|TRAIN_OFF;
			return;
		}

		SetAbsVelocity( vec3_origin );
		vel = 0;
		if ( m_afButtonPressed & IN_FORWARD )
		{
			vel = 1;
			pTrain->Use( this, this, USE_SET, (float)vel );
		}
		else if ( m_afButtonPressed & IN_BACK )
		{
			vel = -1;
			pTrain->Use( this, this, USE_SET, (float)vel );
		}
		else if ( m_afButtonPressed & IN_JUMP )
		{
			m_afPhysicsFlags &= ~PFLAG_DIROVERRIDE;
			m_iTrain = TRAIN_NEW|TRAIN_OFF;
		}

		if ( vel )
		{
			m_iTrain = TrainSpeed( pTrain->m_flSpeed, ((CFuncTrackTrain*)pTrain)->GetMaxSpeed() );
			m_iTrain |= TRAIN_ACTIVE|TRAIN_NEW;
		}
	}
	else if ( m_iTrain & TRAIN_ACTIVE )
	{
		m_iTrain = TRAIN_NEW; // turn off train
	}

	if ( m_nButtons & IN_JUMP )
	{
		// If on a ladder, jump off the ladder
		// else Jump
		if( IsPullingObject() )
		{
			StopPullingObject();
		}

		Jump();
	}

	// If trying to duck, already ducked, or in the process of ducking
	if ( (m_nButtons & IN_DUCK) || (GetFlags() & FL_DUCKING) || (m_afPhysicsFlags & PFLAG_DUCKING) )
		Duck();

	//
	// If we're not on the ground, we're falling. Update our falling velocity.
	//
	if ( !( GetFlags() & FL_ONGROUND ) )
	{
		m_Local.m_flFallVelocity = -GetAbsVelocity().z;
	}

	if ( m_afPhysicsFlags & PFLAG_ONBARNACLE )
	{
		SetAbsVelocity( vec3_origin );
	}

	//Find targets for NPC to shoot if they decide to miss us
	FindMissTargets();
}

Class_T  CHL1_Player::Classify ( void )
{
	// If player controlling another entity?  If so, return this class
	if ( m_nControlClass != CLASS_NONE )
	{
		return m_nControlClass;
	}
	else
	{
		return CLASS_PLAYER;
	}
}

//			 handle specific interactions between different types of characters
//			 (For example the barnacle grabbing an NPC)
// Input  :  Constant for the type of interaction
// Output :	 true  - if sub-class has a response for the interaction
//			 false - if sub-class has no response
bool CHL1_Player::HandleInteraction( int interactionType, void *data, CBaseCombatCharacter* sourceEnt )
{
	if ( interactionType == g_interactionBarnacleVictimDangle )
	{
		TakeDamage ( CTakeDamageInfo( sourceEnt, sourceEnt, m_iHealth + ArmorValue(), DMG_SLASH | DMG_ALWAYSGIB ) );
		return true;
	}

	if ( interactionType ==	g_interactionBarnacleVictimReleased )
	{
		m_afPhysicsFlags &= ~PFLAG_ONBARNACLE;
		SetMoveType( MOVETYPE_WALK );
		return true;
	}
	else if ( interactionType ==	g_interactionBarnacleVictimGrab )
	{
		m_afPhysicsFlags |= PFLAG_ONBARNACLE;
		ClearUseEntity();
		return true;
	}
	return false;
}

void CHL1_Player::PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	// Handle FL_FROZEN.
	if ( m_afPhysicsFlags & PFLAG_ONBARNACLE )
	{
		ucmd->forwardmove = 0;
		ucmd->sidemove = 0;
		ucmd->upmove = 0;
	}

	//Update our movement information
	if ( ( ucmd->forwardmove != 0 ) || ( ucmd->sidemove != 0 ) || ( ucmd->upmove != 0 ) )
	{
		m_flIdleTime -= TICK_INTERVAL * 2.0f;

		if ( m_flIdleTime < 0.0f )
		{
			m_flIdleTime = 0.0f;
		}

		m_flMoveTime += TICK_INTERVAL;

		if ( m_flMoveTime > 4.0f )
		{
			m_flMoveTime = 4.0f;
		}
	}
	else
	{
		m_flIdleTime += TICK_INTERVAL;

		if ( m_flIdleTime > 4.0f )
		{
			m_flIdleTime = 4.0f;
		}

		m_flMoveTime -= TICK_INTERVAL * 2.0f;

		if ( m_flMoveTime < 0.0f )
		{
			m_flMoveTime = 0.0f;
		}
	}

	BaseClass::PlayerRunCommand( ucmd, moveHelper );
}

CBaseEntity	*CHL1_Player::GiveNamedItem( const char *pszName, int iSubType )
{
	// If I already own this type don't create one
	if ( Weapon_OwnsThisType( pszName, iSubType ) )
		return NULL;

	EHANDLE pent;

	pent = CreateEntityByName( pszName );
	if ( pent == NULL )
	{
		Msg( "NULL Ent in GiveNamedItem!\n" );
		return NULL;
	}

	pent->SetLocalOrigin( GetLocalOrigin() );
	pent->AddSpawnFlags( SF_NORESPAWN );

	if ( iSubType )
	{
		CBaseCombatWeapon *pWeapon = pent->MyCombatWeaponPointer();
		if ( pWeapon )
		{
			pWeapon->SetSubType( iSubType );
		}
	}

	DispatchSpawn( pent );

	if ( pent != NULL && !(pent->IsMarkedForDeletion()) )
	{
		pent->Touch( this );
	}

	return pent;
}

void CHL1_Player::StartPullingObject( CBaseEntity *pObject )
{
	if ( pObject->VPhysicsGetObject() == NULL || VPhysicsGetObject() == NULL )
	{
		 return;
	}

	if( !(GetFlags()&FL_ONGROUND) )
	{
		return;
	}

	if( GetGroundEntity() == pObject )
	{
		return;
	}

	constraint_ballsocketparams_t ballsocket;
	ballsocket.Defaults();
	ballsocket.constraint.Defaults();
	ballsocket.constraint.forceLimit = lbs2kg( 1000 );
	ballsocket.constraint.torqueLimit = lbs2kg( 1000 );
	ballsocket.InitWithCurrentObjectState( VPhysicsGetObject(), pObject->VPhysicsGetObject(), WorldSpaceCenter() );
	m_pPullConstraint = physenv->CreateBallsocketConstraint( VPhysicsGetObject(), pObject->VPhysicsGetObject(), NULL, ballsocket );

	m_hPullObject.Set( pObject );
	m_bIsPullingObject = true;
}

void CHL1_Player::StopPullingObject()
{
	if( m_pPullConstraint )
	{
		physenv->DestroyConstraint( m_pPullConstraint );
	}

	m_hPullObject.Set( NULL );
	m_pPullConstraint = NULL;
	m_bIsPullingObject = false;
}

void CHL1_Player::UpdatePullingObject()
{
	if( !IsPullingObject() )
		return;

	CBaseEntity *pObject= m_hPullObject.Get();

	if( !pObject || !pObject->VPhysicsGetObject() )
	{
		// Object broke or otherwise vanished.
		StopPullingObject();
		return;
	}

	if( m_afButtonReleased & IN_USE )
	{
		// Player released +USE
		StopPullingObject();
		return;
	}

	float flMaxDistSqr = Square( PLAYER_USE_RADIUS + 1.0f );

	Vector objectPos;
	QAngle angle;

	pObject->VPhysicsGetObject()->GetPosition( &objectPos, &angle );

	if( !FInViewCone( objectPos ) )
	{
		// Player turned away.
		StopPullingObject();
	}
	else if( objectPos.DistToSqr( WorldSpaceCenter() ) > flMaxDistSqr )
	{
		// Object got caught up on something and left behind
		StopPullingObject();
	}
}

void CHL1_Player::Spawn( void )
{
	const char *pszModel = "models/player.mdl";
	if ( g_pGameRules->IsMultiplayer() )
	{
		CHL1MultiplayRules *pRules = dynamic_cast<CHL1MultiplayRules*>( g_pGameRules );
		if ( pRules )
			pszModel = pRules->SetupPlayerModel( this );
	}
	SetModel( pszModel );

	BaseClass::Spawn();

	// SetAnimation() takes a repeat of the last death to be one already playing
	SetActivity( ACT_IDLE );

	//
	// Our player movement speed is set once here. This will override the cl_xxxx
	// cvars unless they are set to be lower than this.
	//
	SetMaxSpeed( 1000 );

	SetDefaultFOV( 0 );

	m_nFlashBattery = 99;
	m_flFlashLightTime = 1;

	m_flFieldOfView	= 0.5;

	StopPullingObject();

	m_Local.m_iHideHUD = 0;
}

void CHL1_Player::SetAnimation( PLAYER_ANIM playerAnim )
{
	if ( playerAnim == PLAYER_DIE )
	{
		const Activity deathActivity = GetDeathActivity();
		if ( GetActivity() == deathActivity )
			return;

		SetActivity( deathActivity );

		int iSequence = SelectWeightedSequence( deathActivity );
		if ( iSequence < 0 )
		{
			iSequence = Max( LookupSequence( "die_forwards" ), 0 );
		}

		if ( GetSequence() != iSequence )
		{
			ResetSequence( iSequence );
			SetCycle( 0 );
			m_nDeathSequence = iSequence;
			m_nAnimRestart = ( m_nAnimRestart + 1 ) & 7;
		}
		return;
	}

	if ( !IsAlive() || !GetModelPtr() )
		return;

	PlayerAnimEvent_t event;
	switch ( playerAnim )
	{
	case PLAYER_ATTACK1:
		event = PLAYERANIMEVENT_FIRE_GUN;
		m_nFireEvents = ( m_nFireEvents + 1 ) & 7;
		break;
	case PLAYER_RELOAD:
		event = PLAYERANIMEVENT_RELOAD;
		m_nReloadEvents = ( m_nReloadEvents + 1 ) & 7;
		break;
	case PLAYER_JUMP:
		// as in Half-Life, jumping with duck held shows no jump
		if ( m_nButtons & IN_DUCK )
			return;
		event = PLAYERANIMEVENT_JUMP;
		m_nJumpEvents = ( m_nJumpEvents + 1 ) & 7;
		break;
	case PLAYER_SUPERJUMP:
		event = PLAYERANIMEVENT_LONG_JUMP;
		m_nLongJumpEvents = ( m_nLongJumpEvents + 1 ) & 7;
		break;
	default:
		return;		// standing and walking follow from how the player is moving
	}

	if ( !m_pAnimState )
		m_pAnimState = CreatePlayerAnimState( this );
	m_pAnimState->DoAnimationEvent( event );
}

void CHL1_Player::PostThink( void )
{
	BaseClass::PostThink();

	if ( !GetModelPtr() )
		return;

	if ( !m_pAnimState )
		m_pAnimState = CreatePlayerAnimState( this );

	m_bAnimSwimming = GetWaterLevel() > 1;
	m_angAnimEyeAngles = EyeAngles();
	m_pAnimState->Update( EyeAngles()[YAW], EyeAngles()[PITCH] );
}

// the same skeleton the client draws, so that shots land where they appear to
void CHL1_Player::GetSkeleton( CStudioHdr *pStudioHdr, Vector pos[], Quaternion q[], int boneMask )
{
	BaseClass::GetSkeleton( pStudioHdr, pos, q, boneMask );

	if ( pStudioHdr && IsAlive() && pStudioHdr->numbonecontrollers() == 0 )
	{
		// the movement animation on its own, for the legs
		static Vector vecLegPos[MAXSTUDIOBONES];
		static QuaternionAligned angLegRot[MAXSTUDIOBONES];

		IBoneSetup boneSetup( pStudioHdr, boneMask, GetPoseParameterArray() );
		boneSetup.InitPose( vecLegPos, angLegRot );
		boneSetup.AccumulatePose( vecLegPos, angLegRot, GetSequence(), GetCycle(), 1.0f, gpGlobals->curtime, NULL );

		HL1_PoseLegs( pStudioHdr, pos, q, vecLegPos, angLegRot, m_flAnimTorsoYaw );
	}
}

extern void HL1_DeactivateSatchels( CBasePlayer *pOwner );	// hl1_weapon_satchel.cpp

void CHL1_Player::Event_Killed( const CTakeDamageInfo &info )
{
	StopPullingObject();

	if ( g_pGameRules->IsMultiplayer() )
	{
		HL1_DeactivateSatchels( this );
	}

	BaseClass::Event_Killed( info );
}

void CHL1_Player::CheckTimeBasedDamage( void )
{
	byte bDuration = 0;

	// If we don't have any time based damage return.
	if ( !g_pGameRules->Damage_IsTimeBased( m_bitsDamageType ) )
		return;

	// only check for time based damage approx. every 2 seconds
	if ( abs( gpGlobals->curtime - m_tbdPrev ) < 2.0 )
		return;

	m_tbdPrev = gpGlobals->curtime;

	for ( int i = 0; i < CDMG_TIMEBASED; i++ )
	{
		// Make sure the damage type is really time-based.
		// This is kind of hacky but necessary until we setup DamageType as an enum.
		int iDamage = ( DMG_PARALYZE << i );
		if ( !g_pGameRules->Damage_IsTimeBased( iDamage ) )
			continue;

		// make sure bit is set for damage type
		if ( m_bitsDamageType & iDamage )
		{
			switch ( i )
			{
			case itbd_Paralyze:
				// UNDONE - flag movement as half-speed
				bDuration = PARALYZE_DURATION;
				break;
			case itbd_NerveGas:
				bDuration = NERVEGAS_DURATION;
				break;
			case itbd_PoisonRecover:
				OnTakeDamage( CTakeDamageInfo( this, this, POISON_DAMAGE, DMG_GENERIC ) );
				bDuration = POISON_DURATION;
				break;
			case itbd_Radiation:
				bDuration = RADIATION_DURATION;
				break;
			case itbd_DrownRecover:
				// NOTE: this hack is actually used to RESTORE health
				// after the player has been drowning and finally takes a breath
				if ( m_idrowndmg > m_idrownrestored )
				{
					int idif = Min( m_idrowndmg - m_idrownrestored, 10 );

					TakeHealth( idif, DMG_GENERIC );
					m_idrownrestored += idif;
				}
				bDuration = 4;	// get up to 5*10 = 50 points back
				break;

			case itbd_Acid:
				bDuration = ACID_DURATION;
				break;
			case itbd_SlowBurn:
				bDuration = SLOWBURN_DURATION;
				break;
			case itbd_SlowFreeze:
				bDuration = SLOWFREEZE_DURATION;
				break;
			default:
				bDuration = 0;
			}

			if ( m_rgbTimeBasedDamage[i] )
			{
				// decrement damage duration, detect when done.
				if ( !m_rgbTimeBasedDamage[i] || --m_rgbTimeBasedDamage[i] == 0 )
				{
					m_rgbTimeBasedDamage[i] = 0;
					// if we're done, clear damage bits
					m_bitsDamageType &= ~(DMG_PARALYZE << i);
				}
			}
			else
				// first time taking this damage type - init damage duration
				m_rgbTimeBasedDamage[i] = bDuration;
		}
	}
}

class CPhysicsPlayerCallback : public IPhysicsPlayerControllerEvent
{
public:
	int ShouldMoveTo( IPhysicsObject *pObject, const Vector &position )
	{
		CHL1_Player *pPlayer = (CHL1_Player *)pObject->GetGameData();
		if ( pPlayer )
		{
			if ( pPlayer->TouchedPhysics() )
			{
				return 0;
			}
		}
		return 1;
	}
};

static CPhysicsPlayerCallback playerCallback;

void CHL1_Player::InitVCollision( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity )
{
	BaseClass::InitVCollision( vecAbsOrigin, vecAbsVelocity );

	// Setup the HL2 specific callback.
	GetPhysicsController()->SetEventHandler( &playerCallback );
}

CHL1_Player::~CHL1_Player( void )
{
	if ( m_pAnimState )
		m_pAnimState->Release();

}

extern int gEvilImpulse101;
void CHL1_Player::CheatImpulseCommands( int iImpulse )
{
	if ( !sv_cheats->GetBool() )
	{
		return;
	}

	switch( iImpulse )
	{
	case 101:
		gEvilImpulse101 = true;

		GiveNamedItem( "item_suit" );
		GiveNamedItem( "item_battery" );
		GiveNamedItem( "weapon_crowbar" );
		GiveNamedItem( "weapon_glock" );
		GiveNamedItem( "ammo_9mmclip" );
		GiveNamedItem( "weapon_shotgun" );
		GiveNamedItem( "ammo_buckshot" );
		GiveNamedItem( "weapon_mp5" );
		GiveNamedItem( "ammo_9mmar" );
		GiveNamedItem( "ammo_argrenades" );
		GiveNamedItem( "weapon_handgrenade" );
		GiveNamedItem( "weapon_tripmine" );
		GiveNamedItem( "weapon_357" );
		GiveNamedItem( "ammo_357" );
		GiveNamedItem( "weapon_crossbow" );
		GiveNamedItem( "ammo_crossbow" );
		GiveNamedItem( "weapon_egon" );
		GiveNamedItem( "weapon_gauss" );
		GiveNamedItem( "ammo_gaussclip" );
		GiveNamedItem( "weapon_rpg" );
		GiveNamedItem( "ammo_rpgclip" );
		GiveNamedItem( "weapon_satchel" );
		GiveNamedItem( "weapon_snark" );
		GiveNamedItem( "weapon_hornetgun" );

		gEvilImpulse101 = false;
		break;

	case 0:
	default:
		BaseClass::CheatImpulseCommands( iImpulse );
	}
}

void CHL1_Player::SetupVisibility( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize )
{
	int area = pViewEntity ? pViewEntity->NetworkProp()->AreaNum() : NetworkProp()->AreaNum();
	BaseClass::SetupVisibility( pViewEntity, pvs, pvssize );
	PointCameraSetupVisibility( this, area, pvs, pvssize );
}

#define ARMOR_RATIO	 0.2	// Armor takes 80% of the damage
#define ARMOR_BONUS  0.5	// Each Point of Armor is worth 1/x points of health

int	CHL1_Player::OnTakeDamage( const CTakeDamageInfo &inputInfo )
{
	// have suit diagnose the problem - ie: report damage type
	int bitsDamage = inputInfo.GetDamageType();
	int ffound = true;
	int fmajor;
	int fcritical;
	int fTookDamage;
	int ftrivial;
	float flRatio;
	float flBonus;
	float flHealthPrev = m_iHealth;

	CTakeDamageInfo info = inputInfo;

	if ( info.GetDamage() > 0.0f )
	{
		m_flLastDamageTime = gpGlobals->curtime;
	}

	flBonus = ARMOR_BONUS;
	flRatio = ARMOR_RATIO;

	if ( ( info.GetDamageType() & DMG_BLAST ) && g_pGameRules->IsMultiplayer() )
	{
		// blasts damage armor more.
		flBonus *= 2;
	}

	// Already dead
	if ( !IsAlive() )
		return 0;

	if ( !g_pGameRules->FPlayerCanTakeDamage( this, info.GetAttacker(), info ) )
	{
		// Refuse the damage
		return 0;
	}

	// keep track of amount of damage last sustained
	m_lastDamageAmount = info.GetDamage();

	// Armor.
	if ( ArmorValue() &&
		!(info.GetDamageType() & (DMG_FALL | DMG_DROWN | DMG_POISON)) &&	// armor doesn't protect against fall or drown damage!
		!(GetFlags() & FL_GODMODE) )
	{
		float flNew = info.GetDamage() * flRatio;

		float flArmor;

		flArmor = (info.GetDamage() - flNew) * flBonus;

		// Does this use more armor than we have?
		if ( flArmor > ArmorValue() )
		{
			flArmor = ArmorValue();
			flArmor *= (1/flBonus);
			flNew = info.GetDamage() - flArmor;
			SetArmorValue( 0 );
		}
		else
			SetArmorValue( ArmorValue() - flArmor );

		info.SetDamage( flNew );
	}

	// this cast to INT is critical!!! If a player ends up with 0.5 health, the engine will get that
	// as an int (zero) and think the player is dead! (this will incite a clientside screentilt, etc)
	info.SetDamage( (int)info.GetDamage() );
	fTookDamage = CBaseCombatCharacter::OnTakeDamage( info );	// Bypass CBasePlayer's

	if ( fTookDamage )
	{
		// add to the damage total for clients, which will be sent as a single
		// message at the end of the frame
		// todo: remove after combining shotgun blasts?
		if ( info.GetInflictor() && info.GetInflictor()->edict() )
			m_DmgOrigin = info.GetInflictor()->GetAbsOrigin();

		m_DmgTake += (int)info.GetDamage();
	}

	// Reset damage time countdown for each type of time based damage player just sustained
	for ( int i = 0; i < CDMG_TIMEBASED; i++ )
	{
		// Make sure the damage type is really time-based.
		// This is kind of hacky but necessary until we setup DamageType as an enum.
		int iDamage = ( DMG_PARALYZE << i );
		if ( ( info.GetDamageType() & iDamage ) && g_pGameRules->Damage_IsTimeBased( iDamage ) )
		{
			m_rgbTimeBasedDamage[i] = 0;
		}
	}

	// Display any effect associated with this damage type
	DamageEffect( info.GetDamage(),bitsDamage );

	// how bad is it, doc?
	ftrivial = (m_iHealth > 75 || m_lastDamageAmount < 5);
	fmajor = (m_lastDamageAmount > 25);
	fcritical = (m_iHealth < 30);

	// handle all bits set in this damage message,
	// let the suit give player the diagnosis

	// UNDONE: add sounds for types of damage sustained (ie: burn, shock, slash )

	// UNDONE: still need to record damage and heal messages for the following types

		// DMG_BURN
		// DMG_FREEZE
		// DMG_BLAST
		// DMG_SHOCK

	m_bitsDamageType |= bitsDamage; // Save this so we can report it to the client
	m_bitsHUDDamage = -1;  // make sure the damage bits get resent

	bool bTimeBasedDamage = g_pGameRules->Damage_IsTimeBased( bitsDamage );
	while ( fTookDamage && (!ftrivial || bTimeBasedDamage) && ffound && bitsDamage )
	{
		ffound = false;

		if ( bitsDamage & DMG_CLUB )
		{
			if ( fmajor )
				SetSuitUpdate( "!HEV_DMG4", false, SUIT_NEXT_IN_30SEC );	// minor fracture
			bitsDamage &= ~DMG_CLUB;
			ffound = true;
		}
		if ( bitsDamage & (DMG_FALL | DMG_CRUSH) )
		{
			if ( fmajor )
				SetSuitUpdate( "!HEV_DMG5", false, SUIT_NEXT_IN_30SEC );	// major fracture
			else
				SetSuitUpdate( "!HEV_DMG4", false, SUIT_NEXT_IN_30SEC );	// minor fracture

			bitsDamage &= ~(DMG_FALL | DMG_CRUSH);
			ffound = true;
		}

		if ( bitsDamage & DMG_BULLET )
		{
			if ( m_lastDamageAmount > 5 )
				SetSuitUpdate( "!HEV_DMG6", false, SUIT_NEXT_IN_30SEC );	// blood loss detected

			bitsDamage &= ~DMG_BULLET;
			ffound = true;
		}

		if ( bitsDamage & DMG_SLASH )
		{
			if ( fmajor )
				SetSuitUpdate( "!HEV_DMG1", false, SUIT_NEXT_IN_30SEC );	// major laceration
			else
				SetSuitUpdate( "!HEV_DMG0", false, SUIT_NEXT_IN_30SEC );	// minor laceration

			bitsDamage &= ~DMG_SLASH;
			ffound = true;
		}

		if ( bitsDamage & DMG_SONIC )
		{
			if ( fmajor )
				SetSuitUpdate( "!HEV_DMG2", false, SUIT_NEXT_IN_1MIN );	// internal bleeding
			bitsDamage &= ~DMG_SONIC;
			ffound = true;
		}

		if ( bitsDamage & (DMG_POISON | DMG_PARALYZE) )
		{
			if ( bitsDamage & DMG_POISON )
			{
				m_nPoisonDmg += info.GetDamage();
				m_tbdPrev = gpGlobals->curtime;
				m_rgbTimeBasedDamage[itbd_PoisonRecover] = 0;
			}

			SetSuitUpdate( "!HEV_DMG3", false, SUIT_NEXT_IN_1MIN );	// blood toxins detected
			bitsDamage &= ~( DMG_POISON | DMG_PARALYZE );
			ffound = true;
		}

		if ( bitsDamage & DMG_ACID )
		{
			SetSuitUpdate( "!HEV_DET1", false, SUIT_NEXT_IN_1MIN );	// hazardous chemicals detected
			bitsDamage &= ~DMG_ACID;
			ffound = true;
		}

		if ( bitsDamage & DMG_NERVEGAS )
		{
			SetSuitUpdate( "!HEV_DET0", false, SUIT_NEXT_IN_1MIN );	// biohazard detected
			bitsDamage &= ~DMG_NERVEGAS;
			ffound = true;
		}

		if ( bitsDamage & DMG_RADIATION )
		{
			SetSuitUpdate( "!HEV_DET2", false, SUIT_NEXT_IN_1MIN );	// radiation detected
			bitsDamage &= ~DMG_RADIATION;
			ffound = true;
		}
		if ( bitsDamage & DMG_SHOCK )
		{
			bitsDamage &= ~DMG_SHOCK;
			ffound = true;
		}
	}

	m_Local.m_vecPunchAngle.SetX( -2 );

	if ( fTookDamage && !ftrivial && fmajor && flHealthPrev >= 75 )
	{
		// first time we take major damage...
		// turn automedic on if not on
		SetSuitUpdate( "!HEV_MED1", false, SUIT_NEXT_IN_30MIN );	// automedic on

		// give morphine shot if not given recently
		SetSuitUpdate( "!HEV_HEAL7", false, SUIT_NEXT_IN_30MIN );	// morphine shot
	}

	if ( fTookDamage && !ftrivial && fcritical && flHealthPrev < 75 )
	{

		// already took major damage, now it's critical...
		if ( m_iHealth < 6 )
			SetSuitUpdate( "!HEV_HLTH3", false, SUIT_NEXT_IN_10MIN );	// near death
		else if ( m_iHealth < 20 )
			SetSuitUpdate( "!HEV_HLTH2", false, SUIT_NEXT_IN_10MIN );	// health critical

		// give critical health warnings
		if ( !RandomInt( 0,3 ) && flHealthPrev < 50 )
			SetSuitUpdate( "!HEV_DMG7", false, SUIT_NEXT_IN_5MIN ); //seek medical attention
	}

	// if we're taking time based damage, warn about its continuing effects
	if ( fTookDamage && g_pGameRules->Damage_IsTimeBased( info.GetDamageType() ) && flHealthPrev < 75 )
		{
			if ( flHealthPrev < 50 )
			{
				if ( !RandomInt( 0,3 ) )
					SetSuitUpdate( "!HEV_DMG7", false, SUIT_NEXT_IN_5MIN ); //seek medical attention
			}
			else
				SetSuitUpdate( "!HEV_HLTH1", false, SUIT_NEXT_IN_10MIN );	// health dropping
		}

	// Do special explosion damage effect
	if ( bitsDamage & DMG_BLAST )
	{
		OnDamagedByExplosion( info );
	}

	gamestats->Event_PlayerDamage( this, info );

	return fTookDamage;
}

int CHL1_Player::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	int nRet;
	int nSavedHealth = m_iHealth;

	// Drown
	if( info.GetDamageType() & DMG_DROWN )
	{
		if( m_idrowndmg == m_idrownrestored )
		{
			EmitSound( "Player.DrownStart" );
		}
		else
		{
			EmitSound( "Player.DrownContinue" );
		}
	}

	nRet = BaseClass::OnTakeDamage_Alive( info );

	if ( GetFlags() & FL_GODMODE )
	{
		m_iHealth = nSavedHealth;
	}
	else if ( m_debugOverlays & OVERLAY_BUDDHA_MODE )
	{
		if ( m_iHealth <= 0 )
		{
			m_iHealth = 1;
		}
	}

	return nRet;
}

void CHL1_Player::FindMissTargets( void )
{
	if ( m_flTargetFindTime > gpGlobals->curtime )
		return;

	m_flTargetFindTime	= gpGlobals->curtime + 1.0f;
	m_nNumMissPositions = 0;

	CBaseEntity *pEnts[256];
	Vector		radius( 80, 80, 80 );

	int numEnts = UTIL_EntitiesInBox( pEnts, 256, GetAbsOrigin()-radius, GetAbsOrigin()+radius, 0 );

	for ( int i = 0; i < numEnts; i++ )
	{
		if ( pEnts[i] == NULL )
			continue;

		if ( m_nNumMissPositions >= 16 )
			return;

		//See if it's a good target candidate
		if ( FClassnameIs( pEnts[i], "prop_dynamic" ) ||
			 FClassnameIs( pEnts[i], "dynamic_prop" ) ||
			 FClassnameIs( pEnts[i], "prop_physics" ) ||
			 FClassnameIs( pEnts[i], "physics_prop" ) )
		{
			m_vecMissPositions[m_nNumMissPositions++] = pEnts[i]->WorldSpaceCenter();
			continue;
		}
	}
}

// Output : Good position to shoot at
bool CHL1_Player::GetMissPosition( Vector *position )
{
	if ( m_nNumMissPositions == 0 )
		return false;

	(*position) = m_vecMissPositions[ RandomInt( 0, m_nNumMissPositions-1 ) ];

	return true;
}

int CHL1_Player::FlashlightIsOn( void )
{
	return IsEffectActive( EF_DIMLIGHT );
}

void CHL1_Player::FlashlightTurnOn( void )
{
	if ( IsSuitEquipped() )
	{
		AddEffects( EF_DIMLIGHT );
		CPASAttenuationFilter filter( this );
		EmitSound( filter, entindex(), "Player.FlashlightOn" );

		m_flFlashLightTime = FLASH_DRAIN_TIME + gpGlobals->curtime;
	}
}

void CHL1_Player::FlashlightTurnOff( void )
{
	RemoveEffects( EF_DIMLIGHT );
	CPASAttenuationFilter filter( this );
	EmitSound( filter, entindex(), "Player.FlashlightOff" );
	m_flFlashLightTime = FLASH_CHARGE_TIME + gpGlobals->curtime;
}

void CHL1_Player::UpdateClientData( void )
{
	if ( m_DmgTake || m_DmgSave || m_bitsHUDDamage != m_bitsDamageType )
	{
		// send "damage" message
		// causes screen to flash, and pain compass to show direction of damage
		Vector damageOrigin = m_DmgOrigin;

		// only send down damage types that have hud art
		int iShowHudDamage = g_pGameRules->Damage_GetShowOnHud();
		int visibleDamageBits = m_bitsDamageType & iShowHudDamage;

		m_DmgTake = clamp( m_DmgTake, 0, 255 );
		m_DmgSave = clamp( m_DmgSave, 0, 255 );

		CSingleUserRecipientFilter user( this );
		user.MakeReliable();
		UserMessageBegin( user, "Damage" );
			WRITE_BYTE( m_DmgSave );
			WRITE_BYTE( m_DmgTake );
			WRITE_LONG( visibleDamageBits );
			WRITE_FLOAT( damageOrigin.x );	//BUG: Should be fixed point (to hud) not floats
			WRITE_FLOAT( damageOrigin.y );	//BUG: However, the HUD does _not_ implement bitfield messages (yet)
			WRITE_FLOAT( damageOrigin.z );	//BUG: We use WRITE_VEC3COORD for everything else
		MessageEnd();

		m_DmgTake = 0;
		m_DmgSave = 0;
		m_bitsHUDDamage = m_bitsDamageType;

		// Clear off non-time-based damage indicators
		int iDamage = g_pGameRules->Damage_GetTimeBased();
		m_bitsDamageType &= iDamage;
	}

	// Update Flashlight
	if ( ( m_flFlashLightTime ) && ( m_flFlashLightTime <= gpGlobals->curtime ) )
	{
		if ( FlashlightIsOn() )
		{
			if ( m_nFlashBattery )
			{
				m_flFlashLightTime = FLASH_DRAIN_TIME + gpGlobals->curtime;
				m_nFlashBattery--;

				if ( !m_nFlashBattery )
					FlashlightTurnOff();
			}
		}
		else
		{
			if ( m_nFlashBattery < 100 )
			{
				m_flFlashLightTime = FLASH_CHARGE_TIME + gpGlobals->curtime;
				m_nFlashBattery++;
			}
			else
				m_flFlashLightTime = 0;
		}
	}

	BaseClass::UpdateClientData();

	// Update status bar (original player.cpp UpdateClientData)
	if ( m_flNextSBarUpdateTime < gpGlobals->curtime )
	{
		UpdateStatusBar();
		m_flNextSBarUpdateTime = gpGlobals->curtime + 0.2f;
	}
}

void CHL1_Player::OnSave( IEntitySaveUtils *pUtils )
{
	// If I'm pulling a box, stop.
	StopPullingObject();

	BaseClass::OnSave( pUtils );
}

void CHL1_Player::CreateViewModel( int index /*=0*/ )
{
	Assert( index >= 0 && index < MAX_VIEWMODELS );

	if ( GetViewModel( index ) )
		return;

	CPredictedViewModel *vm = ( CPredictedViewModel * )CreateEntityByName( "predicted_viewmodel" );
	if ( vm )
	{
		vm->SetAbsOrigin( GetAbsOrigin() );
		vm->SetOwner( this );
		vm->SetIndex( index );
		DispatchSpawn( vm );
		vm->FollowEntity( this );
		m_hViewModel.Set( index, vm );
	}
}

void CHL1_Player::OnRestore( void )
{
	BaseClass::OnRestore();

	// saves from before it was animated on the client have this off
	UseClientSideAnimation();

	// If we are controlling a train, resend our train status
	if( !( m_iTrain & TRAIN_OFF ) )
	{
		m_iTrain |= TRAIN_NEW;
	}
}

static void MatrixOrthogonalize( matrix3x4_t &matrix, int column )
{
	Vector columns[3];
	int i;

	for ( i = 0; i < 3; i++ )
	{
		MatrixGetColumn( matrix, i, columns[i] );
	}

	int index0 = column;
	int index1 = (column+1)%3;
	int index2 = (column+2)%3;

	columns[index2] = CrossProduct( columns[index0], columns[index1] );
	columns[index1] = CrossProduct( columns[index2], columns[index0] );
	VectorNormalize( columns[index2] );
	VectorNormalize( columns[index1] );
	MatrixSetColumn( columns[index1], index1, matrix );
	MatrixSetColumn( columns[index2], index2, matrix );
}

static QAngle AlignAngles( const QAngle &angles, float cosineAlignAngle )
{
	matrix3x4_t alignMatrix;
	AngleMatrix( angles, alignMatrix );

	for ( int j = 0; j < 3; j++ )
	{
		Vector vec;
		MatrixGetColumn( alignMatrix, j, vec );
		for ( int i = 0; i < 3; i++ )
		{
			if ( fabs( vec[i] ) > cosineAlignAngle )
			{
				vec[i] = Sign( vec[i] );
				vec[(i+1)%3] = 0;
				vec[(i+2)%3] = 0;
				MatrixSetColumn( vec, j, alignMatrix );
				MatrixOrthogonalize( alignMatrix, j );
				break;
			}
		}
	}

	QAngle out;
	MatrixAngles( alignMatrix, out );
	return out;
}

static void TraceCollideAgainstBBox( const CPhysCollide *pCollide, const Vector &start, const Vector &end, const QAngle &angles, const Vector &boxOrigin, const Vector &mins, const Vector &maxs, trace_t *ptr )
{
	physcollision->TraceBox( boxOrigin, boxOrigin + (start-end), mins, maxs, pCollide, start, angles, ptr );

	if ( ptr->DidHit() )
	{
		ptr->endpos = start * (1-ptr->fraction) + end * ptr->fraction;
		ptr->startpos = start;
		ptr->plane.dist = -ptr->plane.dist;
		ptr->plane.normal *= -1;
	}
}

//---------------------------------------------

#include "props.h"
#include "vphysics/friction.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"
ConVar hl2_normspeed( "hl2_normspeed", "190" );
ConVar player_throwforce( "player_throwforce", "1000" );
ConVar physcannon_maxmass( "physcannon_maxmass", "250" );

// derive from this so we can add save/load data to it
struct game_shadowcontrol_params_t : public hlshadowcontrol_params_t
{
	DECLARE_SIMPLE_DATADESC();
};

BEGIN_SIMPLE_DATADESC( game_shadowcontrol_params_t )

	DEFINE_FIELD( targetPosition,		FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( targetRotation,		FIELD_VECTOR ),
	DEFINE_FIELD( maxAngular, FIELD_FLOAT ),
	DEFINE_FIELD( maxDampAngular, FIELD_FLOAT ),
	DEFINE_FIELD( maxSpeed, FIELD_FLOAT ),
	DEFINE_FIELD( maxDampSpeed, FIELD_FLOAT ),
	DEFINE_FIELD( dampFactor, FIELD_FLOAT ),
	DEFINE_FIELD( teleportDistance,	FIELD_FLOAT ),

END_DATADESC()

// when looking level, hold bottom of object 8 inches below eye level
#define PLAYER_HOLD_LEVEL_EYES	-8

// when looking down, hold bottom of object 0 inches from feet
#define PLAYER_HOLD_DOWN_FEET	2

// when looking up, hold bottom of object 24 inches above eye level
#define PLAYER_HOLD_UP_EYES		24

// use a +/-30 degree range for the entire range of motion of pitch
#define PLAYER_LOOK_PITCH_RANGE	30

// player can reach down 2ft below his feet (otherwise he'll hold the object above the bottom)
#define PLAYER_REACH_DOWN_DISTANCE	24

static void ComputePlayerMatrix( CBasePlayer *pPlayer, matrix3x4_t &out )
{
	if ( !pPlayer )
		return;

	QAngle angles = pPlayer->EyeAngles();
	Vector origin = pPlayer->EyePosition();

	angles.x = 0;

	float feet = pPlayer->GetAbsOrigin().z + pPlayer->WorldAlignMins().z;
	float eyes = origin.z;
	float zoffset = 0;
	// moving up (negative pitch is up)
	if ( angles.x < 0 )
	{
		zoffset = RemapVal( angles.x, 0, -PLAYER_LOOK_PITCH_RANGE, PLAYER_HOLD_LEVEL_EYES, PLAYER_HOLD_UP_EYES );
	}
	else
	{
		zoffset = RemapVal( angles.x, 0, PLAYER_LOOK_PITCH_RANGE, PLAYER_HOLD_LEVEL_EYES, PLAYER_HOLD_DOWN_FEET + (feet - eyes) );
	}
	origin.z += zoffset;
	angles.x = 0;
	AngleMatrix( angles, origin, out );
}

class CGrabController : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:

	CGrabController( void );
	~CGrabController( void );
	void AttachEntity( CBasePlayer *pPlayer, CBaseEntity *pEntity, IPhysicsObject *pPhys, bool bIsMegaPhysCannon = false );
	void DetachEntity();
	void OnRestore();

	bool UpdateObject( CBasePlayer *pPlayer, float flError );

	void SetTargetPosition( const Vector &target, const QAngle &targetOrientation );
	float ComputeError();
	float GetLoadWeight( void ) const { return m_flLoadWeight; }
	void SetAngleAlignment( float alignAngleCosine ) { m_angleAlignment = alignAngleCosine; }
	void SetIgnorePitch( bool bIgnore ) { m_bIgnoreRelativePitch = bIgnore; }
	QAngle TransformAnglesToPlayerSpace( const QAngle &anglesIn, CBasePlayer *pPlayer );
	QAngle TransformAnglesFromPlayerSpace( const QAngle &anglesIn, CBasePlayer *pPlayer );

	CBaseEntity *GetAttached() { return m_attachedEntity; }

	IMotionEvent::simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );
	float GetSavedMass( IPhysicsObject *pObject );

private:
	// Compute the max speed for an attached object
	void ComputeMaxSpeed( CBaseEntity *pEntity, IPhysicsObject *pPhysics );

	game_shadowcontrol_params_t	m_shadow;
	float			m_timeToArrive;
	float			m_errorTime;
	float			m_error;
	float			m_contactAmount;
	float			m_angleAlignment;
	bool			m_bCarriedEntityBlocksLOS;
	bool			m_bIgnoreRelativePitch;

	float			m_flLoadWeight;
	float			m_savedRotDamping[VPHYSICS_MAX_OBJECT_LIST_COUNT];
	float			m_savedMass[VPHYSICS_MAX_OBJECT_LIST_COUNT];
	EHANDLE			m_attachedEntity;
	QAngle			m_vecPreferredCarryAngles;
	bool			m_bHasPreferredCarryAngles;

	QAngle			m_attachedAnglesPlayerSpace;
	Vector			m_attachedPositionObjectSpace;

	IPhysicsMotionController *m_controller;

	friend class CWeaponPhysCannon;
};

BEGIN_SIMPLE_DATADESC( CGrabController )

	DEFINE_EMBEDDED( m_shadow ),

	DEFINE_FIELD( m_timeToArrive,		FIELD_FLOAT ),
	DEFINE_FIELD( m_errorTime,			FIELD_FLOAT ),
	DEFINE_FIELD( m_error,				FIELD_FLOAT ),
	DEFINE_FIELD( m_contactAmount,		FIELD_FLOAT ),
	DEFINE_AUTO_ARRAY( m_savedRotDamping,	FIELD_FLOAT ),
	DEFINE_AUTO_ARRAY( m_savedMass,	FIELD_FLOAT ),
	DEFINE_FIELD( m_flLoadWeight,		FIELD_FLOAT ),
	DEFINE_FIELD( m_bCarriedEntityBlocksLOS, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bIgnoreRelativePitch, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_attachedEntity,	FIELD_EHANDLE ),
	DEFINE_FIELD( m_angleAlignment, FIELD_FLOAT ),
	DEFINE_FIELD( m_vecPreferredCarryAngles, FIELD_VECTOR ),
	DEFINE_FIELD( m_bHasPreferredCarryAngles, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_attachedAnglesPlayerSpace, FIELD_VECTOR ),
	DEFINE_FIELD( m_attachedPositionObjectSpace, FIELD_VECTOR ),

	// Physptrs can't be inside embedded classes
	// DEFINE_PHYSPTR( m_controller ),

END_DATADESC()

const float DEFAULT_MAX_ANGULAR = 360.0f * 10.0f;
const float REDUCED_CARRY_MASS = 1.0f;

CGrabController::CGrabController( void )
{
	m_shadow.dampFactor = 1.0;
	m_shadow.teleportDistance = 0;
	m_errorTime = 0;
	m_error = 0;
	// make this controller really stiff!
	m_shadow.maxSpeed = 1000;
	m_shadow.maxAngular = DEFAULT_MAX_ANGULAR;
	m_shadow.maxDampSpeed = m_shadow.maxSpeed*2;
	m_shadow.maxDampAngular = m_shadow.maxAngular;
	m_attachedEntity = NULL;
	m_vecPreferredCarryAngles = vec3_angle;
	m_bHasPreferredCarryAngles = false;
}

CGrabController::~CGrabController( void )
{
	DetachEntity();
}

void CGrabController::OnRestore()
{
	if ( m_controller )
	{
		m_controller->SetEventHandler( this );
	}
}

void CGrabController::SetTargetPosition( const Vector &target, const QAngle &targetOrientation )
{
	m_shadow.targetPosition = target;
	m_shadow.targetRotation = targetOrientation;

	m_timeToArrive = gpGlobals->frametime;

	CBaseEntity *pAttached = GetAttached();
	if ( pAttached )
	{
		IPhysicsObject *pObj = pAttached->VPhysicsGetObject();

		if ( pObj != NULL )
		{
			pObj->Wake();
		}
		else
		{
			DetachEntity();
		}
	}
}

float CGrabController::ComputeError()
{
	if ( m_errorTime <= 0 )
		return 0;

	CBaseEntity *pAttached = GetAttached();
	if ( pAttached )
	{
		Vector pos;
		IPhysicsObject *pObj = pAttached->VPhysicsGetObject();
		if ( pObj )
		{
			pObj->GetShadowPosition( &pos, NULL );
			float error = (m_shadow.targetPosition - pos).Length();
			if ( m_errorTime > 0 )
			{
				if ( m_errorTime > 1 )
				{
					m_errorTime = 1;
				}
				float speed = error / m_errorTime;
				if ( speed > m_shadow.maxSpeed )
				{
					error *= 0.5;
				}
				m_error = (1-m_errorTime) * m_error + error * m_errorTime;
			}
		}
		else
		{
			DevMsg( "Object attached to Physcannon has no physics object\n" );
			DetachEntity();
			return 9999; // force detach
		}
	}

	if ( pAttached->IsEFlagSet( EFL_IS_BEING_LIFTED_BY_BARNACLE ) )
	{
		m_error *= 3.0f;
	}

	m_errorTime = 0;

	return m_error;
}

#define MASS_SPEED_SCALE	60
#define MAX_MASS			40

void CGrabController::ComputeMaxSpeed( CBaseEntity *pEntity, IPhysicsObject *pPhysics )
{
	m_shadow.maxSpeed = 1000;
	m_shadow.maxAngular = DEFAULT_MAX_ANGULAR;

	// Compute total mass...
	float flMass = PhysGetEntityMass( pEntity );
	float flMaxMass = physcannon_maxmass.GetFloat();
	if ( flMass <= flMaxMass )
		return;

	float flLerpFactor = clamp( flMass, flMaxMass, 500.0f );
	flLerpFactor = SimpleSplineRemapVal( flLerpFactor, flMaxMass, 500.0f, 0.0f, 1.0f );

	float invMass = pPhysics->GetInvMass();
	float invInertia = pPhysics->GetInvInertia().Length();

	float invMaxMass = 1.0f / MAX_MASS;
	float ratio = invMaxMass / invMass;
	invMass = invMaxMass;
	invInertia *= ratio;

	float maxSpeed = invMass * MASS_SPEED_SCALE * 200;
	float maxAngular = invInertia * MASS_SPEED_SCALE * 360;

	m_shadow.maxSpeed = Lerp( flLerpFactor, m_shadow.maxSpeed, maxSpeed );
	m_shadow.maxAngular = Lerp( flLerpFactor, m_shadow.maxAngular, maxAngular );
}

//-----------------------------------------------------------------------------
// Purpose: The player's own angles follow his feet, so carried objects have to
//			be placed relative to his view instead
//-----------------------------------------------------------------------------
static void ComputePlayerViewMatrix( CBasePlayer *pPlayer, matrix3x4_t &out )
{
	AngleMatrix( pPlayer->EyeAngles(), pPlayer->GetAbsOrigin(), out );
}

QAngle CGrabController::TransformAnglesToPlayerSpace( const QAngle &anglesIn, CBasePlayer *pPlayer )
{
	if ( m_bIgnoreRelativePitch )
	{
		matrix3x4_t test;
		QAngle angleTest = pPlayer->EyeAngles();
		angleTest.x = 0;
		AngleMatrix( angleTest, test );
		return TransformAnglesToLocalSpace( anglesIn, test );
	}

	matrix3x4_t viewToWorld;
	ComputePlayerViewMatrix( pPlayer, viewToWorld );
	return TransformAnglesToLocalSpace( anglesIn, viewToWorld );
}

QAngle CGrabController::TransformAnglesFromPlayerSpace( const QAngle &anglesIn, CBasePlayer *pPlayer )
{
	if ( m_bIgnoreRelativePitch )
	{
		matrix3x4_t test;
		QAngle angleTest = pPlayer->EyeAngles();
		angleTest.x = 0;
		AngleMatrix( angleTest, test );
		return TransformAnglesToWorldSpace( anglesIn, test );
	}

	matrix3x4_t viewToWorld;
	ComputePlayerViewMatrix( pPlayer, viewToWorld );
	return TransformAnglesToWorldSpace( anglesIn, viewToWorld );
}

void CGrabController::AttachEntity( CBasePlayer *pPlayer, CBaseEntity *pEntity, IPhysicsObject *pPhys, bool bIsMegaPhysCannon )
{
	// play the impact sound of the object hitting the player
	// used as feedback to let the player know he picked up the object
	PhysicsImpactSound( pPlayer, pPhys, CHAN_STATIC, pPhys->GetMaterialIndex(), pPlayer->VPhysicsGetObject()->GetMaterialIndex(), 1.0, 64 );
	Vector position;
	QAngle angles;
	pPhys->GetPosition( &position, &angles );
	// If it has a preferred orientation, use that instead.
	matrix3x4_t viewToWorld;
	ComputePlayerViewMatrix( pPlayer, viewToWorld );
	Pickup_GetPreferredCarryAngles( pEntity, pPlayer, viewToWorld, angles );

	// Carried entities can never block LOS
	m_bCarriedEntityBlocksLOS = pEntity->BlocksLOS();
	pEntity->SetBlocksLOS( false );
	m_controller = physenv->CreateMotionController( this );
	m_controller->AttachObject( pPhys, true );
	// Don't do this, it's causing trouble with constraint solvers.
	//m_controller->SetPriority( IPhysicsMotionController::HIGH_PRIORITY );

	pPhys->Wake();
	PhysSetGameFlags( pPhys, FVPHYSICS_PLAYER_HELD );
	SetTargetPosition( position, angles );
	m_attachedEntity = pEntity;
	IPhysicsObject *pList[VPHYSICS_MAX_OBJECT_LIST_COUNT];
	int count = pEntity->VPhysicsGetObjectList( pList, ARRAYSIZE( pList ) );
	m_flLoadWeight = 0;
	float damping = 10;
	float flFactor = count / 7.5f;
	if ( flFactor < 1.0f )
	{
		flFactor = 1.0f;
	}
	for ( int i = 0; i < count; i++ )
	{
		float mass = pList[i]->GetMass();
		pList[i]->GetDamping( NULL, &m_savedRotDamping[i] );
		m_flLoadWeight += mass;
		m_savedMass[i] = mass;

		// reduce the mass to prevent the player from adding crazy amounts of energy to the system
		pList[i]->SetMass( REDUCED_CARRY_MASS / flFactor );
		pList[i]->SetDamping( NULL, &damping );
	}

	// Give extra mass to the phys object we're actually picking up
	pPhys->SetMass( REDUCED_CARRY_MASS );
	pPhys->EnableDrag( false );

	m_errorTime = bIsMegaPhysCannon ? -1.5f : -1.0f; // 1 seconds until error starts accumulating
	m_error = 0;
	m_contactAmount = 0;

	m_attachedAnglesPlayerSpace = TransformAnglesToPlayerSpace( angles, pPlayer );
	if ( m_angleAlignment != 0 )
	{
		m_attachedAnglesPlayerSpace = AlignAngles( m_attachedAnglesPlayerSpace, m_angleAlignment );
	}

	VectorITransform( pEntity->WorldSpaceCenter(), pEntity->EntityToWorldTransform(), m_attachedPositionObjectSpace );

	// If it's a prop, see if it has desired carry angles
	CPhysicsProp *pProp = dynamic_cast<CPhysicsProp *>(pEntity);
	if ( pProp )
	{
		m_bHasPreferredCarryAngles = pProp->GetPropDataAngles( "preferred_carryangles", m_vecPreferredCarryAngles );
	}
	else
	{
		m_bHasPreferredCarryAngles = false;
	}
}

static void ClampPhysicsVelocity( IPhysicsObject *pPhys, float linearLimit, float angularLimit )
{
	Vector vel;
	AngularImpulse angVel;
	pPhys->GetVelocity( &vel, &angVel );
	float speed = VectorNormalize( vel ) - linearLimit;
	float angSpeed = VectorNormalize( angVel ) - angularLimit;
	speed = speed < 0 ? 0 : -speed;
	angSpeed = angSpeed < 0 ? 0 : -angSpeed;
	vel *= speed;
	angVel *= angSpeed;
	pPhys->AddVelocity( &vel, &angVel );
}

void CGrabController::DetachEntity()
{
	CBaseEntity *pEntity = GetAttached();
	if ( pEntity )
	{
		// Restore the LOS blocking state
		pEntity->SetBlocksLOS( m_bCarriedEntityBlocksLOS );
		IPhysicsObject *pList[VPHYSICS_MAX_OBJECT_LIST_COUNT];
		int count = pEntity->VPhysicsGetObjectList( pList, ARRAYSIZE( pList ) );
		for ( int i = 0; i < count; i++ )
		{
			IPhysicsObject *pPhys = pList[i];
			if ( !pPhys )
				continue;

			// on the odd chance that it's gone to sleep while under anti-gravity
			pPhys->EnableDrag( true );
			pPhys->Wake();
			pPhys->SetMass( m_savedMass[i] );
			pPhys->SetDamping( NULL, &m_savedRotDamping[i] );
			PhysClearGameFlags( pPhys, FVPHYSICS_PLAYER_HELD );
			if ( pPhys->GetContactPoint( NULL, NULL ) )
			{
				PhysForceClearVelocity( pPhys );
			}
			else
			{
				ClampPhysicsVelocity( pPhys, hl2_normspeed.GetFloat() * 1.5f, 2.0f * 360.0f );
			}

		}
	}

	m_attachedEntity = NULL;
	physenv->DestroyMotionController( m_controller );
	m_controller = NULL;
}

static bool InContactWithHeavyObject( IPhysicsObject *pObject, float heavyMass )
{
	bool contact = false;
	IPhysicsFrictionSnapshot *pSnapshot = pObject->CreateFrictionSnapshot();
	while ( pSnapshot->IsValid() )
	{
		IPhysicsObject *pOther = pSnapshot->GetObject( 1 );
		if ( !pOther->IsMoveable() || pOther->GetMass() > heavyMass )
		{
			contact = true;
			break;
		}
		pSnapshot->NextFrictionData();
	}
	pObject->DestroyFrictionSnapshot( pSnapshot );
	return contact;
}

IMotionEvent::simresult_e CGrabController::Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular )
{
	game_shadowcontrol_params_t shadowParams = m_shadow;
	if ( InContactWithHeavyObject( pObject, GetLoadWeight() ) )
	{
		m_contactAmount = Approach( 0.1f, m_contactAmount, deltaTime*2.0f );
	}
	else
	{
		m_contactAmount = Approach( 1.0f, m_contactAmount, deltaTime*2.0f );
	}
	shadowParams.maxAngular = m_shadow.maxAngular * m_contactAmount * m_contactAmount * m_contactAmount;
	m_timeToArrive = pObject->ComputeShadowControl( shadowParams, m_timeToArrive, deltaTime );

	// Slide along the current contact points to fix bouncing problems
	Vector velocity;
	AngularImpulse angVel;
	pObject->GetVelocity( &velocity, &angVel );
	PhysComputeSlideDirection( pObject, velocity, angVel, &velocity, &angVel, GetLoadWeight() );
	pObject->SetVelocityInstantaneous( &velocity, NULL );

	linear.Init();
	angular.Init();
	m_errorTime += deltaTime;

	return SIM_LOCAL_ACCELERATION;
}

float CGrabController::GetSavedMass( IPhysicsObject *pObject )
{
	CBaseEntity *pHeld = m_attachedEntity;
	if ( pHeld )
	{
		if ( pObject->GetGameData() == (void*)pHeld )
		{
			IPhysicsObject *pList[VPHYSICS_MAX_OBJECT_LIST_COUNT];
			int count = pHeld->VPhysicsGetObjectList( pList, ARRAYSIZE( pList ) );
			for ( int i = 0; i < count; i++ )
			{
				if ( pList[i] == pObject )
					return m_savedMass[i];
			}
		}
	}
	return 0.0f;
}

bool CGrabController::UpdateObject( CBasePlayer *pPlayer, float flError )
{
	CBaseEntity *pEntity = GetAttached();
	if ( !pEntity || ComputeError() > flError || pPlayer->GetGroundEntity() == pEntity || !pEntity->VPhysicsGetObject() )
	{
		return false;
	}

	//Adrian: Oops, our object became motion disabled, let go!
	IPhysicsObject *pPhys = pEntity->VPhysicsGetObject();
	if ( pPhys && pPhys->IsMoveable() == false )
	{
		return false;
	}

	Vector forward, right, up;
	QAngle playerAngles = pPlayer->EyeAngles();
	float pitch = AngleDistance( playerAngles.x,0 );
	playerAngles.x = clamp( pitch, -75, 75 );
	AngleVectors( playerAngles, &forward, &right, &up );

	// Now clamp a sphere of object radius at end to the player's bbox
	Vector radial = physcollision->CollideGetExtent( pPhys->GetCollide(), vec3_origin, pEntity->GetAbsAngles(), -forward );
	Vector player2d = pPlayer->CollisionProp()->OBBMaxs();
	float playerRadius = player2d.Length2D();
	float radius = playerRadius + fabs( DotProduct( forward, radial ) );

	float distance = 24 + ( radius * 2.0f );

	Vector start = pPlayer->Weapon_ShootPosition();
	Vector end = start + ( forward * distance );

	trace_t	tr;
	CTraceFilterSkipTwoEntities traceFilter( pPlayer, pEntity, COLLISION_GROUP_NONE );
	Ray_t ray;
	ray.Init( start, end );
	enginetrace->TraceRay( ray, MASK_SOLID_BRUSHONLY, &traceFilter, &tr );

	if ( tr.fraction < 0.5 )
	{
		end = start + forward * (radius*0.5f);
	}
	else if ( tr.fraction <= 1.0f )
	{
		end = start + forward * ( distance - radius );
	}
	Vector playerMins, playerMaxs, nearest;
	pPlayer->CollisionProp()->WorldSpaceAABB( &playerMins, &playerMaxs );
	Vector playerLine = pPlayer->CollisionProp()->WorldSpaceCenter();
	CalcClosestPointOnLine( end, playerLine+Vector( 0,0,playerMins.z ), playerLine+Vector( 0,0,playerMaxs.z ), nearest, NULL );

	Vector delta = end - nearest;
	float len = VectorNormalize( delta );
	if ( len < radius )
	{
		end = nearest + radius * delta;
	}

	QAngle angles = TransformAnglesFromPlayerSpace( m_attachedAnglesPlayerSpace, pPlayer );

	// If it has a preferred orientation, update to ensure we're still oriented correctly.
	matrix3x4_t viewToWorld;
	ComputePlayerViewMatrix( pPlayer, viewToWorld );
	Pickup_GetPreferredCarryAngles( pEntity, pPlayer, viewToWorld, angles );

	// We may be holding a prop that has preferred carry angles
	if ( m_bHasPreferredCarryAngles )
	{
		matrix3x4_t tmp;
		ComputePlayerMatrix( pPlayer, tmp );
		angles = TransformAnglesToWorldSpace( m_vecPreferredCarryAngles, tmp );
	}

	matrix3x4_t attachedToWorld;
	Vector offset;
	AngleMatrix( angles, attachedToWorld );
	VectorRotate( m_attachedPositionObjectSpace, attachedToWorld, offset );

	SetTargetPosition( end - offset, angles );
	return true;
}

// Player pickup controller

class CPlayerPickupController : public CBaseEntity
{
	DECLARE_DATADESC();
	DECLARE_CLASS( CPlayerPickupController, CBaseEntity );
public:
	void Init( CBasePlayer *pPlayer, CBaseEntity *pObject );
	void Shutdown( bool bThrown = false );
	bool OnControls( CBaseEntity *pControls ) { return true; }
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void OnRestore()
	{
		m_grabController.OnRestore();
	}
	void VPhysicsUpdate( IPhysicsObject *pPhysics ){}
	void VPhysicsShadowUpdate( IPhysicsObject *pPhysics ) {}

	bool IsHoldingEntity( CBaseEntity *pEnt );
	CGrabController &GetGrabController() { return m_grabController; }

private:
	CGrabController		m_grabController;
	CBasePlayer			*m_pPlayer;
};

LINK_ENTITY_TO_CLASS( player_pickup, CPlayerPickupController );

//---------------------------------------------------------
// Save/Restore
//---------------------------------------------------------
BEGIN_DATADESC( CPlayerPickupController )

	DEFINE_EMBEDDED( m_grabController ),

	// Physptrs can't be inside embedded classes
	DEFINE_PHYSPTR( m_grabController.m_controller ),

	DEFINE_FIELD( m_pPlayer,		FIELD_CLASSPTR ),

END_DATADESC()

void CPlayerPickupController::Init( CBasePlayer *pPlayer, CBaseEntity *pObject )
{
	// Holster player's weapon
	if ( pPlayer->GetActiveWeapon() )
	{
		if ( !pPlayer->GetActiveWeapon()->Holster() )
		{
			Shutdown();
			return;
		}
	}

	// If the target is debris, convert it to non-debris
	if ( pObject->GetCollisionGroup() == COLLISION_GROUP_DEBRIS )
	{
		// Interactive debris converts back to debris when it comes to rest
		pObject->SetCollisionGroup( COLLISION_GROUP_INTERACTIVE_DEBRIS );
	}

	// done so I'll go across level transitions with the player
	SetParent( pPlayer );
	m_grabController.SetIgnorePitch( true );
	m_grabController.SetAngleAlignment( DOT_30DEGREE );
	m_pPlayer = pPlayer;
	IPhysicsObject *pPhysics = pObject->VPhysicsGetObject();
	Pickup_OnPhysGunPickup( pObject, m_pPlayer );
	m_grabController.AttachEntity( pPlayer, pObject, pPhysics );

	m_pPlayer->m_Local.m_iHideHUD |= HIDEHUD_WEAPONSELECTION;
	m_pPlayer->SetUseEntity( this );
}

void CPlayerPickupController::Shutdown( bool bThrown )
{
	CBaseEntity *pObject = m_grabController.GetAttached();

	m_grabController.DetachEntity();

	if ( pObject != NULL )
	{
		Pickup_OnPhysGunDrop( pObject, m_pPlayer, bThrown ? THROWN_BY_PLAYER : DROPPED_BY_PLAYER );
	}

	if ( m_pPlayer )
	{
		m_pPlayer->SetUseEntity( NULL );
		if ( m_pPlayer->GetActiveWeapon() )
		{
			m_pPlayer->GetActiveWeapon()->Deploy();
		}

		m_pPlayer->m_Local.m_iHideHUD &= ~HIDEHUD_WEAPONSELECTION;
	}
	Remove();
}

void CPlayerPickupController::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( ToBasePlayer( pActivator ) == m_pPlayer )
	{
		CBaseEntity *pAttached = m_grabController.GetAttached();

		// UNDONE: Use vphysics stress to decide to drop objects
		// UNDONE: Must fix case of forcing objects into the ground you're standing on (causes stress) before that will work
		if ( !pAttached || useType == USE_OFF || (m_pPlayer->m_nButtons & IN_ATTACK2) || m_grabController.ComputeError() > 12 )
		{
			Shutdown();
			return;
		}

		//Adrian: Oops, our object became motion disabled, let go!
		IPhysicsObject *pPhys = pAttached->VPhysicsGetObject();
		if ( pPhys && pPhys->IsMoveable() == false )
		{
			Shutdown();
			return;
		}

#if STRESS_TEST
		vphysics_objectstress_t stress;
		CalculateObjectStress( pAttached->VPhysicsGetObject(), pAttached, &stress );
		if ( stress.exertedStress > 250 )
		{
			Shutdown();
			return;
		}
#endif
		// +ATTACK will throw phys objects
		if ( m_pPlayer->m_nButtons & IN_ATTACK )
		{
			Shutdown( true );
			Vector vecLaunch;
			m_pPlayer->EyeVectors( &vecLaunch );
			// JAY: Scale this with mass because some small objects really go flying
			float massFactor = clamp( pAttached->VPhysicsGetObject()->GetMass(), 0.5, 15 );
			massFactor = RemapVal( massFactor, 0.5, 15, 0.5, 4 );
			vecLaunch *= player_throwforce.GetFloat() * massFactor;

			pAttached->VPhysicsGetObject()->ApplyForceCenter( vecLaunch );
			AngularImpulse aVel = RandomAngularImpulse( -10, 10 ) * massFactor;
			pAttached->VPhysicsGetObject()->ApplyTorqueCenter( aVel );
			return;
		}

		if ( useType == USE_SET )
		{
			// update position
			m_grabController.UpdateObject( m_pPlayer, 12 );
		}
	}
}

// Input  : *pEnt -
// Output : Returns true on success, false on failure.
bool CPlayerPickupController::IsHoldingEntity( CBaseEntity *pEnt )
{
	return ( m_grabController.GetAttached() == pEnt );
}

ConVar hl1_new_pull( "hl1_new_pull", "1" );
void PlayerPickupObject( CBasePlayer *pPlayer, CBaseEntity *pObject )
{
	if( hl1_new_pull.GetBool() )
	{
		CHL1_Player	*pHL1Player = ToHL1Player( pPlayer );
		if( pHL1Player && !pHL1Player->IsPullingObject() )
		{
			pHL1Player->StartPullingObject( pObject );
		}
	}
}
//=========================================================
// UpdateStatusBar - ported from halflife/dlls/player.cpp.
// Looks at what the player aims at and sends the status
// text (StatusText) and values (StatusValue) to the HUD.
//=========================================================
void CHL1_Player::UpdateStatusBar( void )
{
	int newSBarState[ SBAR_END ];
	char sbuf0[ SBAR_STRING_SIZE ];
	char sbuf1[ SBAR_STRING_SIZE ];

	memset( newSBarState, 0, sizeof( newSBarState ) );
	Q_strncpy( sbuf0, m_SbarString0, sizeof( sbuf0 ) );
	Q_strncpy( sbuf1, m_SbarString1, sizeof( sbuf1 ) );

	// Find an ID target
	trace_t tr;
	Vector vecForward;
	AngleVectors( EyeAngles() + m_Local.m_vecPunchAngle, &vecForward );
	Vector vecSrc = EyePosition();
	Vector vecEnd = vecSrc + vecForward * MAX_ID_RANGE;
	UTIL_TraceLine( vecSrc, vecEnd, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

	if ( tr.fraction != 1.0 )
	{
		CBaseEntity *pHit = tr.m_pEnt;
		if ( pHit )
		{
			if ( pHit->IsPlayer() )
			{
				CBasePlayer *pTargetPlayer = ToBasePlayer( pHit );

				newSBarState[ SBAR_ID_TARGETNAME ] = pHit->entindex();
				Q_strncpy( sbuf1, "1 %p1\n2 Health: %i2%%\n3 Armor: %i3%%", sizeof( sbuf1 ) );

				// allies and medics get to see the target's health
				if ( g_pGameRules->PlayerRelationship( this, pHit ) == GR_TEAMMATE && pHit->GetMaxHealth() > 0 )
				{
					newSBarState[ SBAR_ID_TARGETHEALTH ] = (int)( 100.0f * ( (float)pHit->GetHealth() / (float)pHit->GetMaxHealth() ) );
					newSBarState[ SBAR_ID_TARGETARMOR ] = pTargetPlayer->ArmorValue();
				}

				m_flStatusBarDisappearDelay = gpGlobals->curtime + 1.0f;
			}
		}
		else if ( m_flStatusBarDisappearDelay > gpGlobals->curtime )
		{
			// hold the values for a short time after the object was viewed
			newSBarState[ SBAR_ID_TARGETNAME ] = m_izSBarState[ SBAR_ID_TARGETNAME ];
			newSBarState[ SBAR_ID_TARGETHEALTH ] = m_izSBarState[ SBAR_ID_TARGETHEALTH ];
			newSBarState[ SBAR_ID_TARGETARMOR ] = m_izSBarState[ SBAR_ID_TARGETARMOR ];
		}
	}

	CSingleUserRecipientFilter user( this );
	bool bForceResend = false;

	if ( Q_strcmp( sbuf0, m_SbarString0 ) )
	{
		UserMessageBegin( user, "StatusText" );
			WRITE_BYTE( 0 );
			WRITE_STRING( sbuf0 );
		MessageEnd();
		Q_strncpy( m_SbarString0, sbuf0, sizeof( m_SbarString0 ) );
		bForceResend = true;	// make sure everything is resent
	}

	if ( Q_strcmp( sbuf1, m_SbarString1 ) )
	{
		UserMessageBegin( user, "StatusText" );
			WRITE_BYTE( 1 );
			WRITE_STRING( sbuf1 );
		MessageEnd();
		Q_strncpy( m_SbarString1, sbuf1, sizeof( m_SbarString1 ) );
		bForceResend = true;
	}

	// Send any value that changed
	for ( int i = 1; i < SBAR_END; i++ )
	{
		if ( newSBarState[i] != m_izSBarState[i] || bForceResend )
		{
			UserMessageBegin( user, "StatusValue" );
				WRITE_BYTE( i );
				WRITE_SHORT( newSBarState[i] );
			MessageEnd();
			m_izSBarState[i] = newSBarState[i];
		}
	}
}

extern void HL1_DropPlayerWeaponBox( CBasePlayer *pPlayer );	// hl1_weaponbox.cpp

//-----------------------------------------------------------------------------
// Purpose: In multiplayer a dying player's weapon goes into a weapon box, so
//			don't let the base death code throw it on the ground first.
//-----------------------------------------------------------------------------
void CHL1_Player::Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget, const Vector *pVelocity )
{
	if ( g_pGameRules->IsMultiplayer() && GetHealth() <= 0 )
		return;

	BaseClass::Weapon_Drop( pWeapon, pvecTarget, pVelocity );
}

void CHL1_Player::PackDeadPlayerItems( void )
{
	if ( g_pGameRules->IsMultiplayer() )
		HL1_DropPlayerWeaponBox( this );

	BaseClass::PackDeadPlayerItems();	// removes whatever the player still has
}

//-----------------------------------------------------------------------------
// Purpose: In multiplayer, picking up a weapon you already carry takes its ammo
//			and sends it off to respawn, as in the original.
//-----------------------------------------------------------------------------
bool CHL1_Player::BumpWeapon( CBaseCombatWeapon *pWeapon )
{
	if ( !g_pGameRules->IsMultiplayer() || !Weapon_OwnsThisType( pWeapon->GetClassname(), pWeapon->GetSubType() ) )
		return BaseClass::BumpWeapon( pWeapon );

	if ( pWeapon->GetOwner() || !IsAllowedToPickupWeapons() || !Weapon_CanUse( pWeapon ) ||
		 !g_pGameRules->CanHavePlayerItem( this, pWeapon ) || !pWeapon->FVisible( this, MASK_SOLID ) )
		return false;

	if ( !Weapon_EquipAmmoOnly( pWeapon ) )
		return false;

	pWeapon->CheckRespawn();
	UTIL_Remove( pWeapon );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Rewind the other players to where the shooter saw them
//-----------------------------------------------------------------------------
void CHL1_Player::FireBullets( const FireBulletsInfo_t &info )
{
	CHL1LagCompensation lagComp( this );
	BaseClass::FireBullets( info );
}

static bool s_bLagCompensating = false;	// sessions can't nest

CHL1LagCompensation::CHL1LagCompensation( CBasePlayer *pPlayer ) : m_pPlayer( NULL )
{
	if ( !s_bLagCompensating && pPlayer && g_pGameRules->IsMultiplayer() && pPlayer->GetCurrentCommand() )
	{
		s_bLagCompensating = true;
		m_pPlayer = pPlayer;
		lagcompensation->StartLagCompensation( pPlayer, pPlayer->GetCurrentCommand() );
	}
}

CHL1LagCompensation::~CHL1LagCompensation()
{
	if ( m_pPlayer )
	{
		lagcompensation->FinishLagCompensation( m_pPlayer );
		s_bLagCompensating = false;
	}
}

//-----------------------------------------------------------------------------
// Purpose: The base version skips anyone on our team number while friendly fire
//			is off. In deathmatch everybody is on team 0, so that skipped everyone.
//-----------------------------------------------------------------------------
bool CHL1_Player::WantsLagCompensationOnEntity( const CBasePlayer *pPlayer, const CUserCmd *pCmd, const CBitVec<MAX_EDICTS> *pEntityTransmitBits ) const
{
	if ( g_pGameRules->IsTeamplay() )
		return BaseClass::WantsLagCompensationOnEntity( pPlayer, pCmd, pEntityTransmitBits );

	// don't bother with players we haven't been sent
	return !pEntityTransmitBits || pEntityTransmitBits->Get( pPlayer->entindex() );
}
