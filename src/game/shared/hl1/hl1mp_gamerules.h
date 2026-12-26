#ifndef HL1MP_GAMERULES_H
#define HL1MP_GAMERULES_H
#pragma once


#include "gamerules.h"
#include "teamplay_gamerules.h"

extern ConVar sk_mp_dmg_multiplier ;

#ifdef CLIENT_DLL
	#define CHL1MPRules C_HL1MPRules
	#define CHL1MPGameRulesProxy C_HL1MPGameRulesProxy
#endif


// the playing teams follow TEAM_UNASSIGNED and TEAM_SPECTATOR
#define HL1MP_TEAM_FIRST	( TEAM_SPECTATOR + 1 )

#ifndef CLIENT_DLL
// the player models on offer, in hl1mp_player.cpp
int HL1MPPlayerModelCount( void );
const char *HL1MPPlayerModelName( int iModel );
#endif

class CHL1MPGameRulesProxy : public CGameRulesProxy
{
public:
	DECLARE_CLASS( CHL1MPGameRulesProxy, CGameRulesProxy );
	DECLARE_NETWORKCLASS();
};


class CHL1MPRules : public CTeamplayRules
{
public:
	DECLARE_CLASS( CHL1MPRules, CTeamplayRules );

#ifdef CLIENT_DLL
	DECLARE_CLIENTCLASS_NOBASE();
#else
	DECLARE_SERVERCLASS_NOBASE();
#endif

	CHL1MPRules();
	virtual ~CHL1MPRules();

	virtual void CreateStandardEntities( void );

	virtual bool IsTeamplay( void )
	{
		return m_bTeamPlayEnabled;
	}

	virtual float GetAmmoDamage( CBaseEntity *pAttacker, CBaseEntity *pVictim, int nAmmoType );
    virtual float GetDamageMultiplier( void );
	// without this the base class asserts, as it only expects singleplayer to get here
	virtual bool IsConnectedUserInfoChangeAllowed( CBasePlayer *pPlayer ) { return true; }
#ifdef CLIENT_DLL
#else
	virtual void Think ( void );

	virtual int PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget );

	virtual void GoToIntermission( void );

	virtual void InitDefaultAIRelationships( void );

	virtual float FlWeaponRespawnTime( CBaseCombatWeapon *pWeapon );
	virtual float FlItemRespawnTime( CItem *pItem );
	virtual bool CanHavePlayerItem( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );

	virtual void ClientSettingsChanged( CBasePlayer *pPlayer ) override;

	virtual int GetTeamIndex( const char *pName );

	virtual void SetPlayerTeam( CBasePlayer *pPlayer );
	void ChangeToTeam( CBasePlayer *pPlayer, int iTeam );
	bool IsTeamForced( void );
	void PrintTeamList( CBasePlayer *pPlayer );
#ifndef CLIENT_DLL
	virtual void DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	void UpdateTimeAndFragsLeft( float flTimeLimit, int iFragLimit );

	bool m_bMapForcesTeam;
	bool m_bIntermissionButtonHit;
#endif
	virtual const char* TeamWithFewestPlayers( void );
#endif

private:

	CNetworkVar( bool, m_bTeamPlayEnabled );
};


inline CHL1MPRules* HL1MPRules()
{
	return static_cast<CHL1MPRules*>(g_pGameRules);
}


#endif
