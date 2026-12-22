/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/railway.h"

#include "_map.h"
#include "_rules.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "globals.h"
#include "inline.h"
#include "isotype.h"
#include "savestream.h"


static bool IsRailwayEnabled = true;


bool Railway_Enabled(void)
{
	return(IsRailwayEnabled);
}


bool Rail_Is_Two_Lane_Mouth(CellClass const & cell)
{
	IsometricTileTypeClass const & tile = *IsometricTileTypes[cell.ITType];
	bool const along_x = tile.Height == 3;
	int const lane = along_x ? cell.SubTile : cell.SubTile / tile.Width;
	if (!Railway_Enabled() || lane != 1 || (!along_x && cell.SubTile % tile.Width != 0)) {
		return(false);
	}
	auto const is_lane = [&](int offset) {
		Cell const at((short)(cell.CellID.X + (along_x ? offset : 0)), (short)(cell.CellID.Y + (along_x ? 0 : offset)));
		return(Map.In_Radar(at) && Map[at].ITType == cell.ITType && Map[at].Land_Type() == LAND_TUNNEL);
	};
	return(is_lane(1) && !is_lane(2));
}


/// <summary>
/// Reads Ext.Railway= from [General]. Reading the rules file starts from the default of yes,
/// so a scenario's value does not carry over to the next scenario.
/// </summary>
void Railway_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		IsRailwayEnabled = true;
	}
	IsRailwayEnabled = ini.Get_Bool("General", FORK_INI_KEY("Railway"), IsRailwayEnabled);
}


void Railway_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(IsRailwayEnabled);
}
