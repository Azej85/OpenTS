/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/rail_traffic.h"

#include "_map.h"
#include "cell.h"
#include "fork/rail_path.h"
#include "fork/rail_reverse.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "inline.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <vector>


struct TrafficData
{
	bool IsBackward = false;
	Cell Stop = CELL_NONE;
	std::vector<Cell> Cells;
};


static SideTable<TrafficData> & Trains_Data(void)
{
	static SideTable<TrafficData> * table = new SideTable<TrafficData>;
	return(*table);
}


// The cells closed to every route while a RailClosure exists.
static std::vector<Cell> const * Closed = nullptr;


RailClosure::RailClosure(std::vector<Cell> const & cells) : Previous(Closed)
{
	Closed = &cells;
}


RailClosure::~RailClosure(void)
{
	Closed = Previous;
}


static bool Has_Cell(std::vector<Cell> const & cells, Cell const & cell)
{
	return(std::find(cells.begin(), cells.end(), cell) != cells.end());
}


bool Rail_Cells_Meet(std::vector<Cell> const & left, std::vector<Cell> const & right)
{
	return(std::any_of(left.begin(), left.end(), [&](Cell const & cell) { return(Has_Cell(right, cell)); }));
}


static void Append(std::vector<Cell> & cells, Cell const & cell)
{
	if (cells.empty() || cells.back() != cell) {
		cells.push_back(cell);
	}
}


// The track cell after two others, straight on where the track allows it, or CELL_NONE at its end.
static Cell Next_Track_Cell(Cell const & before, Cell const & cell)
{
	static int const around[8][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };
	for (int face = 0; face < 8; face++) {
		if (around[face][0] != cell.X - before.X || around[face][1] != cell.Y - before.Y) {
			continue;
		}
		for (int const turn : { 0, 1, 7 }) {
			int const * step = around[(face + turn) % 8];
			Cell const next((short)(cell.X + step[0]), (short)(cell.Y + step[1]));
			if (Map.In_Radar(next) && Map[next].Land_Type() == LAND_RAILROAD && Rail_Path_Allows_Step(&before, cell, next)) {
				return(next);
			}
		}
	}
	return(CELL_NONE);
}


static int Step_Length(Cell const & from, Cell const & to)
{
	return(from.X != to.X && from.Y != to.Y ? CELL_LEPTON_W * 1414 / 1000 : CELL_LEPTON_W);
}


bool Rail_Trip(UnitClass * engine, Cell const & stop, RailTrip & trip)
{
	trip = RailTrip();
	std::vector<Cell> route = Rail_Route(engine, stop, trip.IsBackward);
	if (route.size() < 2) {
		return(false);
	}
	trip.Stop = stop;

	// The rear car sets off first when backing up, so the cells run from the engine to it.
	std::vector<Cell> body = Rail_Train_Cells(engine);
	if (!trip.IsBackward) {
		std::reverse(body.begin(), body.end());
	}
	for (Cell const & cell : body) {
		Append(trip.Cells, cell);
	}
	for (Cell const & cell : route) {
		Append(trip.Cells, cell);
	}

	int const length = Rail_Train_Length(engine) + CELL_LEPTON_W / 2;
	if (trip.IsBackward) {
		std::size_t const first = trip.Cells.size() - 1;
		trip.IsComplete = true;
		for (int along = 0; along < length; ) {
			Cell const last = trip.Cells.back();
			Cell const next = Next_Track_Cell(trip.Cells[trip.Cells.size() - 2], last);
			if (next == CELL_NONE || Has_Cell(trip.Cells, next)) {
				trip.IsComplete = false;
				break;
			}
			along += Step_Length(last, next);
			trip.Cells.push_back(next);
		}
		trip.Final.assign(trip.Cells.begin() + first, trip.Cells.end());
	} else {
		std::size_t first = trip.Cells.size() - 1;
		int along = 0;
		while (first > 0 && along < length) {
			along += Step_Length(trip.Cells[first - 1], trip.Cells[first]);
			first--;
		}
		trip.IsComplete = true;
		trip.Final.assign(trip.Cells.begin() + first, trip.Cells.end());
	}
	return(true);
}


std::vector<UnitClass *> Rail_Trains(void)
{
	std::vector<UnitClass *> trains;
	for (int index = 0; index < Units.Count(); index++) {
		UnitClass * unit = Units[index];
		if (unit->IsActive && !unit->IsInLimbo && unit->Strength > 0 && unit->Class->IsTrain && !Is_Trailer(unit)) {
			trains.push_back(unit);
		}
	}
	return(trains);
}


std::vector<Cell> Rail_Held_Cells(UnitClass * engine)
{
	std::vector<Cell> cells = Rail_Train_Cells(engine);
	TrafficData const * data = Trains_Data().Find(engine);
	if (data != nullptr) {
		Cell const lead = data->IsBackward ? cells.back() : engine->PositionCoord.As_Cell();
		auto const passed = std::find(data->Cells.begin(), data->Cells.end(), lead);
		cells.insert(cells.end(), passed != data->Cells.end() ? passed : data->Cells.begin(), data->Cells.end());
	} else if (engine->NavCom != nullptr) {
		RailTrip trip;
		if (Rail_Trip(engine, engine->NavCom->Destination_Coord().As_Cell(), trip)) {
			cells.insert(cells.end(), trip.Cells.begin(), trip.Cells.end());
		}
	}
	return(cells);
}


void Rail_Traffic_Hold(UnitClass * engine, RailTrip const & trip)
{
	TrafficData & data = Trains_Data().Fetch(engine);
	data.IsBackward = trip.IsBackward;
	data.Stop = trip.Stop;
	data.Cells = trip.Cells;
}


void Rail_Traffic_Order(UnitClass * unit, AbstractClass * target)
{
	TrafficData const * data = Trains_Data().Find(unit);
	if (data != nullptr && (target == nullptr || target->Destination_Coord().As_Cell() != data->Stop)) {
		Trains_Data().Remove(unit);
	}
}


bool Rail_Traffic_Allows_Cell(FootClass const * foot, Cell const & cell)
{
	if (Closed != nullptr && Has_Cell(*Closed, cell)) {
		return(false);
	}
	TrafficData const * data = Trains_Data().Find(foot);
	return(data == nullptr || Has_Cell(data->Cells, cell));
}


void Rail_Traffic_Object_Destroyed(AbstractClass const * object)
{
	Trains_Data().Remove(object);
}


void Rail_Traffic_Serialize(SaveStreamClass & stream)
{
	Trains_Data().Serialize(stream, [](SaveStreamClass & s, TrafficData & data) {
		s.Serialize(data.IsBackward);
		s.Serialize(data.Stop);
		int count = (int)data.Cells.size();
		s.Serialize(count);
		if (s.Is_Loading() && !s.Reserve(data.Cells, count)) {
			return;
		}
		for (Cell & cell : data.Cells) {
			s.Serialize(cell);
		}
	});
}


void Rail_Traffic_Post_Load(void)
{
	Trains_Data().Reindex();
}
