/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/footprint.h"

#include "_map.h"
#include "_rules.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/orbital_drop.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "iloco.h"
#include "inline.h"
#include "rules.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>


namespace {

struct FootprintTypeData
{
	int Width = 1;
	int Length = 1;
};


struct HeldCell
{
	AbstractClass const * Owner = nullptr;
	bool IsOwnerMoving = false;
};


SideTable<FootprintTypeData> & Types(void)
{
	static SideTable<FootprintTypeData> * table = new SideTable<FootprintTypeData>;
	return(*table);
}


// The cells each large vehicle holds now, and the vehicle holding each such cell. Both are rebuilt from
// the vehicles' positions, so they are not saved.
std::unordered_map<AbstractClass const *, std::vector<Cell>> & Held_By_Unit(void)
{
	static std::unordered_map<AbstractClass const *, std::vector<Cell>> * table = new std::unordered_map<AbstractClass const *, std::vector<Cell>>;
	return(*table);
}


std::unordered_map<int, HeldCell> & Held_Cells(void)
{
	static std::unordered_map<int, HeldCell> * table = new std::unordered_map<int, HeldCell>;
	return(*table);
}


int Cell_Key(Cell const & cell)
{
	return(((int)(unsigned short)cell.X << 16) | (unsigned short)cell.Y);
}


FootprintTypeData const * Data_Of(UnitClass const * unit)
{
	FootprintTypeData const * data = Types().Find(unit->Class);
	if (data == nullptr || (data->Width <= 1 && data->Length <= 1)) {
		return(nullptr);
	}
	return(data);
}


// Where, in cells from the center cell's middle, the middle of the body lies when it faces the given
// direction. With both sides even it is always the same cell corner and with both sides odd the cell's
// middle, so the body turns on one spot. With one side even it moves half a cell along a map axis, so the
// block keeps its exact size, and stays on the middle on a diagonal.
void Body_Center(FacingType facing, FootprintTypeData const & data, double & x, double & y)
{
	bool const even_width = data.Width % 2 == 0;
	bool const even_length = data.Length % 2 == 0;
	if (even_width == even_length) {
		x = y = even_width ? 0.5 : 0.0;
		return;
	}
	Cell const ahead = Adjacent_Cell(Cell(0, 0), facing);
	Cell const right = Adjacent_Cell(Cell(0, 0), (FacingType)((facing + 2) & 7));
	x = y = 0.0;
	if (ahead.X != 0 && ahead.Y != 0) {
		return;
	}
	double const back = even_length ? 0.5 : 0.0;
	double const side = even_width ? 0.5 : 0.0;
	x = -ahead.X * back + right.X * side;
	y = -ahead.Y * back + right.Y * side;
}


// Cells whose middles lie inside a width by length body facing the given direction, around the body
// middle Body_Center gives for the center cell, or around the center cell's middle for a trailer.
std::vector<Cell> Cells_At(Cell const & center, FacingType facing, FootprintTypeData const & data, bool trailer)
{
	Cell const ahead = Adjacent_Cell(Cell(0, 0), facing);
	Cell const right = Adjacent_Cell(Cell(0, 0), (FacingType)((facing + 2) & 7));
	double const ahead_length = std::sqrt((double)(ahead.X * ahead.X + ahead.Y * ahead.Y));
	double const right_length = std::sqrt((double)(right.X * right.X + right.Y * right.Y));
	double body_x = 0.0;
	double body_y = 0.0;
	if (!trailer) {
		Body_Center(facing, data, body_x, body_y);
	}
	int const reach = (std::max(data.Width, data.Length) + 2) / 2 + 1;
	std::vector<Cell> cells;
	for (int dy = -reach; dy <= reach; dy++) {
		for (int dx = -reach; dx <= reach; dx++) {
			double const x = dx - body_x;
			double const y = dy - body_y;
			double const along = (x * ahead.X + y * ahead.Y) / ahead_length;
			double const across = (x * right.X + y * right.Y) / right_length;
			if (std::abs(along) < data.Length / 2.0 - 0.001 && std::abs(across) < data.Width / 2.0 - 0.001) {
				cells.push_back(Cell((short)(center.X + dx), (short)(center.Y + dy)));
			}
		}
	}
	return(cells);
}


void Release(AbstractClass const * unit)
{
	auto found = Held_By_Unit().find(unit);
	if (found == Held_By_Unit().end()) {
		return;
	}
	for (Cell const & cell : found->second) {
		auto held = Held_Cells().find(Cell_Key(cell));
		if (held != Held_Cells().end() && held->second.Owner == unit) {
			Held_Cells().erase(held);
		}
	}
	Held_By_Unit().erase(found);
}

}


/// <summary>
/// Reads Ext.Footprint=width,length for a vehicle type, each clamped to 1 to 8 cells. A key the INI omits
/// keeps the size an earlier INI gave the type.
/// </summary>
void Footprint_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (ini.Is_Present(name, FORK_INI_KEY("Footprint"))) {
		Point2D const size = ini.Get_Point(name, FORK_INI_KEY("Footprint"), Point2D(1, 1));
		FootprintTypeData & data = Types().Fetch(type);
		data.Width = std::clamp(size.X, 1, 8);
		data.Length = std::clamp(size.Y, 1, 8);
	}
}


/// <summary>
/// Returns whether the vehicle's body holds the cell now. A vehicle without Ext.Footprint= holds none.
/// </summary>
bool Footprint_Holds_Cell(UnitClass const * unit, CellClass const * cell)
{
	auto held = Held_Cells().find(Cell_Key(cell->CellID));
	return(held != Held_Cells().end() && held->second.Owner == unit);
}


/// <summary>
/// Returns MOVE_OK when the footprint rules let the object enter the cell facing the given way, otherwise
/// the reason it may not. A cell another large vehicle holds is MOVE_TEMP while that vehicle moves and
/// MOVE_NO while it stands. A large vehicle also needs every cell its body would hold there to be free.
/// </summary>
MoveType Footprint_Can_Enter_Cell(FootClass const * object, CellClass const * cell, FacingType facing)
{
	auto held = Held_Cells().find(Cell_Key(cell->CellID));
	if (held != Held_Cells().end() && held->second.Owner != object && !Orbital_Drop_Is_Leaving(object)) {
		// A unit caught inside cells held for an area may still drive through them to get out.
		// A unit in radio contact with the holder, such as one boarding it, may drive in as well.
		auto here = Held_Cells().find(Cell_Key(object->Get_Cell()));
		bool const boarding = object->Contact_With_Whom() == held->second.Owner;
		if (!boarding && (here == Held_Cells().end() || here->second.Owner != held->second.Owner)) {
			return(held->second.IsOwnerMoving ? MOVE_TEMP : MOVE_NO);
		}
	}

	if (object->RTTI != RTTI_UNIT || facing < FACING_FIRST || facing >= FACING_COUNT) {
		return(MOVE_OK);
	}
	UnitClass const * unit = (UnitClass const *)object;
	FootprintTypeData const * data = Data_Of(unit);
	if (data == nullptr) {
		return(MOVE_OK);
	}

	MoveType result = MOVE_OK;
	for (Cell const & body : Cells_At(cell->CellID, facing, *data, Is_Trailer(unit))) {
		if (body == cell->CellID) {
			continue;
		}
		if (!Map.In_Radar(body)) {
			return(MOVE_NO);
		}
		CellClass const & other = Map[body];
		if (other.Cell_Building() != nullptr || other.Flag.Occupy.Monolith || Rule->Ground[other.Land_Type()].Cost[unit->Class->Speed] == 0) {
			return(MOVE_NO);
		}
		auto other_held = Held_Cells().find(Cell_Key(body));
		if (other_held != Held_Cells().end() && other_held->second.Owner != unit) {
			return(other_held->second.IsOwnerMoving ? MOVE_TEMP : MOVE_NO);
		}
		for (ObjectClass const * occupier = other.Cell_Occupier(); occupier != nullptr; occupier = occupier->Next) {
			if (occupier != unit && occupier->Is_Techno()) {
				result = MOVE_TEMP;
			}
		}
	}
	return(result);
}


/// <summary>
/// Returns how far, in leptons, the vehicle is drawn from its center so its body covers the cells it holds.
/// A vehicle with both sides even is always drawn half a cell right and down the map axes, and one with
/// both sides odd on its center, so it turns on one spot. One with a single even side is drawn half a cell
/// off along a map axis and on its center on a diagonal. A trailer, whose centre its hitch places, and a
/// vehicle without Ext.Footprint= are not moved.
/// </summary>
Coord Footprint_Render_Offset(UnitClass const * unit)
{
	FootprintTypeData const * data = Data_Of(unit);
	if (data == nullptr || Is_Trailer(unit)) {
		return(Coord(0, 0, 0));
	}
	double x = 0.0;
	double y = 0.0;
	Body_Center(unit->PrimaryFacing.Current().As_Dir8(), *data, x, y);
	return(Coord((int)(x * CELL_LEPTON_W), (int)(y * CELL_LEPTON_W), 0));
}


/// <summary>
/// Returns whether a shape vehicle with Ext.Footprint= draws its shadow before its body, so a shadow that lies
/// under the body darkens only the ground around it.
/// </summary>
bool Footprint_Shadow_Below(UnitClass const * unit)
{
	return(Data_Of(unit) != nullptr);
}


/// <summary>
/// Moves the cells a large vehicle holds to where its body is now. A vehicle in limbo or off the ground
/// holds none.
/// </summary>
void Footprint_AI(UnitClass * unit)
{
	FootprintTypeData const * data = Data_Of(unit);
	if (data == nullptr) {
		return;
	}
	if (unit->IsInLimbo || unit->In_Which_Layer() != LAYER_GROUND) {
		Release(unit);
		return;
	}

	std::vector<Cell> cells = Cells_At(unit->Get_Cell(), unit->PrimaryFacing.Current().As_Dir8(), *data, Is_Trailer(unit));
	bool const moving = unit->Locomotion != nullptr && unit->Locomotion->Is_Moving();
	auto found = Held_By_Unit().find(unit);
	if (found != Held_By_Unit().end() && found->second == cells) {
		for (Cell const & cell : cells) {
			auto held = Held_Cells().find(Cell_Key(cell));
			if (held == Held_Cells().end()) {
				// A cell another vehicle held when this one arrived is taken once that vehicle lets it go.
				Held_Cells()[Cell_Key(cell)] = HeldCell{unit, moving};
			} else if (held->second.Owner == unit) {
				held->second.IsOwnerMoving = moving;
			}
		}
		return;
	}

	Release(unit);
	for (Cell const & cell : cells) {
		auto held = Held_Cells().find(Cell_Key(cell));
		if (held == Held_Cells().end()) {
			Held_Cells()[Cell_Key(cell)] = HeldCell{unit, moving};
		}
	}
	Held_By_Unit()[unit] = std::move(cells);
}


/// <summary>
/// Returns the cells a width by length body facing the given way holds around the cell, laid out as for a vehicle
/// with Ext.Footprint=, and sets where the body's middle lies, in cells from the cell's middle.
/// </summary>
std::vector<Cell> Footprint_Area(Cell const & center, FacingType facing, int width, int length, double & middle_x, double & middle_y)
{
	FootprintTypeData data;
	data.Width = std::clamp(width, 1, 8);
	data.Length = std::clamp(length, 1, 8);
	Body_Center(facing, data, middle_x, middle_y);
	return(Cells_At(center, facing, data, false));
}


/// <summary>
/// Returns whether every cell is on the map, free of buildings and of cells other objects hold, and passable to the
/// given speed type. Units standing in the cells do not count.
/// </summary>
bool Footprint_Area_Is_Free(std::vector<Cell> const & cells, int speed)
{
	for (Cell const & cell : cells) {
		if (!Map.In_Radar(cell)) {
			return(false);
		}
		CellClass const & other = Map[cell];
		if (other.Cell_Building() != nullptr || other.Flag.Occupy.Monolith || Rule->Ground[other.Land_Type()].Cost[speed] == 0) {
			return(false);
		}
		if (Held_Cells().find(Cell_Key(cell)) != Held_Cells().end()) {
			return(false);
		}
	}
	return(true);
}


/// <summary>
/// Makes the owner hold the cells, in place of any it held before, as a standing large vehicle holds its own: other
/// ground units do not enter them, except units leaving an orbital drop carrier. Cells another object already holds
/// stay with it. The cells are not saved, so the owner must hold them again every frame it needs them.
/// </summary>
void Footprint_Hold_Area(AbstractClass const * owner, std::vector<Cell> const & cells)
{
	auto found = Held_By_Unit().find(owner);
	if (found != Held_By_Unit().end() && found->second == cells) {
		return;
	}
	Release(owner);
	for (Cell const & cell : cells) {
		if (Held_Cells().find(Cell_Key(cell)) == Held_Cells().end()) {
			Held_Cells()[Cell_Key(cell)] = HeldCell{owner, false};
		}
	}
	Held_By_Unit()[owner] = cells;
}


void Footprint_Release_Area(AbstractClass const * owner)
{
	Release(owner);
}


void Footprint_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Release(object);
}


void Footprint_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, FootprintTypeData & data) {
		s.Serialize(data.Width);
		s.Serialize(data.Length);
	});
	if (stream.Is_Loading()) {
		Held_By_Unit().clear();
		Held_Cells().clear();
	}
}


void Footprint_Post_Load(void)
{
	Types().Reindex();
}
