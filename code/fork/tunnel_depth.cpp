/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/tunnel_depth.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "_map.h"
#include "ccini.h"
#include "cell.h"
#include "foot.h"
#include "globals.h"
#include "inline.h"
#include "tube.h"
#include "tube.hh"
#include "unit.h"
#include "unittype.h"


struct TunnelDepthTypeData
{
	int MouthDepth = 0;
};


static SideTable<TunnelDepthTypeData> & Types(void)
{
	static SideTable<TunnelDepthTypeData> * table = new SideTable<TunnelDepthTypeData>;
	return(*table);
}


void Tunnel_Depth_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (ini.Is_Present(name, FORK_INI_KEY("TunnelMouthDepth"))) {
		Types().Fetch(type).MouthDepth = ini.Get_Int(name, FORK_INI_KEY("TunnelMouthDepth"), 0);
	}
}


/// <summary>
/// Returns the vehicle type's Ext.TunnelMouthDepth= while the vehicle stands on a tunnel entrance cell, or on the
/// cell in front of one facing the way the tunnel is entered, and 0 elsewhere or for any other object.
/// </summary>
int Tunnel_Mouth_Z_Adjust(FootClass const * object)
{
	if (object == nullptr || object->RTTI != RTTI_UNIT || object->IsOnBridge || object->CurrentTube != TUBE_NONE) {
		return(0);
	}
	TunnelDepthTypeData const * data = Types().Find(((UnitClass const *)object)->Class);
	if (data == nullptr || data->MouthDepth == 0) {
		return(0);
	}
	Cell const cell = object->Get_Cell();
	if (Map[cell].Get_Tunnel() != NULL) {
		return(data->MouthDepth);
	}
	for (int facing = FACING_FIRST; facing < FACING_COUNT; facing++) {
		TubeClass const * tube = Map[Adjacent_Cell(cell, FacingType(facing))].Get_Tunnel();
		if (tube != NULL && tube->EnterDir == FacingType(facing)) {
			return(data->MouthDepth);
		}
	}
	return(0);
}
