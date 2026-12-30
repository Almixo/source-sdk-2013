//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================
#include "cbase.h"
#include "gamemovement.h"
#include "in_buttons.h"
#include "hl1_gamemovement.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// Expose our interface.
static CHL1GameMovement g_GameMovement;
IGameMovement *g_pGameMovement = &g_GameMovement;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGameMovement, IGameMovement, INTERFACENAME_GAMEMOVEMENT, g_GameMovement );

// Recoil recovery, as PM_DropPunchAngle in the original pm_shared.c
void CHL1GameMovement::DecayPunchAngle( void )
{
	QAngle angPunch = player->m_Local.m_vecPunchAngle;
	Vector vecPunch( angPunch.x, angPunch.y, angPunch.z );

	float flLength = VectorNormalize( vecPunch );
	flLength -= ( 10.0f + flLength * 0.5f ) * gpGlobals->frametime;
	flLength = Max( flLength, 0.0f );
	vecPunch *= flLength;

	player->m_Local.m_vecPunchAngle.Init( vecPunch.x, vecPunch.y, vecPunch.z );
	player->m_Local.m_vecPunchAngleVel.Init( 0, 0, 0 );
}

bool CHL1GameMovement::CheckJumpButton( void )
{
	m_pHL1Player = ToHL1Player( player );

	Assert( m_pHL1Player );

	if ( m_pHL1Player->pl.deadflag )
	{
		mv->m_nOldButtons |= IN_JUMP;	// don't jump again until released
		return false;
	}

	// See if we are waterjumping.  If so, decrement count and return.
	if ( m_pHL1Player->m_flWaterJumpTime )
	{
		m_pHL1Player->m_flWaterJumpTime -= gpGlobals->frametime;
		if ( m_pHL1Player->m_flWaterJumpTime < 0 )
			m_pHL1Player->m_flWaterJumpTime = 0;

		return false;
	}

	// If we are in the water most of the way...
	if ( m_pHL1Player->GetWaterLevel() >= 2 )
	{
		// swimming, not jumping
		m_pHL1Player->SetGroundEntity( NULL );

		if ( m_pHL1Player->GetWaterType() == CONTENTS_WATER )	// We move up a certain amount
			mv->m_vecVelocity[2] = 100;
		else if ( m_pHL1Player->GetWaterType() == CONTENTS_SLIME )
			mv->m_vecVelocity[2] = 80;

		// play swimming sound
		if ( m_pHL1Player->m_flSwimSoundTime <= 0 )
		{
			// Don't play sound again for 1 second
			m_pHL1Player->m_flSwimSoundTime = 1000;
			PlaySwimSound();
		}

		return false;
	}

	// No more effect
	if ( m_pHL1Player->GetGroundEntity() == NULL )
	{
		mv->m_nOldButtons |= IN_JUMP;
		return false;		// in air, so no effect
	}

	if ( mv->m_nOldButtons & IN_JUMP )
		return false;		// don't pogo stick

	// In the air now.
	m_pHL1Player->SetGroundEntity( NULL );

	Vector vecOrigin = mv->GetAbsOrigin();

	m_pHL1Player->PlayStepSound( vecOrigin, player->GetSurfaceData(), 1.0, true );

	MoveHelper()->PlayerSetAnimation( PLAYER_JUMP );

	float flGroundFactor = 1.0f;
	if ( player->GetSurfaceData() )
	{
		flGroundFactor = player->GetSurfaceData()->game.jumpFactor;
	}

	// Accelerate upward
	// If we are ducking...
	float startz = mv->m_vecVelocity[2];
	if ( ( m_pHL1Player->m_Local.m_bDucking ) || ( m_pHL1Player->GetFlags() & FL_DUCKING ) )
	{
		// d = 0.5 * g * t^2		- distance traveled with linear accel
		// t = sqrt(2.0 * 45 / g)	- how long to fall 45 units
		// v = g * t				- velocity at the end (just invert it to jump up that high)
		// v = g * sqrt(2.0 * 45 / g )
		// v^2 = g * g * 2.0 * 45 / g
		// v = sqrt( g * 2.0 * 45 )

		// Adjust for super long jump module
		// UNDONE -- note this should be based on forward angles, not current velocity.
		if ( m_pHL1Player->m_bHasLongJump &&
			( mv->m_nButtons & IN_DUCK ) &&
			( m_pHL1Player->m_Local.m_flDucktime > 0 ) &&
			mv->m_vecVelocity.Length() > 50 )
		{
			m_pHL1Player->m_Local.m_vecPunchAngle.Set( PITCH, -5 );

			mv->m_vecVelocity = m_vecForward * PLAYER_LONGJUMP_SPEED * 1.6;
			mv->m_vecVelocity.z = sqrt( 2 * 800 * 56.0 );

			MoveHelper()->PlayerSetAnimation( PLAYER_SUPERJUMP );
		}
		else
		{
			mv->m_vecVelocity[2] = flGroundFactor * sqrt( 2 * 800 * 45.0 );	// 2 * gravity * height
		}
	}
	else
	{
		mv->m_vecVelocity[2] += flGroundFactor * sqrt( 2 * 800 * 45.0 );	// 2 * gravity * height
	}
	FinishGravity();

	mv->m_outWishVel.z += mv->m_vecVelocity[2] - startz;
	mv->m_outStepHeight += 0.1f;

	// Flag that we jumped.
	mv->m_nOldButtons |= IN_JUMP;	// don't jump again until released
	return true;
}