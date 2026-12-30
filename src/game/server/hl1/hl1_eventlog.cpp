//========= Copyright Valve Corporation, All rights reserved. ============//
//
//
//=============================================================================//

#include "cbase.h"
#include "../EventLog.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class CHL1EventLog : public CEventLog
{
private:
	typedef CEventLog BaseClass;

public:
	bool PrintEvent( IGameEvent * event )	// override virtual function
	{
		if ( BaseClass::PrintEvent( event ) )
		{
			return true;
		}

		if ( Q_strcmp( event->GetName(), "hl1_" ) == 0 )
		{
			return PrintHL1Event( event );
		}

		return false;
	}

protected:

	bool PrintHL1Event( IGameEvent * event )	// print Mod specific logs
	{
		return false;
	}

};

static CHL1EventLog s_HL1EventLog;

// Singleton access
IGameSystem* GameLogSystem()
{
	return &s_HL1EventLog;
}
