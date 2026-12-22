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
#include "fork/railway.h"
#include "fork/sidetable.h"
#include "_map.h"
#include "ccini.h"
#include "cell.h"
#include "dbgprint.h"
#include "depthshape.h"
#include "draw.h"
#include "_surface.h"
#include "foot.h"
#include "infantry.h"
#include "lightcon.h"
#include "overtype.h"
#include "savestream.h"
#include "shapeset.h"
#include "sun.h"
#include "_tactica.h"
#include "tactical.h"
#include "techtype.h"
#include "vector.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>


struct LightSpanData
{
	// Does the span run along map X? Otherwise along map Y.
	bool IsAlongX = true;
};


static SideTable<LightSpanData> & Spans(void)
{
	static SideTable<LightSpanData> * table = new SideTable<LightSpanData>;
	return(*table);
}


static LightSpanData const * Cell_Span(CellClass const & cell)
{
	return(!Railway_Enabled() || cell.Overlay == OVERLAY_NONE ? nullptr : Spans().Find(OverlayTypes[cell.Overlay]));
}


/// <summary>
/// Reads Ext.LightBridge= of an overlay type. A key the INI omits keeps what an earlier INI set; any value other than
/// x or y makes the type an ordinary overlay again.
/// </summary>
void Light_Bridge_Read_INI(OverlayTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("LightBridge"))) {
		return;
	}
	char axis[8];
	ini.Get_String(name, FORK_INI_KEY("LightBridge"), "", axis, sizeof(axis));
	if (_stricmp(axis, "x") != 0 && _stricmp(axis, "y") != 0) {
		Spans().Remove(type);
		return;
	}
	Spans().Fetch(type).IsAlongX = _stricmp(axis, "x") == 0;
}


void Light_Bridge_Object_Destroyed(AbstractClass const * object)
{
	Spans().Remove(object);
}


void Light_Bridge_Serialize(SaveStreamClass & stream)
{
	Spans().Serialize(stream, [](SaveStreamClass & s, LightSpanData & data) {
		s.Serialize(data.IsAlongX);
	});
}


void Light_Bridge_Post_Load(void)
{
	Spans().Reindex();
}


/// <summary>
/// Draws a span pixel by pixel at the depth of the ground point below it, so a pier stands among the things on the
/// ground and the deck passes over them. The depth gradient must be one that ignores clipping (ZGRAD_90DEG): with a
/// depth shape the base depth is that of the frame's last row, which is moved here to the middle of the cell.
/// </summary>
bool Light_Bridge_Draw_Span(CellClass const & cell, Point2D const & point, Rect const & cliprect)
{
	if (Cell_Span(cell) == nullptr) {
		return(false);
	}
	ShapeSet const * const shape = (ShapeSet const *)OverlayTypes[cell.Overlay]->Get_Image_Data();
	if (shape == nullptr || cell.OverlayData >= shape->Get_Count() / 4) {
		return(true);
	}
	int const depth_frame = cell.OverlayData + shape->Get_Count() / 4;
	Rect const art = shape->Get_Rect(cell.OverlayData);
	Rect const depth_rect = shape->Get_Rect(depth_frame);
	Point2D const middle(shape->Get_Width() / 2, shape->Get_Height() / 2);
	ShapeDepthShapeClass depth(shape, depth_frame);
	int const to_middle = art.Y + art.Height - 1 - middle.Y;
	Draw_Shape(*LogicalSurface, *cell.Drawer, shape, cell.OverlayData, point, cliprect,
		(ShapeFlags_Type)(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZWRITE), nullptr,
		to_middle - LEVEL_PIXEL_H_1 * cell.Height, ZGRAD_90DEG, cell.TileBrightness, &depth,
		Point2D(middle.X - 2 * depth_rect.X, middle.Y - 2 * depth_rect.Y));
	return(true);
}


static void Lay_Deck(CellClass & deck, bool along_x)
{
	deck.IsUnderBridge = true;
	deck.IsBridgeTraversable = true;
	deck.WasUnderBridge = false;
	deck.IsBridgeEastWest = along_x;
	deck.BridgeDeckCell = nullptr;
}


/// <summary>
/// Lays the deck over a span cell and over the low cells the abutment at the end of the span stands on, so the deck
/// reaches the bank. A span with no bank at deck height within ABUTMENT_CELLS of its end gets no deck past the end.
/// </summary>
static void Lay_Span_Deck(CellClass & cell, bool along_x)
{
	static int const ABUTMENT_CELLS = 2;
	Lay_Deck(cell, along_x);
	for (int way = -1; way <= 1; way += 2) {
		for (int step = 1; step <= ABUTMENT_CELLS + 1; step++) {
			Cell const at(cell.CellID.X + (along_x ? way * step : 0), cell.CellID.Y + (along_x ? 0 : way * step));
			if (!Map.In_Radar(at) || Cell_Span(Map[at]) != nullptr) {
				break;
			}
			if (Map[at].Height == cell.Height + BRIDGE_CELL_HEIGHT) {
				for (int low = 1; low < step; low++) {
					Lay_Deck(Map[Cell(cell.CellID.X + (along_x ? way * low : 0), cell.CellID.Y + (along_x ? 0 : way * low))], along_x);
				}
				break;
			}
			if (Map[at].Height != cell.Height) {
				break;
			}
		}
	}
}


/// <summary>
/// A light rail bridge is drawn by span overlays or by the map's own terrain tiles; this module gives it its walkable deck.
/// Each entry of the map section [Ext.LightBridges] is "X1,Y1,X2,Y2": the two abutment cells of one straight
/// bridge along a map axis. Every cell between them whose ground is BRIDGE_CELL_HEIGHT levels below the first
/// abutment gets the deck a high bridge has, so a unit coming from the bank at abutment height walks onto it.
/// Cells at any other height keep their ground.
/// A map without the section and without span overlays is not changed.
/// </summary>
void Light_Bridge_Read_Scenario(CCINIClass const & ini)
{
	Map.Reset_Iterator();
	for (CellClass * cptr = Map.Iterate(); cptr != nullptr; cptr = Map.Iterate()) {
		if (LightSpanData const * span = Cell_Span(*cptr)) {
			Lay_Span_Deck(*cptr, span->IsAlongX);
		}
	}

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
			Lay_Deck(deck, along_x);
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
