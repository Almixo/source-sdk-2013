#include "cbase.h"
#include "Sprite.h"
#include "IEffects.h"
#include "te_effect_dispatch.h"

#define SF_REMOVE_ON_FIRE (1<<0)
#define SF_KILL_CENTER (1<<1)

#define WARPBALL_DURATION 2.0f
#define WARPBALL_BEAM_DURATION 1.3f

//-----------------------------------------------------------------------------
// A cut-down env_beam for the warpball: draws a bolt from itself to a random
// nearby surface every tick, scorches the hit point, then removes itself
//-----------------------------------------------------------------------------
class CWarpBeam : public CPointEntity
{
	DECLARE_CLASS(CWarpBeam, CPointEntity);
	DECLARE_DATADESC();
public:

	void Spawn(void);
	void Precache(void);
	void Start(float flRadius, float flDuration);
	void Think(void);

private:

	void Strike(void);

	float m_flRadius;
	float m_flEndTime;
	int m_iSprite;
};
LINK_ENTITY_TO_CLASS(env_warpbeam, CWarpBeam);

BEGIN_DATADESC(CWarpBeam)
	DEFINE_FIELD(m_flRadius, FIELD_FLOAT),
	DEFINE_FIELD(m_flEndTime, FIELD_TIME),
END_DATADESC();

void CWarpBeam::Spawn(void)
{
	BaseClass::Spawn();

	Precache();
}

void CWarpBeam::Precache(void)
{
	// also runs on restore, so the index doesn't need saving
	m_iSprite = PrecacheModel("sprites/lgtning.vmt");
}

void CWarpBeam::Start(float flRadius, float flDuration)
{
	m_flRadius = flRadius;
	m_flEndTime = gpGlobals->curtime + flDuration;
	SetNextThink(gpGlobals->curtime);
}

void CWarpBeam::Think(void)
{
	if (gpGlobals->curtime >= m_flEndTime)
	{
		UTIL_Remove(this);
		return;
	}

	Strike();
	SetNextThink(gpGlobals->curtime + TICK_INTERVAL);
}

void CWarpBeam::Strike(void)
{
	const Vector vecSrc = GetAbsOrigin();

	for (int i = 0; i < 10; i++)
	{
		Vector vecDir(random->RandomFloat(-1, 1), random->RandomFloat(-1, 1), random->RandomFloat(-1, 1));
		VectorNormalize(vecDir);

		trace_t tr;
		UTIL_TraceLine(vecSrc, vecSrc + vecDir * m_flRadius, MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr);

		if (tr.fraction == 1.0f || (tr.endpos - vecSrc).Length() < m_flRadius * 0.1f)
			continue;

		CBroadcastRecipientFilter filter;
		te->BeamPoints(filter, 0.0f, &vecSrc, &tr.endpos,
			m_iSprite, 0,		// no halo
			0, 0,				// start frame, framerate
			0.5f,				// life
			1.8f, 1.8f,			// start and end width
			0,					// no fade
			10.4f,				// noise
			0, 255, 0, 150,
			0);					// scroll speed

		g_pEffects->Sparks(tr.endpos);
		UTIL_DecalTrace(&tr, "FadingScorch");
		return;
	}
}

class CWarpBall : public CPointEntity
{
	DECLARE_CLASS(CWarpBall, CPointEntity);
	DECLARE_DATADESC();
public:

	CWarpBall();

	void Spawn(void);
	void Precache(void);
	void Use(CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value);
	void Think(void);
	void UpdateOnRemove(void);
	void InputActivate(inputdata_t &inputdata);

	void RunBeam(void);
	void RunSprites(void);
	void RunSound(void);
private:

	void KillCenter(void);
	void RemoveSprites(void);

	COutputEvent OnActivate;

	float fRadius;
	float fDamageDelay;		// seconds after activation

	float fDamageTime;
	float fActiveTime;

	CHandle<CSprite> pSprite[2];
	CHandle<CWarpBeam> pBeam;

	bool bActive;
};
LINK_ENTITY_TO_CLASS(env_warpball, CWarpBall);

BEGIN_DATADESC(CWarpBall)
	DEFINE_KEYFIELD(fRadius, FIELD_FLOAT, "radius"),
	DEFINE_KEYFIELD(fDamageDelay, FIELD_FLOAT, "damage_delay"),

	DEFINE_INPUTFUNC(FIELD_VOID, "Activate", InputActivate),
	DEFINE_OUTPUT(OnActivate, "OnActivate"),

	DEFINE_ARRAY(pSprite, FIELD_EHANDLE, 2),
	DEFINE_FIELD(pBeam, FIELD_EHANDLE),

	DEFINE_FIELD(bActive, FIELD_BOOLEAN),
	DEFINE_FIELD(fDamageTime, FIELD_TIME),
	DEFINE_FIELD(fActiveTime, FIELD_TIME),
END_DATADESC();

CWarpBall::CWarpBall()
{
	fDamageTime = 0;
	fActiveTime = 0;
	bActive = false;
}

void CWarpBall::Spawn(void)
{
	BaseClass::Spawn();

	Precache();
	SetNextThink(TICK_NEVER_THINK);
}

void CWarpBall::Precache(void)
{
	BaseClass::Precache();

	PrecacheMaterial("sprites/Fexplo1.vmt");
	PrecacheMaterial("sprites/XFlare1.vmt");
	UTIL_PrecacheOther("env_warpbeam");

	PrecacheScriptSound("Debris.AlienTeleport");
}

void CWarpBall::InputActivate(inputdata_t &inputdata)
{
	Use(inputdata.pActivator, inputdata.pCaller, USE_ON, 0);
}

void CWarpBall::Use(CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE usetype, float value)
{
	if (bActive)
		return;

	bActive = true;

	fDamageTime = gpGlobals->curtime + fDamageDelay;
	// stay around long enough for a late damage_delay
	fActiveTime = gpGlobals->curtime + Max(WARPBALL_DURATION, fDamageDelay);

	RunBeam();
	RunSprites();
	RunSound();

	OnActivate.FireOutput(pActivator, this);

	SetNextThink(gpGlobals->curtime);
}

void CWarpBall::RunBeam(void)
{
	pBeam = (CWarpBeam *)CBaseEntity::Create("env_warpbeam", GetAbsOrigin(), vec3_angle, this);
	if (pBeam)
		pBeam->Start(fRadius, WARPBALL_BEAM_DURATION);
}

void CWarpBall::RunSprites(void)
{
	pSprite[0] = CSprite::SpriteCreate("sprites/Fexplo1.vmt", GetAbsOrigin(), true);
	pSprite[1] = CSprite::SpriteCreate("sprites/XFlare1.vmt", GetAbsOrigin(), true);

	for (int i = 0; i < 2; i++)
	{
		CSprite *sprite = pSprite[i];
		if (!sprite)
			continue;

		sprite->SetScale(i == 0 ? 1.0f : 1.2f);
		sprite->SetTransparency(kRenderGlow, 77, 210, 130, 255, kRenderFxNoDissipation);
		sprite->AddSpawnFlags(SF_SPRITE_ONCE);
		sprite->m_flSpriteFramerate = 10.0;
		sprite->TurnOn();
	}
}

void CWarpBall::RunSound(void)
{
	EmitSound( "Debris.AlienTeleport" );
}

void CWarpBall::Think(void)
{
	if (!bActive)
		return;

	if (HasSpawnFlags(SF_KILL_CENTER) && gpGlobals->curtime >= fDamageTime)
		KillCenter();

	if (gpGlobals->curtime >= fActiveTime)
	{
		bActive = false;
		RemoveSprites();

		if (HasSpawnFlags(SF_REMOVE_ON_FIRE))
			UTIL_Remove(this);

		return;
	}

	SetNextThink(gpGlobals->curtime + 0.1);
}

static bool IsXenCreature(CBaseEntity *pEntity)
{
	switch (pEntity->Classify())
	{
	case CLASS_ALIEN_MILITARY:
	case CLASS_ALIEN_MONSTER:
	case CLASS_ALIEN_PREY:
	case CLASS_ALIEN_PREDATOR:
	case CLASS_ALIEN_BIOWEAPON:
		return true;
	default:
		return false;
	}
}

// kills any player or NPC standing in the warp that isn't from Xen
void CWarpBall::KillCenter(void)
{
	CBaseEntity *pEnts[64];
	int iEntCnt = UTIL_EntitiesInSphere(pEnts, 64, GetAbsOrigin(), 48.0f, FL_CLIENT | FL_NPC);

	for (int i = 0; i < iEntCnt; i++)
	{
		if (pEnts[i]->IsAlive() && !IsXenCreature(pEnts[i]))
			pEnts[i]->TakeDamage(CTakeDamageInfo(this, this, 10000, DMG_SHOCK));
	}
}

void CWarpBall::RemoveSprites(void)
{
	for (int i = 0; i < 2; i++)
	{
		if (pSprite[i])
		{
			UTIL_Remove(pSprite[i]);
			pSprite[i] = nullptr;
		}
	}
}

void CWarpBall::UpdateOnRemove(void)
{
	if (pBeam)
		UTIL_Remove(pBeam);
	RemoveSprites();

	BaseClass::UpdateOnRemove();
}
