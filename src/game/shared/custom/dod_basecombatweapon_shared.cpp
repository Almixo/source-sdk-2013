#include "cbase.h"
#include "dod_basecombatweapon_shared.h"
#ifdef CLIENT_DLL
#include "prediction.h"
#endif

LINK_ENTITY_TO_CLASS( basedodcombatweapon, CBaseDoDCombatWeapon );

IMPLEMENT_NETWORKCLASS_ALIASED( BaseDoDCombatWeapon, DT_BaseDoDCombatWeapon )

BEGIN_NETWORK_TABLE( CBaseDoDCombatWeapon, DT_BaseDoDCombatWeapon )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CBaseDoDCombatWeapon )
END_PREDICTION_DATA()

void CBaseDoDCombatWeapon::ItemPostFrame( void )
{
    CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
    if ( !pOwner )
        return;

    UpdateAutoFire();

    //Track the duration of the fire
    //FIXME: Check for IN_ATTACK2 as well?
    //FIXME: What if we're calling ItemBusyFrame?
    m_fFireDuration = ( pOwner->m_nButtons & IN_ATTACK ) ? ( m_fFireDuration + gpGlobals->frametime ) : 0.0f;

    if ( UsesClipsForAmmo1() )
    {
        CheckReload();
    }

    bool bFired = false;

    // Secondary attack has priority
    if ( ( pOwner->m_nButtons & IN_ATTACK2 ) && CanPerformSecondaryAttack() )
    {
        if ( UsesSecondaryAmmo() && pOwner->GetAmmoCount( m_iSecondaryAmmoType ) <= 0 )
        {
            if ( m_flNextEmptySoundTime < gpGlobals->curtime )
            {
                m_flNextSecondaryAttack = m_flNextEmptySoundTime = gpGlobals->curtime + 0.5;
            }
        }
        else if ( pOwner->GetWaterLevel() == 3 && m_bAltFiresUnderwater == false )
        {
            // This weapon doesn't fire underwater
            WeaponSound( EMPTY );
            m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
            return;
        }
        else
        {
            SecondaryAttack();

            // Secondary ammo doesn't have a reload animation
            if ( UsesClipsForAmmo2() )
            {
                // reload clip2 if empty
                if ( m_iClip2 < 1 )
                {
                    pOwner->RemoveAmmo( 1, m_iSecondaryAmmoType );
                    m_iClip2 = m_iClip2 + 1;
                }
            }
        }
    }

    if ( !bFired && ( pOwner->m_nButtons & IN_ATTACK ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) )
    {
        // Clip empty? Or out of ammo on a no-clip weapon?
        if ( !IsMeleeWeapon() &&
            ( ( UsesClipsForAmmo1() && m_iClip1 <= 0 ) || ( !UsesClipsForAmmo1() && pOwner->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 ) ) )
        {
            HandleFireOnEmpty();
        }
        else if ( pOwner->GetWaterLevel() == 3 && m_bFiresUnderwater == false )
        {
            // This weapon doesn't fire underwater
            WeaponSound( EMPTY );
            m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
            return;
        }
        else
        {
            //NOTENOTE: There is a bug with this code with regards to the way machine guns catch the leading edge trigger
            //			on the player hitting the attack key.  It relies on the gun catching that case in the same frame.
            //			However, because the player can also be doing a secondary attack, the edge trigger may be missed.
            //			We really need to hold onto the edge trigger and only clear the condition when the gun has fired its
            //			first shot.  Right now that's too much of an architecture change -- jdw

            // If the firing button was just pressed, or the alt-fire just released, reset the firing time
            if ( ( pOwner->m_afButtonPressed & IN_ATTACK ) || ( pOwner->m_afButtonReleased & IN_ATTACK2 ) )
            {
                m_flNextPrimaryAttack = gpGlobals->curtime;
            }

            PrimaryAttack();

            if ( AutoFiresFullClip() )
            {
                m_bFiringWholeClip = true;
            }

#ifdef CLIENT_DLL
            pOwner->SetFiredWeapon( true );
#endif
        }
    }

    // -----------------------
    //  Reload pressed / Clip Empty
    //  Can only start the Reload Cycle after the firing cycle
    if ( ( pOwner->m_nButtons & IN_RELOAD ) && m_flNextPrimaryAttack <= gpGlobals->curtime && UsesClipsForAmmo1() && !m_bInReload )
    {
        // reload when reload is pressed, or if no buttons are down and weapon is empty.
        Reload();
        m_fFireDuration = 0.0f;
    }

    // -----------------------
    //  No buttons down
    // -----------------------
    if ( !( ( pOwner->m_nButtons & IN_ATTACK ) || ( pOwner->m_nButtons & IN_ATTACK2 ) || ( CanReload() && pOwner->m_nButtons & IN_RELOAD ) ) )
    {
        // no fire buttons down or reloading
        if ( !ReloadOrSwitchWeapons() && ( m_bInReload == false ) )
        {
            WeaponIdle();
        }
    }
}

float CBaseDoDCombatWeapon::GetFireDelay( void ) const
{
	return GetDoDData().m_flFireDelay;
}

float CBaseDoDCombatWeapon::GetSecondaryFireDelay( void ) const
{
	return GetDoDData().m_flSecondaryFireDelay;
}

// The client turns its own view, so the kick is felt as the shot is fired; the
// server learns of it from the angles that come with the next command. With one
// player nothing is predicted, and the server has to turn the view instead.
void CBaseDoDCombatWeapon::ApplyRecoil( CBasePlayer *pPlayer )
{
#ifdef CLIENT_DLL
	// once only, not on every replay
	if ( !prediction->IsFirstTimePredicted() )
		return;
#else
	if ( gpGlobals->maxClients > 1 )
		return;
#endif

	float recoil_y = GetDoDData().m_flRecoil;
	float recoil_x = recoil_y / 2.0f;

	if ( pPlayer->m_Local.m_bDucked )
	{
		recoil_x /= 2.0f;
		recoil_y /= 2.0f;
	}

	recoil_y *= RandomFloat( 0.8f, 1.15f );
	recoil_x *= RandomFloat( -0.8f, 0.8f );

#ifdef CLIENT_DLL
	QAngle ang;
	engine->GetViewAngles( ang );

	ang[PITCH] -= recoil_y;
	ang[YAW] += recoil_x;

	engine->SetViewAngles( ang );
#else
	// added to wherever the mouse has got to, as a rotating floor does
	CPlayerState *pState = pPlayer->PlayerData();
	if ( pState->fixangle != FIXANGLE_ABSOLUTE )
	{
		pState->fixangle = FIXANGLE_RELATIVE;
		pState->anglechange += QAngle( -recoil_y, recoil_x, 0.0f );
	}
#endif
}

void CBaseDoDCombatWeapon::ApplySpread( CBasePlayer *pPlayer, Vector *vecSpread )
{
	float spread = GetDoDData().m_flSpread;

	if ( !( pPlayer->GetFlags() & FL_ONGROUND ) )
		spread *= GetAirSpreadScale();

	if ( pPlayer->GetAbsVelocity().Length2D() > 175.0f )
		spread *= GetMovingSpreadScale();

	if ( pPlayer->m_Local.m_bDucked )
		spread /= 2.0f;

	vecSpread->x = vecSpread->y = vecSpread->z = spread;
}

#ifdef CLIENT_DLL
bool CBaseDoDCombatWeapon::ShouldPredict( void )
{
    if ( GetOwner() == C_BasePlayer::GetLocalPlayer() )
        return true;

    return BaseClass::ShouldPredict();
}
#endif // CLIENT_DLL


void CBaseDoDCombatWeapon::FireGun( bool automatic )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( !pPlayer )
		return;

	if ( ( pPlayer->m_afButtonLast & IN_ATTACK ) && !automatic )
		return;

    if ( m_iClip1 <= 0 )
	{
		if ( !m_bFireOnEmpty )
		{
			Reload();
		}
		else
		{
			WeaponSound( EMPTY );
			m_flNextEmptySoundTime = gpGlobals->curtime + 1.0;
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
			m_flNextSecondaryAttack = gpGlobals->curtime + 0.15f;
		}

		return;
	}

	WeaponSound( SINGLE );
	pPlayer->DoMuzzleFlash();

#ifdef GAME_DLL
	pPlayer->SetMuzzleFlashTime( gpGlobals->curtime + 0.5 );
#endif

	m_flNextPrimaryAttack = gpGlobals->curtime + GetFireDelay();
	m_flNextSecondaryAttack = gpGlobals->curtime + GetSecondaryFireDelay();
	m_flTimeWeaponIdle = gpGlobals->curtime + RandomInt( 2, 5 );

	m_iClip1--;

	if ( m_iClip1 == 0 )
	{
		SendWeaponAnim( GetLastRoundActivity() );

		OnClipEmptied();

        m_flNextEmptySoundTime = gpGlobals->curtime + 0.1f;
	}
	else
		SendWeaponAnim( ACT_VM_PRIMARYATTACK );


	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	Vector vecSrc = pPlayer->Weapon_ShootPosition();
	Vector vecAiming = pPlayer->GetAutoaimVector( AUTOAIM_SCALE_DEFAULT );
	Vector vecSpread;

	ApplySpread( pPlayer, &vecSpread );

	FireBulletsInfo_t info( 1, vecSrc, vecAiming, vecSpread, MAX_TRACE_LENGTH, m_iPrimaryAmmoType ); // 3 tracer count rip
	pPlayer->FireBullets( info );

	ApplyRecoil( pPlayer );

#ifndef CLIENT_DLL
	CSoundEnt::InsertSound( SOUND_COMBAT, GetAbsOrigin(), 600, 0.2, GetOwner() );
#endif
}

void CBaseDoDCombatWeapon::WeaponIdle( void )
{
	if ( !HasWeaponIdleTimeElapsed() )
		return;

	if ( m_iClip1 == 0 )
		SendWeaponAnim( GetIdleEmptyActivity() );
	else
		SendWeaponAnim( ACT_VM_IDLE );

	m_flTimeWeaponIdle = gpGlobals->curtime + GetIdleDelay();
}

#ifndef CLIENT_DLL
#define DOD_AMMO_MODEL "models/w_chainammo.mdl"

void CDoDAmmoPickup::Spawn( void )
{
	Precache();
	SetModel( DOD_AMMO_MODEL );
	BaseClass::Spawn();
}

void CDoDAmmoPickup::Precache( void )
{
	PrecacheModel( DOD_AMMO_MODEL );
}

bool CDoDAmmoPickup::MyTouch( CBasePlayer *pPlayer )
{
	ConVarRef h( "sk_max_9mm_bullet" );

	if ( !pPlayer->GiveAmmo( h.GetInt() > 0 ? h.GetInt() : 128, GetAmmoName() ) )
		return false;

	if ( g_pGameRules->ItemShouldRespawn( this ) == GR_ITEM_RESPAWN_NO )
		UTIL_Remove( this );

	return true;
}
#endif // !CLIENT_DLL
