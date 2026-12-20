/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/tunnel_lines.h"
#include "fork/fork.h"
#include "_map.h"
#include "actionline.h"
#include "ccini.h"
#include "cell.h"
#include "globals.h"
#include "tube.h"
#include "uicontrol.h"
#include <vector>


static bool ShowLinks = false;

// Mouth cells without a tunnel change only when the map does, so the list is rebuilt now and then rather than every frame.
static int const MISSING_REFRESH_FRAMES = 60;


/// <summary>
/// Reads Ext.ShowTunnelLinks= of [General]. A key the INI omits keeps the value an earlier INI gave.
/// </summary>
void Tunnel_Lines_Read_General(CCINIClass const & ini)
{
	ShowLinks = ini.Get_Bool("General", FORK_INI_KEY("ShowTunnelLinks"), ShowLinks);
}


static UILineStyleType Line_Style(unsigned char red, unsigned char green, unsigned char blue)
{
	UILineStyleType style;
	style.IsDashed = true;
	style.IsThick = false;
	style.IsDropShadow = true;
	style.Color = RGBClass(red, green, blue);
	style.DropShadowColor = RGBClass(0, 0, 0);
	return(style);
}


static bool Has_Reverse(TubeClass const & tube)
{
	for (int index = 0; index < Tubes.Count(); index++) {
		TubeClass const * other = Tubes[index];
		if (other != NULL && other->Enter == tube.Exit && other->Exit == tube.Enter) {
			return(true);
		}
	}
	return(false);
}


static std::vector<Cell> const & Missing_Tunnels(void)
{
	static std::vector<Cell> missing;
	static int built_frame = -MISSING_REFRESH_FRAMES;
	if (Frame < built_frame || Frame - built_frame >= MISSING_REFRESH_FRAMES) {
		built_frame = Frame;
		missing.clear();
		for (int y = 0; y < MAP_CELL_H; y++) {
			for (int x = 0; x < MAP_CELL_W; x++) {
				Cell cell(x, y);
				if (!Map.In_Radar(cell)) {
					continue;
				}
				CellClass const & cellptr = Map[cell];
				if (cellptr.Land_Type() == LAND_TUNNEL && !cellptr.Has_Tunnel()) {
					missing.push_back(cell);
				}
			}
		}
	}
	return(missing);
}


/// <summary>
/// Draws the tunnel lines over the tactical view when Ext.ShowTunnelLinks is on.
/// </summary>
void Tunnel_Lines_Draw(Surface & surface)
{
	if (!ShowLinks) {
		return;
	}
	UILineStyleType const two_way = Line_Style(80, 220, 255);
	UILineStyleType const one_way = Line_Style(255, 210, 0);
	UILineStyleType const missing = Line_Style(255, 40, 40);

	for (int index = 0; index < Tubes.Count(); index++) {
		TubeClass const * tube = Tubes[index];
		if (tube == NULL || !Map.In_Radar(tube->Enter) || !Map.In_Radar(tube->Exit)) {
			continue;
		}
		Draw_Action_Line_Segment(surface, Map[tube->Enter].Cell_Coord(), Map[tube->Exit].Cell_Coord(), Has_Reverse(*tube) ? two_way : one_way, 3, 4, 64);
	}

	for (Cell const & cell : Missing_Tunnels()) {
		Coord coord = Map[cell].Cell_Coord();
		Draw_Action_Line_Segment(surface, coord, coord, missing, 6, 4, 0);
	}
}
