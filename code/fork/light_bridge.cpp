/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/
#include "always.h"
#include "fork/light_bridge.h"
#include "fork/fork.h"
#include "_map.h"
#include "ccini.h"
#include "cell.h"
#include "dbgprint.h"
#include "foot.h"
#include "infantry.h"
#include "sun.h"
#include "_tactica.h"
#include "tactical.h"
#include "techtype.h"
#include "vector.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>


/// <summary>
/// A light rail bridge is drawn by the map's own terrain tiles; this module gives it its walkable deck.
/// Each entry of the map section [Ext.LightBridges] is "X1,Y1,X2,Y2": the two abutment cells of one straight
/// bridge along a map axis. Every cell between them whose ground is BRIDGE_CELL_HEIGHT levels below the first
/// abutment gets the deck a high bridge has, so a unit coming from the bank at abutment height walks onto it.
/// Cells at any other height keep their ground.
/// A map without the section is not changed.
/// </summary>
void Light_Bridge_Read_Scenario(CCINIClass const & ini)
{
	static char const * const SECTION = FORK_INI_KEY("LightBridges");
	int const count = ini.Entry_Count(SECTION);
	for (int index = 0; index < count; index++) {
		char buffer[128];
		ini.Get_String(SECTION, ini.Get_Entry(SECTION, index), "", buffer, sizeof(buffer));
		int x1 = 0, y1 = 0, x2 = 0, y2 = 0;
		if (sscanf(buffer, "%d,%d,%d,%d", &x1, &y1, &x2, &y2) != 4 || (x1 != x2 && y1 != y2)) {
			continue;
		}
		bool const along_x = y1 == y2;
		int const from = along_x ? std::min(x1, x2) : std::min(y1, y2);
		int const to = along_x ? std::max(x1, x2) : std::max(y1, y2);
		for (int k = from + 1; k < to; k++) {
			Cell const cell = along_x ? Cell((short)k, (short)y1) : Cell((short)x1, (short)k);
			if (!Map.In_Radar(cell)) {
				continue;
			}
			CellClass & deck = Map[cell];
			if (deck.Height + BRIDGE_CELL_HEIGHT != Map[Cell((short)x1, (short)y1)].Height) {
				continue;
			}
			deck.IsUnderBridge = true;
			deck.IsBridgeTraversable = true;
			deck.WasUnderBridge = false;
			deck.IsBridgeEastWest = along_x;
			deck.BridgeDeckCell = nullptr;
		}
		DebugString("LIGHTBRIDGE %d,%d - %d,%d cells %d\n", x1, y1, x2, y2, to - from - 1);
	}
}


static bool Is_Light_Deck(CellClass const & cell)
{
	return(cell.IsUnderBridge && !cell.IsBridgeDeck && cell.BridgeDeckCell == nullptr && !cell.Is_Tile_Bridge() && !cell.Is_Tile_Train_Bridge());
}


/// <summary>
/// Adds a zone connection from abutment to abutment for every run of light bridge deck cells, so the
/// pathfinder routes units over the deck. The runs are found from the cells, so a loaded game needs no
/// saved list. Call it at the end of MapClass::Compute_Zone_Connections.
/// </summary>
void Light_Bridge_Add_Zone_Connections(DynamicVectorClass<ZoneConnectionClass> & connections)
{
	Map.Reset_Iterator();
	for (CellClass * cptr = Map.Iterate(); cptr != nullptr; cptr = Map.Iterate()) {
		if (!Is_Light_Deck(*cptr)) {
			continue;
		}
		FacingType const back = cptr->IsBridgeEastWest ? FACING_W : FACING_N;
		FacingType const ahead = cptr->IsBridgeEastWest ? FACING_E : FACING_S;
		CellClass const & before = cptr->Adjacent_Cell(back);
		if (Is_Light_Deck(before)) {
			continue;
		}
		CellClass const * last = cptr;
		while (Is_Light_Deck(last->Adjacent_Cell(ahead))) {
			last = &last->Adjacent_Cell(ahead);
		}
		ZoneConnectionClass con;
		con.From = before.CellID;
		con.To = last->Adjacent_Cell(ahead).CellID;
		con.IsPassable = true;
		con.Type = 0;
		connections.Add(con);
		DebugString("LIGHTBRIDGE zone %d,%d - %d,%d\n", con.From.X, con.From.Y, con.To.X, con.To.Y);
	}
}


bool Light_Bridge_Is_Connection(ZoneConnectionClass const & connection)
{
	if (connection.Type != 0) {
		return(false);
	}
	FacingType const ahead = connection.From.Y == connection.To.Y ? FACING_E : FACING_S;
	CellClass const & from = Map[connection.From];
	return(!from.Is_Tile_Bridge() && !from.Is_Tile_Train_Bridge() && Is_Light_Deck(from.Adjacent_Cell(ahead)));
}


// Infantry walks along the track on the deck at its normal speed; this is the mod's look, not a rule a map sets yet.
static int const DECK_SPEED_PERCENT = 100;

// Infantry on the deck is drawn this many pixels higher so its feet stand on the track in the bridge art.
static int const DECK_DRAW_LIFT_PIXELS = 3;


static bool Is_On_Deck(FootClass const * foot)
{
	if (foot == nullptr || foot->RTTI != RTTI_INFANTRY) {
		return(false);
	}
	CellClass const & cell = Map[foot->PositionCoord];
	return(Is_Light_Deck(cell) && foot->PositionCoord.Z > Map.Get_Height_GL(foot->PositionCoord) + 3 * LEVEL_LEPTON_H);
}


int Light_Bridge_Speed_Percent(FootClass const * foot)
{
	return(Is_On_Deck(foot) ? DECK_SPEED_PERCENT : 100);
}


int Light_Bridge_Draw_Lift(ObjectClass const * object)
{
	if (object == nullptr || object->RTTI != RTTI_INFANTRY) {
		return(0);
	}
	return(Is_On_Deck(static_cast<FootClass const *>(object)) ? DECK_DRAW_LIFT_PIXELS : 0);
}


Coord Light_Bridge_Deck_Coord(FootClass const * foot, Coord const & coord, bool bridge)
{
	if (!bridge || coord == COORD_NONE || foot == nullptr || foot->RTTI != RTTI_INFANTRY) {
		return(coord);
	}
	CellClass const & cell = Map[coord];
	if (!Is_Light_Deck(cell)) {
		return(coord);
	}
	/*
	 * The track on the deck takes one person per cell and traffic one way at a time: wait while another soldier
	 * stands in the cell or heads into it, and, when stepping on from the bank, while anyone on the
	 * deck walks the other way.
	 */
	auto along = [&](Coord const & c) { return(cell.IsBridgeEastWest ? c.X : c.Y); };
	Coord const my_goal = foot->NavCom != nullptr ? foot->NavCom->Center_Coord() : coord;
	int const my_way = along(my_goal) - along(foot->PositionCoord);
	bool const stepping_on = !Is_On_Deck(foot);
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass const * other = Infantry[i];
		if (other == foot || other->IsInLimbo || !other->IsActive) {
			continue;
		}
		Coord const going = other->Locomotion->Head_To_Coord();
		bool const on_deck = Is_On_Deck(other);
		if ((Map[other->PositionCoord].CellID == cell.CellID && on_deck) || (going != COORD_NONE && Map[going].CellID == cell.CellID)) {
			return(COORD_NONE);
		}
		if (stepping_on && on_deck) {
			Coord const goal = other->NavCom != nullptr ? other->NavCom->Center_Coord() : going;
			int const other_way = goal == COORD_NONE ? 0 : along(goal) - along(other->PositionCoord);
			if ((other_way > 0 && my_way < 0) || (other_way < 0 && my_way > 0)) {
				return(COORD_NONE);
			}
		}
	}
	Coord line = coord;
	if (cell.IsBridgeEastWest) {
		line.X = cell.CellID.X * CELL_LEPTON_W + CELL_LEPTON_W / 2;
		line.Y = cell.CellID.Y * CELL_LEPTON_H + CELL_LEPTON_H / 2;
	} else {
		line.X = cell.CellID.X * CELL_LEPTON_W + CELL_LEPTON_W / 2;
		line.Y = cell.CellID.Y * CELL_LEPTON_H + CELL_LEPTON_H / 2;
	}
	return(line);
}


bool Light_Bridge_Is_Rail_Deck(CellClass const & cell, int cell_height)
{
	return(Is_Light_Deck(cell) && (cell_height == -1 || cell_height - cell.Height > 1));
}


bool Light_Bridge_Up_On_Deck(CellClass const & cell, int height_agl)
{
	return(Is_Light_Deck(cell) && height_agl >= BRIDGE_LEPTON_HEIGHT / 2);
}


int Light_Bridge_Shadow_Drop(Coord const & position)
{
	int const height = position.Z - Map.Get_Height_GL(position);
	if (!Light_Bridge_Up_On_Deck(Map[position], height)) {
		return(0);
	}
	return(TacticalMap->Z_Lepton_To_Pixel(height));
}


// The deck is a rail track: trains run over it, every other vehicle stays off.
bool Light_Bridge_Blocks_Vehicle(TechnoTypeClass const & type, CellClass const & cell, int cell_height)
{
	return(!type.IsTrain && Is_Light_Deck(cell) && (cell_height == -1 || cell_height - cell.Height > 1));
}
