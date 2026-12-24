//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Client side of the HL1 barnacle
//
//=============================================================================//

#include "cbase.h"
#include "c_ai_basenpc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// The tongue hangs far below the model's sequence box, so without this the
// whole barnacle is culled as soon as the ceiling leaves the screen.
//-----------------------------------------------------------------------------
class C_NPC_Barnacle : public C_AI_BaseNPC
{
public:
	DECLARE_CLASS( C_NPC_Barnacle, C_AI_BaseNPC );
	DECLARE_CLIENTCLASS();

	C_NPC_Barnacle() : m_flAltitude( 0 ) {}

	virtual void GetRenderBounds( Vector &theMins, Vector &theMaxs )
	{
		BaseClass::GetRenderBounds( theMins, theMaxs );
		theMins.z -= m_flAltitude;
	}

	virtual void OnDataChanged( DataUpdateType_t updateType )
	{
		BaseClass::OnDataChanged( updateType );
		CollisionProp()->MarkSurroundingBoundsDirty();
	}

private:
	float	m_flAltitude;
};

IMPLEMENT_CLIENTCLASS_DT( C_NPC_Barnacle, DT_HL1Barnacle, CNPC_Barnacle )
	RecvPropFloat( RECVINFO( m_flAltitude ) ),
END_RECV_TABLE()
