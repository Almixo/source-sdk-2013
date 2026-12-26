//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:		Multiplayer Player for HL1.
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "hl1mp_player.h"
#include "hl1mp_gamerules.h"
#include "game.h"
#include "hl1mp_basecombatweapon_shared.h"
#include "team.h"
#include "ammodef.h"
#include "effect_dispatch_data.h"
#include "te_effect_dispatch.h"
#include "usercmd.h"
#include "in_buttons.h"

extern bool g_fGameOver;

// -------------------------------------------------------------------------------- //
// Player animation event. Sent to the client when a player fires, jumps, reloads, etc..
// -------------------------------------------------------------------------------- //

class CTEPlayerAnimEvent : public CBaseTempEntity
{
public:
	DECLARE_CLASS( CTEPlayerAnimEvent, CBaseTempEntity );
	DECLARE_SERVERCLASS();

	CTEPlayerAnimEvent( const char *name ) : CBaseTempEntity( name ) {}

	CNetworkHandle( CBasePlayer, m_hPlayer );
	CNetworkVar( int, m_iEvent );
	CNetworkVar( int, m_nData );
};

IMPLEMENT_SERVERCLASS_ST_NOBASE( CTEPlayerAnimEvent, DT_TEPlayerAnimEvent )
	SendPropEHandle( SENDINFO( m_hPlayer ) ),
	SendPropInt( SENDINFO( m_iEvent ), Q_log2( PLAYERANIMEVENT_COUNT ) + 1, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_nData ), 32 )
END_SEND_TABLE()

static CTEPlayerAnimEvent g_TEPlayerAnimEvent( "PlayerAnimEvent" );

void TE_PlayerAnimEvent( CBasePlayer *pPlayer, PlayerAnimEvent_t event, int nData )
{
	CPVSFilter filter( (const Vector&)pPlayer->EyePosition() );

	// their own client has already played it, except in singleplayer, which doesn't predict
	if ( gpGlobals->maxClients > 1 && pPlayer->IsPredictingWeapons() )
		filter.RemoveRecipient( pPlayer );

	g_TEPlayerAnimEvent.m_hPlayer = pPlayer;
	g_TEPlayerAnimEvent.m_iEvent = event;
	g_TEPlayerAnimEvent.m_nData = nData;
	g_TEPlayerAnimEvent.Create( filter, 0 );
}

//void* SendProxy_SendNonLocalDataTable( const SendProp* pProp, const void* pStruct, const void* pVarData, CSendProxyRecipients* pRecipients, int objectID )
//{
//	pRecipients->SetAllRecipients();
//	pRecipients->ClearRecipient( objectID - 1 );
//	return (void*)pVarData;
//}

// -------------------------------------------------------------------------------- //
// Tables.
// -------------------------------------------------------------------------------- //
LINK_ENTITY_TO_CLASS( player_mp, CHL1MP_Player );
PRECACHE_REGISTER( player_mp );

BEGIN_SEND_TABLE_NOBASE( CHL1MP_Player, DT_HL1MP_PLAYER_EXCLUSIVE )
	// send a hi-res origin to the local player for use in prediction
	//SendPropVector( SENDINFO( m_vecOrigin ), -1, SPROP_NOSCALE | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, SendProxy_Origin ),
	//SendPropFloat( SENDINFO_VECTORELEM( m_angEyeAngles, 0 ), 8, SPROP_CHANGES_OFTEN, -90.0f, 90.0f ),

	SendPropVectorXY( SENDINFO( m_vecOrigin ), -1, SPROP_NOSCALE | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, SendProxy_OriginXY ),
	SendPropFloat( SENDINFO_VECTORELEM( m_vecOrigin, 2 ), -1, SPROP_NOSCALE | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, SendProxy_OriginZ ),

	SendPropFloat( SENDINFO_VECTORELEM( m_angEyeAngles, 0 ), 8, SPROP_CHANGES_OFTEN, -90.0f, 90.0f ),
	SendPropAngle( SENDINFO_VECTORELEM( m_angEyeAngles, 1 ), 10, SPROP_CHANGES_OFTEN ),
END_SEND_TABLE()

BEGIN_SEND_TABLE_NOBASE( CHL1MP_Player, DT_HL1MP_PLAYER_NONEXCLUSIVE )
		// send a lo-res origin to other players
	/*SendPropVector( SENDINFO( m_vecOrigin ), -1, SPROP_COORD_MP_LOWPRECISION | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, SendProxy_Origin ),
	SendPropFloat( SENDINFO_VECTORELEM( m_angEyeAngles, 0 ), 8, SPROP_CHANGES_OFTEN, -90.0f, 90.0f ),
	SendPropAngle( SENDINFO_VECTORELEM( m_angEyeAngles, 1 ), 10, SPROP_CHANGES_OFTEN ),*/

	SendPropVectorXY( SENDINFO( m_vecOrigin ), -1, SPROP_COORD_MP_LOWPRECISION | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, SendProxy_OriginXY ),
	SendPropFloat( SENDINFO_VECTORELEM( m_vecOrigin, 2 ), -1, SPROP_COORD_MP_LOWPRECISION | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, SendProxy_OriginZ ),

	SendPropFloat( SENDINFO_VECTORELEM( m_angEyeAngles, 0 ), 8, SPROP_CHANGES_OFTEN, -90.0f, 90.0f ),
	SendPropAngle( SENDINFO_VECTORELEM( m_angEyeAngles, 1 ), 10, SPROP_CHANGES_OFTEN ),
END_SEND_TABLE()

IMPLEMENT_SERVERCLASS_ST( CHL1MP_Player, DT_HL1MP_PLAYER )
	SendPropExclude( "DT_BaseEntity", "m_vecOrigin" ),
	

	// Data that only gets sent to the local player.
	SendPropDataTable( "hl1mp_pLocal", 0, &REFERENCE_SEND_TABLE( DT_HL1MP_PLAYER_EXCLUSIVE ), SendProxy_SendLocalDataTable ),
	// Data that gets sent to all other players
	SendPropDataTable( "hl1mp_pNonLocal", 0, &REFERENCE_SEND_TABLE( DT_HL1MP_PLAYER_NONEXCLUSIVE ), SendProxy_SendNonLocalDataTable ),

	SendPropEHandle( SENDINFO( m_hRagdoll ) ),
	SendPropInt( SENDINFO( m_iSpawnInterpCounter ), 4 ),
END_SEND_TABLE()

// -------------------------------------------------------------------------------- //
void cc_CreatePredictionError_f()
{
	CBaseEntity *pEnt = CBaseEntity::Instance( 1 );
	pEnt->SetAbsOrigin( pEnt->GetAbsOrigin() + Vector( 63, 0, 0 ) );
}

ConCommand cc_CreatePredictionError( "CreatePredictionError", cc_CreatePredictionError_f, "Create a prediction error", FCVAR_CHEAT );

void cc_GetTeam_f()
{
	CBasePlayer *pPlayer = UTIL_GetListenServerHost();
	Msg( "Player's team is %s.", pPlayer->TeamID() );
}

ConCommand cc_GetTeam( "getteam", cc_GetTeam_f, "Get player's team" );

void cc_GetTeams_f()
{
	for ( int i = 0; i < MAX_TEAMS; i++ )
	{
		CTeam *pTeam = GetGlobalTeam( i );
		if ( !pTeam || pTeam->TeamID()[0] == '\0' )
			continue;

		Warning( "Team: %s | %d\n", pTeam->TeamID(), i);
	}
}

ConCommand cc_GetTeams( "get_teams", cc_GetTeams_f, "Get global teams" );

extern int gEvilImpulse101;

//void CHL1MP_Player::SetupVisibility( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize )
//{
//	BaseClass::SetupVisibility( pViewEntity, pvs, pvssize );
//
//	int area = pViewEntity ? pViewEntity->NetworkProp()->AreaNum() : NetworkProp()->AreaNum();
//	PointCameraSetupVisibility( this, area, pvs, pvssize );
//}

CHL1MP_Player::CHL1MP_Player()
{
	m_PlayerAnimState = CreatePlayerAnimState( this );

	UseClientSideAnimation();

	m_angEyeAngles.Init();

	m_nLastCmdButtons = 0;
	m_flNextModelChangeTime = 0;
	m_bGibOnDeath = false;
	m_iSpawnInterpCounter = 0;
	m_flDeathTime = 0;

	m_lifeState = LIFE_DEAD; // Start "dead".

	m_hRagdoll = nullptr;
}

CHL1MP_Player::~CHL1MP_Player()
{
	m_PlayerAnimState->Release();
}

void CHL1MP_Player::PostThink( void )
{
	BaseClass::PostThink();

	// Keep the model upright; pose params will handle pitch aiming.
	QAngle angles = GetLocalAngles();
	angles[PITCH] = 0;
	SetLocalAngles( angles );

	m_angEyeAngles = EyeAngles();
	m_PlayerAnimState->Update( m_angEyeAngles[YAW], m_angEyeAngles[PITCH] );
}

void CHL1MP_Player::FireBullets( const FireBulletsInfo_t &info )
{
	//lagcompensation->StartLagCompensation( this, this->GetCurrentCommand() );
	//BaseClass::FireBullets( info );
	//lagcompensation->FinishLagCompensation( this );

	lagcompensation->StartLagCompensation( this, this->GetCurrentCommand() );

	FireBulletsInfo_t modinfo = info;

	CBaseHL1MPCombatWeapon *pWeapon = dynamic_cast<CBaseHL1MPCombatWeapon *>( GetActiveWeapon() );

	if ( pWeapon )
	{
		modinfo.m_iPlayerDamage = modinfo.m_flDamage;
	}

	//NoteWeaponFired();

	BaseClass::FireBullets( modinfo );

	// Move other players back to history positions based on local player's lag
	lagcompensation->FinishLagCompensation( this );

	if ( pWeapon )
		OnMyWeaponFired( pWeapon );
}

void CHL1MP_Player::Spawn( void )
{
	// the base spawn picks an animation, so there has to be a model by then
	SetPlayerModel();

	BaseClass::Spawn();

	RemoveEffects( EF_NODRAW );
	SetMoveType( MOVETYPE_WALK );
	RemoveSolidFlags( FSOLID_NOT_SOLID );

	GiveDefaultItems();

	SetMoveType( MOVETYPE_WALK );

	m_bHasLongJump = false;
	m_hRagdoll = nullptr;
	m_iSpawnInterpCounter = (m_iSpawnInterpCounter + 1) % 8;

	pl.deadflag = false;
	m_lifeState = LIFE_ALIVE;
}

void CHL1MP_Player::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	m_PlayerAnimState->DoAnimationEvent( event, nData );
	TE_PlayerAnimEvent( this, event, nData );	// Send to any clients who can see this guy.
}

void CHL1MP_Player::GiveDefaultItems( void )
{
	// the map's game_player_equip (applied by the gamerules) replaces the default loadout
	if ( gEntList.FindEntityByClassname( nullptr, "game_player_equip" ) )
		return;

	GiveNamedItem( "weapon_crowbar" );
	GiveNamedItem( "weapon_glock" );

	CBasePlayer::GiveAmmo( 68, "9mmRound" );
}

void CHL1MP_Player::UpdateOnRemove( void )
{
	if ( m_hRagdoll )
	{
		UTIL_RemoveImmediate( m_hRagdoll );
		m_hRagdoll = nullptr;
	}

	BaseClass::UpdateOnRemove();
}


void CHL1MP_Player::DetonateSatchelCharges( void )
{
	CBaseEntity *pSatchel = nullptr;

	while ( (pSatchel = gEntList.FindEntityByClassname( pSatchel, "monster_satchel" )) != nullptr )
	{
		if ( pSatchel->GetOwnerEntity() == this )
		{
			UTIL_Remove( pSatchel );	// charges are deactivated on death, not set off
		}
	}
}

void CHL1MP_Player::Event_Killed( const CTakeDamageInfo &info )
{
	// Note: since we're dead, it won't draw us on the client, but we don't set EF_NODRAW
	// because we still want to transmit to the clients in our PVS.
	// as in Half-Life, gib on enough overkill, or when the damage says to
	const int iType = info.GetDamageType();
	const bool bGib = m_bGibOnDeath ||
		( !( iType & ( DMG_NEVERGIB | DMG_DISSOLVE ) ) && ( ( iType & DMG_ALWAYSGIB ) || m_iHealth < GIB_HEALTH_VALUE ) );

	// gibs take the place of the body
	if ( bGib )
	{
		m_bGibOnDeath = false;
		m_hRagdoll = nullptr;
		GibPlayer();
	}
	else
	{
		CreateRagdollEntity();
	}

	DetonateSatchelCharges();
	PackDeadPlayerItems();

	BaseClass::Event_Killed( info );

	if ( info.GetDamageType() & DMG_DISSOLVE )
	{
		if ( m_hRagdoll )
		{
			m_hRagdoll->GetBaseAnimating()->Dissolve( nullptr, gpGlobals->curtime, false, ENTITY_DISSOLVE_NORMAL );
		}
	}

	FlashlightTurnOff();

	m_lifeState = LIFE_DEAD;

	RemoveEffects( EF_NODRAW );	// still draw player body
}

// the frozen players' buttons are cleared further down, so look at them here
void CHL1MP_Player::PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	const int nPressed = ucmd->buttons & ~m_nLastCmdButtons;
	m_nLastCmdButtons = ucmd->buttons;

	if ( g_fGameOver && ( nPressed & ( IN_DUCK | IN_ATTACK | IN_ATTACK2 | IN_USE | IN_JUMP ) ) )
		HL1MPRules()->m_bIntermissionButtonHit = true;

	BaseClass::PlayerRunCommand( ucmd, moveHelper );
}

// as in Half-Life: a splat, the skull and bits of body
void CHL1MP_Player::GibPlayer( void )
{
	EmitSound( "Player.Gib" );

	CEffectData data;
	data.m_vOrigin = WorldSpaceCenter();
	data.m_vNormal = Vector( 0, 0, 1 );
	data.m_flScale = 1.0f;
	data.m_nMaterial = 1;		// human gibs, see hl1_fx_gibs.cpp
	data.m_nColor = BLOOD_COLOR_RED;
	data.m_nHitBox = 60;		// how hard the gibs are thrown
	DispatchEffect( "HL1Gib", data );
}

void CHL1MP_Player::PackDeadPlayerItems( void )
{
	const int iWeaponRules = HL1MPRules()->DeadPlayerWeapons( this );
	const int iAmmoRules = HL1MPRules()->DeadPlayerAmmo( this );

	// nothing to leave behind, so don't make a box
	if ( iWeaponRules == GR_PLR_DROP_GUN_NO && iAmmoRules == GR_PLR_DROP_AMMO_NO )
	{
		RemoveAllItems( true );
		return;
	}

	const QAngle angBox( 0, GetAbsAngles()[YAW], 0 );
	CWeaponBox *pBox = static_cast<CWeaponBox *>( Create( "weaponbox", WorldSpaceCenter(), angBox, this ) );

	// as in Half-Life, it carries on the way we were going and lasts two minutes
	pBox->SetAbsVelocity( GetAbsVelocity() * 1.2f );
	pBox->SetThink( &CBaseEntity::SUB_Remove );
	pBox->SetNextThink( gpGlobals->curtime + 120.0f );

	CBaseCombatWeapon *pActive = GetActiveWeapon();

	// ammo first, while we still know what the active weapon uses. Type 0 is "no ammo".
	for ( int iType = 1; iType < MAX_AMMO_TYPES; iType++ )
	{
		const bool bActive = pActive &&
			( iType == pActive->GetPrimaryAmmoType() || iType == pActive->GetSecondaryAmmoType() );

		if ( iAmmoRules != GR_PLR_DROP_AMMO_ALL && !( iAmmoRules == GR_PLR_DROP_AMMO_ACTIVE && bActive ) )
			continue;

		const Ammo_t *pAmmo = GetAmmoDef()->GetAmmoOfIndex( iType );
		if ( pAmmo && GetAmmoCount( iType ) > 0 )
			pBox->PackAmmo( pAmmo->pName, GetAmmoCount( iType ) );
	}

	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		CBaseCombatWeapon *pWeapon = GetWeapon( i );
		if ( !pWeapon )
			continue;

		if ( iWeaponRules == GR_PLR_DROP_GUN_ALL || ( iWeaponRules == GR_PLR_DROP_GUN_ACTIVE && pWeapon == pActive ) )
		{
			Weapon_Detach( pWeapon );
			pBox->PackWeapon( pWeapon );
		}
	}

	RemoveAllItems( true );
}

// The anim state chooses the body's animation from how the player is moving, so
// all it needs telling is when they shoot or reload. Jumps come from the movement code.
void CHL1MP_Player::SetAnimation( PLAYER_ANIM playerAnim )
{
	if ( playerAnim == PLAYER_ATTACK1 )
		DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN );
	else if ( playerAnim == PLAYER_RELOAD )
		DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
}

static ConVar sv_debugweaponpickup( "sv_debugweaponpickup", "0", FCVAR_CHEAT, "Prints descriptive reasons as to why pickup did not work." );

// correct respawning of weapons
bool CHL1MP_Player::BumpWeapon( CBaseCombatWeapon *pWeapon )
{
	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();

	// Can I have this weapon type?
	if ( !IsAllowedToPickupWeapons() )
	{
		if ( sv_debugweaponpickup.GetBool() )
			Msg( "sv_debugweaponpickup: IsAllowedToPickupWeapons() returned false\n" );

		return false;
	}

	if ( pOwner || !Weapon_CanUse( pWeapon ) || !g_pGameRules->CanHavePlayerItem( this, pWeapon ) )
	{
		if ( sv_debugweaponpickup.GetBool() && pOwner )
			Msg( "sv_debugweaponpickup: pOwner\n" );

		if ( sv_debugweaponpickup.GetBool() && !Weapon_CanUse( pWeapon ) )
			Msg( "sv_debugweaponpickup: Can't use weapon\n" );

		if ( sv_debugweaponpickup.GetBool() && !g_pGameRules->CanHavePlayerItem( this, pWeapon ) )
			Msg( "sv_debugweaponpickup: Gamerules says player can't have item\n" );

		if ( gEvilImpulse101 )
		{
			UTIL_Remove( pWeapon );
		}
		return false;
	}

	// Don't let the player fetch weapons through walls (use MASK_SOLID so that you can't pickup through windows)
	if ( !pWeapon->FVisible( this, MASK_SOLID ) && !(GetFlags() & FL_NOTARGET) )
	{
		if ( sv_debugweaponpickup.GetBool() && !FVisible( this, MASK_SOLID ) )
			Msg( "sv_debugweaponpickup: Can't fetch weapon through a wall\n" );

		if ( sv_debugweaponpickup.GetBool() && !(GetFlags() & FL_NOTARGET) )
			Msg( "sv_debugweaponpickup: NoTarget\n" );

		return false;
	}

	bool bOwnsWeaponAlready = Weapon_OwnsThisType( pWeapon->GetClassname(), pWeapon->GetSubType() ) != nullptr;

	if ( bOwnsWeaponAlready == true )
	{
		//If we have room for the ammo, then "take" the weapon too.
		if ( Weapon_EquipAmmoOnly( pWeapon ) )
		{
			pWeapon->CheckRespawn();

			UTIL_Remove( pWeapon );

			if ( sv_debugweaponpickup.GetBool() )
				Msg( "sv_debugweaponpickup: Picking up weapon\n" );

			return true;
		}
		else
		{
			if ( sv_debugweaponpickup.GetBool() )
				Msg( "sv_debugweaponpickup: Owns weapon already\n" );

			return false;
		}
	}

	pWeapon->CheckRespawn();
	Weapon_Equip( pWeapon );

	if ( sv_debugweaponpickup.GetBool() )
		Msg( "sv_debugweaponpickup: Picking up weapon\n" );

	return true;
}

// Player models work by folder name, as in Half-Life: cl_playermodel "gman"
// means models/player/mp/gman/gman.mdl. In team play the model is the team.
static const char *s_pszPlayerModels[] =
{
	"barney", "gina", "gman", "gordon", "helmet",
	"hgrunt", "rfink", "robo", "scientist", "zombie",
};

#define DEFAULT_PLAYER_MODEL "gordon"
#define MODEL_CHANGE_INTERVAL 1.0f

// the listed name matching this one, which may also be a whole path; or nullptr
static const char *FindPlayerModel( const char *pszName )
{
	char szBase[32];
	V_FileBase( pszName, szBase, sizeof( szBase ) );

	for ( int i = 0; i < ARRAYSIZE( s_pszPlayerModels ); i++ )
	{
		// not FStrEq: its pointer check makes GCC warn that szBase could be returned
		if ( !V_stricmp( szBase, s_pszPlayerModels[i] ) )
			return s_pszPlayerModels[i];
	}

	return nullptr;
}

static const char *PlayerModelPath( const char *pszName )
{
	return UTIL_VarArgs( "models/player/mp/%s/%s.mdl", pszName, pszName );
}

int HL1MPPlayerModelCount( void )
{
	return ARRAYSIZE( s_pszPlayerModels );
}

const char *HL1MPPlayerModelName( int iModel )
{
	return s_pszPlayerModels[iModel];
}

void PrecacheHL1PlayerModels()
{
	for ( int i = 0; i < ARRAYSIZE( s_pszPlayerModels ); i++ )
		CBaseEntity::PrecacheModel( PlayerModelPath( s_pszPlayerModels[i] ) );

	CBaseEntity::PrecacheModel( "models/gibs/hgibs.mdl" );
	CBaseEntity::PrecacheScriptSound( "Player.Gib" );
}

// sets the player's cvar to match what they are really using
void CHL1MP_Player::SetModelCvar( const char *pszName )
{
	if ( !FStrEq( engine->GetClientConVarValue( entindex(), "cl_playermodel" ), pszName ) )
		engine->ClientCommand( edict(), "cl_playermodel %s\n", pszName );
}

// puts on the team's model, or otherwise the one the player has asked for
void CHL1MP_Player::SetPlayerModel( void )
{
	const bool bTeamModel = HL1MPRules()->IsTeamplay() && GetTeamNumber() > TEAM_SPECTATOR;

	const char *pszName = FindPlayerModel( bTeamModel ? TeamID() : engine->GetClientConVarValue( entindex(), "cl_playermodel" ) );

	// keep what they had if that isn't a model we have
	if ( !pszName && GetModelPtr() )
		pszName = FindPlayerModel( STRING( GetModelName() ) );

	if ( !pszName )
		pszName = DEFAULT_PLAYER_MODEL;

	SetModel( PlayerModelPath( pszName ) );
	SetModelCvar( pszName );
}

// called when any of the player's settings change, not only the model
void CHL1MP_Player::ModelSettingChanged( void )
{
	if ( !GetModelPtr() )
		return;

	char szRequest[32], szCurrent[32];
	V_FileBase( engine->GetClientConVarValue( entindex(), "cl_playermodel" ), szRequest, sizeof( szRequest ) );
	V_FileBase( STRING( GetModelName() ), szCurrent, sizeof( szCurrent ) );

	if ( FStrEq( szRequest, szCurrent ) )
		return;

	// short enough to go unnoticed, but stops a script from flooding everyone with team changes
	if ( m_flNextModelChangeTime > gpGlobals->curtime )
	{
		SetModelCvar( szCurrent );
		return;
	}

	m_flNextModelChangeTime = gpGlobals->curtime + MODEL_CHANGE_INTERVAL;

	if ( HL1MPRules()->IsTeamplay() )
	{
		RequestTeam( szRequest, szCurrent );
		return;
	}

	const char *pszName = FindPlayerModel( szRequest );
	if ( !pszName )
	{
		ClientPrint( this, HUD_PRINTTALK, "* There is no player model \"%s\"\n", szRequest );
		SetModelCvar( szCurrent );
		return;
	}

	SetPlayerModel();
}

// choosing another team's model is how a player changes team, as in Half-Life
void CHL1MP_Player::RequestTeam( const char *pszTeam, const char *pszCurrentModel )
{
	if ( HL1MPRules()->IsTeamForced() )
	{
		ClientPrint( this, HUD_PRINTTALK, "* Not allowed to change teams in this game!\n" );
		SetModelCvar( pszCurrentModel );
		return;
	}

	const int iTeam = HL1MPRules()->GetTeamIndex( pszTeam );

	if ( iTeam <= TEAM_SPECTATOR )
	{
		ClientPrint( this, HUD_PRINTTALK, "* Can't change team to '%s'\n", pszTeam );
		HL1MPRules()->PrintTeamList( this );
		SetModelCvar( pszCurrentModel );
		return;
	}

	if ( iTeam != GetTeamNumber() )
	{
		HL1MPRules()->ChangeToTeam( this, iTeam );
	}

	SetPlayerModel();
}

// -------------------------------------------------------------------------------- //
// Ragdoll entities.
// -------------------------------------------------------------------------------- //

class CHL1MPRagdoll : public CBaseAnimatingOverlay
{
public:
	DECLARE_CLASS( CHL1MPRagdoll, CBaseAnimatingOverlay );
	DECLARE_SERVERCLASS();

	// Transmit ragdolls to everyone.
	virtual int UpdateTransmitState()
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

public:
	// In case the client has the player entity, we transmit the player index.
	// In case the client doesn't have it, we transmit the player's model index, origin, and angles
	// so they can create a ragdoll in the right place.
	CNetworkHandle( CBaseEntity, m_hPlayer );	// networked entity handle 
	CNetworkVector( m_vecRagdollVelocity );
	CNetworkVector( m_vecRagdollOrigin );
};

LINK_ENTITY_TO_CLASS( hl1mp_ragdoll, CHL1MPRagdoll );

IMPLEMENT_SERVERCLASS_ST_NOBASE( CHL1MPRagdoll, DT_HL1MPRagdoll )
SendPropVector( SENDINFO( m_vecRagdollOrigin ), -1, SPROP_COORD ),
SendPropEHandle( SENDINFO( m_hPlayer ) ),
SendPropModelIndex( SENDINFO( m_nModelIndex ) ),
SendPropInt( SENDINFO( m_nForceBone ), 8, 0 ),
SendPropVector( SENDINFO( m_vecForce ), -1, SPROP_NOSCALE ),
SendPropVector( SENDINFO( m_vecRagdollVelocity ) )
END_SEND_TABLE()


void CHL1MP_Player::CreateRagdollEntity( void )
{
	// If we already have a ragdoll, don't make another one.    
	CHL1MPRagdoll *pRagdoll = dynamic_cast<CHL1MPRagdoll*>(m_hRagdoll.Get());

	if ( !pRagdoll )
	{
		// Create a new one
		pRagdoll = dynamic_cast<CHL1MPRagdoll*>(CreateEntityByName( "hl1mp_ragdoll" ));
	}

	if ( pRagdoll )
	{
		pRagdoll->m_hPlayer = this;
		pRagdoll->m_vecRagdollOrigin = GetAbsOrigin();
		pRagdoll->m_vecRagdollVelocity = GetAbsVelocity();
		pRagdoll->m_nModelIndex = m_nModelIndex;
		pRagdoll->m_nForceBone = m_nForceBone;
		pRagdoll->SetAbsOrigin( GetAbsOrigin() );
	}

	m_hRagdoll = pRagdoll;
}

void CHL1MP_Player::CreateCorpse( void )
{
}