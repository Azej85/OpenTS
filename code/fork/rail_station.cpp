/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/rail_station.h"

#include "_map.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "fork/fork.h"
#include "fork/railway.h"
#include "fork/rail_path.h"
#include "fork/rail_portal.h"
#include "fork/rail_reverse.h"
#include "fork/rail_traffic.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"
#include "vox.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>


// Frames before a train that found no way, or was stopped on it, tries again.
static constexpr int RETRY_FRAMES = 90;

// Frames a train stands after the last soldier got out.
static constexpr int UNLOADED_FRAMES = 30;

// Cells between the engine and its stopping place within which the train counts as arrived.
static constexpr int ARRIVAL_CELLS = 1;

// How many track cells around a train are searched for a place to let another one pass.
static constexpr std::size_t SIDING_CELLS_MAX = 256;

// Cells between a waiting train and the way of the other one that leave a free cell between the two.
static constexpr int SIDING_CLEARANCE = 2;


struct StationTypeData
{
	bool IsStation = false;
	int Range = 3;
	int Money = 0;

	// Comma-separated names of the infantry and vehicle types each train brings.
	std::string Units;
};


struct ShuttleTypeData
{
	bool IsShuttle = false;
	int StopTime = 150;
};


// A station is remembered by the cell it stands on, so nothing refers to a building that is gone.
struct ShuttleData
{
	bool IsTravelling = false;

	// The stations of past stops, each once, the latest last.
	std::vector<Cell> Visited;

	// The station the train drives to, or CELL_NONE on the way to a siding.
	Cell Heading = CELL_NONE;

	// The track cell that station serves for this train.
	Cell Platform = CELL_NONE;

	// The cell the engine was sent to.
	Cell Stop = CELL_NONE;

	int DepartFrame = 0;
};


static SideTable<StationTypeData> & Station_Types(void)
{
	static SideTable<StationTypeData> * table = new SideTable<StationTypeData>;
	return(*table);
}


static SideTable<ShuttleTypeData> & Shuttle_Types(void)
{
	static SideTable<ShuttleTypeData> * table = new SideTable<ShuttleTypeData>;
	return(*table);
}


static SideTable<ShuttleData> & Shuttles(void)
{
	static SideTable<ShuttleData> * table = new SideTable<ShuttleData>;
	return(*table);
}


void Rail_Station_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("RailStation"))
		&& !ini.Is_Present(name, FORK_INI_KEY("RailStationRange"))
		&& !ini.Is_Present(name, FORK_INI_KEY("RailDeliveryMoney"))
		&& !ini.Is_Present(name, FORK_INI_KEY("RailDeliveryUnits"))) {
		return;
	}
	StationTypeData & data = Station_Types().Fetch(type);
	data.IsStation = ini.Get_Bool(name, FORK_INI_KEY("RailStation"), data.IsStation);
	data.Range = std::clamp(ini.Get_Int(name, FORK_INI_KEY("RailStationRange"), data.Range), 1, 16);
	data.Money = std::max(0, ini.Get_Int(name, FORK_INI_KEY("RailDeliveryMoney"), data.Money));
	char text[512];
	ini.Get_String(name, FORK_INI_KEY("RailDeliveryUnits"), data.Units.c_str(), text, sizeof(text));
	data.Units = text;
}


void Rail_Station_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("RailShuttle")) && !ini.Is_Present(name, FORK_INI_KEY("RailStopTime"))) {
		return;
	}
	ShuttleTypeData & data = Shuttle_Types().Fetch(type);
	data.IsShuttle = ini.Get_Bool(name, FORK_INI_KEY("RailShuttle"), data.IsShuttle);
	data.StopTime = std::max(0, ini.Get_Int(name, FORK_INI_KEY("RailStopTime"), data.StopTime));
}


void Rail_Station_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	StationTypeData const * data = Station_Types().Find(type);
	if (data == nullptr) {
		return;
	}
	crc(data->IsStation);
	crc(data->Range);
	crc(data->Money);
	for (char const letter : data->Units) {
		crc((int)letter);
	}
}


void Rail_Station_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc)
{
	ShuttleTypeData const * data = Shuttle_Types().Find(type);
	if (data == nullptr) {
		return;
	}
	crc(data->IsShuttle);
	crc(data->StopTime);
}


static StationTypeData const * Station_Data(BuildingClass const * building)
{
	StationTypeData const * data = Station_Types().Find(building->Class);
	return(Railway_Enabled() && data != nullptr && data->IsStation ? data : nullptr);
}


static std::vector<BuildingClass *> Stations(void)
{
	std::vector<BuildingClass *> stations;
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (building->IsActive && !building->IsInLimbo && building->Strength > 0
			&& building->Mission != MISSION_CONSTRUCTION && building->Mission != MISSION_DECONSTRUCTION
			&& Station_Data(building) != nullptr) {
			stations.push_back(building);
		}
	}
	return(stations);
}


static int Cell_Distance(Cell const & from, Cell const & to)
{
	return(std::max(std::abs(from.X - to.X), std::abs(from.Y - to.Y)));
}


// The track cells within the given range of an area, the nearest to its middle first.
static std::vector<Cell> Track_Cells(Cell const & origin, int width, int height, int range)
{
	std::vector<Cell> cells;
	for (int y = -range; y < height + range; y++) {
		for (int x = -range; x < width + range; x++) {
			Cell const cell((short)(origin.X + x), (short)(origin.Y + y));
			if (Map.In_Radar(cell) && Rail_Is_Track(Map[cell])) {
				cells.push_back(cell);
			}
		}
	}

	// Twice the offset from the middle, which may lie between two cells.
	auto const distance = [&](Cell const & cell) {
		int const dx = 2 * (cell.X - origin.X) - (width - 1);
		int const dy = 2 * (cell.Y - origin.Y) - (height - 1);
		return(dx * dx + dy * dy);
	};
	std::stable_sort(cells.begin(), cells.end(), [&](Cell const & left, Cell const & right) {
		return(distance(left) < distance(right));
	});
	return(cells);
}


// The track cells within a station's reach.
static std::vector<Cell> Platform_Cells(BuildingClass const * station)
{
	return(Track_Cells(station->PositionCoord.As_Cell(), station->Class->Width(), station->Class->Height(), Station_Data(station)->Range));
}


std::vector<Cell> Rail_Station_Track_Near(Cell const & cell)
{
	return(Track_Cells(cell, 1, 1, 2));
}


// The cell the engine stands on when the middle of its train is at the platform, or the last track cell before it.
static Cell Engine_Cell(UnitClass * engine, Cell const & platform, std::vector<Cell> const & route, bool backward)
{
	Cell const before = route[route.size() - 2];
	int dx = platform.X - before.X;
	int dy = platform.Y - before.Y;
	if (backward) {
		dx = -dx;
		dy = -dy;
	}
	int const step = dx != 0 && dy != 0 ? CELL_LEPTON_W * 1414 / 1000 : CELL_LEPTON_W;
	int const steps = (Rail_Train_Length(engine) / 2 + step / 2) / step;

	Cell cell = platform;
	for (int index = 0; index < steps; index++) {
		Cell const next((short)(cell.X + dx), (short)(cell.Y + dy));
		if (!Map.In_Radar(next) || !Rail_Is_Track(Map[next])) {
			break;
		}
		cell = next;
	}
	return(cell);
}


// How long ago the train was at a station: 0 when never, then 1 for the oldest visit and more for later ones.
static int Visit_Rank(ShuttleData const & data, Cell const & place)
{
	auto const found = std::find(data.Visited.begin(), data.Visited.end(), place);
	return(found == data.Visited.end() ? 0 : (int)(found - data.Visited.begin()) + 1);
}


struct StationTrip
{
	// The cell of the station, or the one a map names for a portal's train.
	Cell Place = CELL_NONE;
	Cell Platform = CELL_NONE;
	RailTrip Rail;
};


// Works out the drive that puts the middle of the train at a platform. Returns false when there is no way.
static bool Platform_Trip(UnitClass * engine, Cell const & platform, RailTrip & rail)
{
	bool backward = false;
	std::vector<Cell> const route = Rail_Route(engine, platform, backward);
	return(route.size() >= 2 && Rail_Trip(engine, Engine_Cell(engine, platform, route, backward), rail));
}


// Adds the drive to the first platform of a place that can be reached, unless the train stands there already.
static void Add_Trip(UnitClass * engine, Cell const & place, std::vector<Cell> const & platforms, std::vector<StationTrip> & trips)
{
	for (Cell const & platform : platforms) {
		StationTrip trip;
		if (!Platform_Trip(engine, platform, trip.Rail)) {
			continue;
		}
		if (Cell_Distance(engine->PositionCoord.As_Cell(), trip.Rail.Stop) > ARRIVAL_CELLS) {
			trip.Place = place;
			trip.Platform = platform;
			trips.push_back(trip);
		}
		break;
	}
}


// The drives to the stations the train can reach, the one not visited for the longest time first and in map order among
// new ones. The station of the latest delivery and one the train stands at are left out, and other trains ignored.
// A portal's train that is to let its soldiers out at a place of its own drives only there, once.
static std::vector<StationTrip> Station_Trips(UnitClass * engine, ShuttleData const & data, bool first_only)
{
	std::vector<StationTrip> trips;
	Cell const unload = Rail_Portal_Unload_Cell(engine);
	if (unload != CELL_NONE) {
		if (Visit_Rank(data, unload) == 0) {
			Add_Trip(engine, unload, Rail_Station_Track_Near(unload), trips);
		}
		return(trips);
	}

	std::vector<BuildingClass *> stations = Stations();
	std::stable_sort(stations.begin(), stations.end(), [&](BuildingClass const * left, BuildingClass const * right) {
		return(Visit_Rank(data, left->PositionCoord.As_Cell()) < Visit_Rank(data, right->PositionCoord.As_Cell()));
	});

	for (BuildingClass const * station : stations) {
		Cell const place = station->PositionCoord.As_Cell();
		if (!data.Visited.empty() && place == data.Visited.back()) {
			continue;
		}
		if (Rail_Portal_Is_Train(engine) && Visit_Rank(data, place) > 0) {
			continue;
		}
		Add_Trip(engine, place, Platform_Cells(station), trips);
		if (first_only && !trips.empty()) {
			break;
		}
	}
	return(trips);
}


// Changes a trip to one that keeps off the given cells. Returns false when there is none.
static bool Keep_Off(UnitClass * engine, StationTrip & trip, std::vector<Cell> const & cells)
{
	if (!Rail_Cells_Meet(trip.Rail.Cells, cells)) {
		return(true);
	}
	RailClosure const closure(cells);
	RailTrip rail;
	if (!Platform_Trip(engine, trip.Platform, rail) || Rail_Cells_Meet(rail.Cells, cells)) {
		return(false);
	}
	trip.Rail = rail;
	return(true);
}


static void Start(UnitClass * engine, ShuttleData & data, RailTrip const & rail)
{
	data.Stop = rail.Stop;
	data.IsTravelling = true;
	Rail_Traffic_Hold(engine, rail);
	engine->Assign_Mission(MISSION_MOVE);
	engine->Assign_Destination(&Map[rail.Stop]);
}


static void Start(UnitClass * engine, ShuttleData & data, StationTrip const & trip)
{
	data.Heading = trip.Place;
	data.Platform = trip.Platform;
	Start(engine, data, trip.Rail);
}


static bool Runs_Trips(UnitClass const * unit)
{
	if (Rail_Portal_Is_Train(unit)) {
		return(Railway_Enabled());
	}
	ShuttleTypeData const * type = Shuttle_Types().Find(unit->Class);
	return(Railway_Enabled() && type != nullptr && type->IsShuttle && !unit->House->Is_Human_Player() && unit->Team == nullptr);
}


static int Clearance(std::vector<Cell> const & left, std::vector<Cell> const & right)
{
	int least = MAP_CELL_W;
	for (Cell const & cell : left) {
		for (Cell const & other : right) {
			least = std::min(least, Cell_Distance(cell, other));
		}
	}
	return(least);
}


// Whether the train finds a way to a platform from the place where a trip ends.
static bool Leads_On(UnitClass * engine, RailTrip const & rail, Cell const & platform)
{
	std::vector<Cell> const & cells = rail.Final;
	if (cells.size() < 2) {
		return(false);
	}
	auto const outward = [](Cell const & inner, Cell const & end) { return(::Direction(Coord(inner), Coord(end))); };
	bool const rear_first = !rail.IsBackward;
	return(Rail_Reaches(engine, rear_first, cells.front(), outward(cells[1], cells.front()), platform)
		|| Rail_Reaches(engine, !rear_first, cells.back(), outward(cells[cells.size() - 2], cells.back()), platform));
}


// Finds the nearest place where the whole train stands off the given ways and can go on to a platform. A place with a
// free cell between the train and those ways is preferred.
static bool Find_Siding(UnitClass * engine, Cell const & platform, std::vector<Cell> const & held, std::vector<Cell> const & ways, RailTrip & siding)
{
	std::vector<Cell> cells = Rail_Train_Cells(engine);
	std::set<std::pair<int, int>> seen;
	for (Cell const & cell : cells) {
		seen.insert({ cell.X, cell.Y });
	}
	bool found = false;
	for (std::size_t index = 0; index < cells.size() && index < SIDING_CELLS_MAX; index++) {
		Cell const cell = cells[index];
		for (int y = -1; y <= 1; y++) {
			for (int x = -1; x <= 1; x++) {
				Cell const next((short)(cell.X + x), (short)(cell.Y + y));
				if (Map.In_Radar(next) && Rail_Is_Track(Map[next]) && Rail_Path_Allows_Step(nullptr, cell, next)
					&& seen.insert({ next.X, next.Y }).second) {
					cells.push_back(next);
				}
			}
		}
		if (std::find(ways.begin(), ways.end(), cell) != ways.end()) {
			continue;
		}
		RailTrip rail;
		{
			RailClosure const closure(held);
			if (!Rail_Trip(engine, cell, rail)) {
				continue;
			}
		}
		if (!rail.IsComplete || Rail_Cells_Meet(rail.Cells, held)) {
			continue;
		}
		int const clearance = Clearance(rail.Final, ways);
		if (clearance == 0 || (found && clearance < SIDING_CLEARANCE) || !Leads_On(engine, rail, platform)) {
			continue;
		}
		siding = rail;
		found = true;
		if (clearance >= SIDING_CLEARANCE) {
			break;
		}
	}
	return(found);
}


// Sends the train to its next station when the way there is free of other trains. When a standing shuttle train is in
// the way, the train clears the track that one needs, or stays where it is if it already does.
static bool Depart(UnitClass * engine, ShuttleData & data)
{
	std::vector<StationTrip> trips = Station_Trips(engine, data, false);
	if (trips.empty()) {
		return(false);
	}

	std::vector<Cell> held;
	std::vector<UnitClass *> blockers;
	for (UnitClass * train : Rail_Trains()) {
		if (train == engine) {
			continue;
		}
		std::vector<Cell> const cells = Rail_Held_Cells(train);
		held.insert(held.end(), cells.begin(), cells.end());
		if (Rail_Cells_Meet(trips.front().Rail.Cells, cells)) {
			blockers.push_back(train);
		}
	}
	Cell const platform = trips.front().Platform;
	if (Keep_Off(engine, trips.front(), held)) {
		Start(engine, data, trips.front());
		return(true);
	}

	std::vector<Cell> const body = Rail_Train_Cells(engine);
	std::vector<Cell> ways;
	bool clear = true;
	bool known = true;
	for (UnitClass * train : blockers) {
		if (train->NavCom != nullptr || train->Locomotion->Is_Moving()) {
			return(false);
		}
		std::vector<StationTrip> next;
		if (Runs_Trips(train)) {
			next = Station_Trips(train, Shuttles().Fetch(train), true);
		}
		if (next.empty()) {
			known = false;
			break;
		}
		ways.insert(ways.end(), next.front().Rail.Cells.begin(), next.front().Rail.Cells.end());
		clear = Keep_Off(train, next.front(), body) && clear;
	}
	if (known) {
		if (clear) {
			return(false);
		}
		RailTrip siding;
		if (Find_Siding(engine, platform, held, ways, siding)) {
			data.Heading = CELL_NONE;
			Start(engine, data, siding);
			return(true);
		}
	}

	// Nowhere to let the other train pass: any other station with a free way will do.
	for (std::size_t index = 1; index < trips.size(); index++) {
		if (Keep_Off(engine, trips[index], held)) {
			Start(engine, data, trips[index]);
			return(true);
		}
	}
	return(false);
}


static TechnoClass * Create_Named(std::string const & name, HouseClass * house)
{
	InfantryType const soldier = InfantryTypeClass::From_Name(name.c_str());
	if (soldier != INFANTRY_NONE) {
		return((TechnoClass *)InfantryTypes[soldier]->Create_One_Of(house));
	}
	UnitType const vehicle = UnitTypeClass::From_Name(name.c_str());
	if (vehicle != UNIT_NONE) {
		return((TechnoClass *)UnitTypes[vehicle]->Create_One_Of(house));
	}
	return(nullptr);
}


// Puts a delivered soldier or vehicle on clear ground beside the track, or deletes it when there is none.
static bool Unload(TechnoClass * techno, Cell const & platform)
{
	TechnoTypeClass const * type = techno->Techno_Type_Class();
	Cell const cell = Map.Nearby_Location(platform, type->Speed, -1, type->MZone, false, Point2D(1, 1), true, true, false, true, platform);
	Coord coord = COORD_NONE;
	if (cell != CELL_NONE) {
		coord = Coord(cell, 0);
		if (techno->RTTI == RTTI_INFANTRY) {
			coord = Map[cell].Closest_Free_Spot(coord, false);
		}
	}
	ScenarioInit++;
	bool const placed = coord != COORD_NONE && techno->Unlimbo(coord, DIR_S);
	ScenarioInit--;
	if (!placed) {
		delete techno;
		return(false);
	}
	techno->Assign_Mission(MISSION_GUARD);
	return(true);
}


static void Deliver(UnitClass * engine, BuildingClass * station, Cell const & platform)
{
	HouseClass * owner = station->House;
	if (owner->Class->IsMultiplayPassive || (!engine->House->Class->IsMultiplayPassive && !engine->House->Is_Ally(owner))) {
		return;
	}
	StationTypeData const * data = Station_Data(station);
	if (data->Money > 0) {
		owner->Refund_Money(data->Money, INCOME_BUILDING_CASH);
	}

	bool landed = false;
	std::size_t start = 0;
	while (start < data->Units.size()) {
		std::size_t const comma = std::min(data->Units.find(',', start), data->Units.size());
		std::string name = data->Units.substr(start, comma - start);
		name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
		start = comma + 1;
		TechnoClass * techno = name.empty() ? nullptr : Create_Named(name, owner);
		if (techno != nullptr && Unload(techno, platform)) {
			landed = true;
		}
	}
	if (landed && owner == PlayerPtr) {
		Speak(VOX_REINFORCEMENTS);
	}
}


/// <summary>
/// Runs the trips of a train engine whose type sets Ext.RailShuttle=yes: waits at a station, drives to the next one
/// and hands over the delivery there. A train stopped on its way sets out again later without a delivery. Does
/// nothing for other vehicles, for the engine of a human player and for one that belongs to a team.
/// </summary>
void Rail_Station_AI(UnitClass * unit)
{
	if (!unit->IsActive || unit->IsInLimbo || !unit->Class->IsTrain || Is_Trailer(unit)) {
		return;
	}
	if (!Runs_Trips(unit)) {
		return;
	}
	if (unit->NavCom != nullptr || Rail_Reverse_Holds_Drive(unit) || unit->Locomotion->Is_Moving()) {
		return;
	}

	ShuttleData & data = Shuttles().Fetch(unit);
	if (data.IsTravelling) {
		data.IsTravelling = false;
		if (Cell_Distance(unit->PositionCoord.As_Cell(), data.Stop) > ARRIVAL_CELLS) {
			data.DepartFrame = Frame + RETRY_FRAMES;
			return;
		}
		if (data.Heading == CELL_NONE) {
			data.DepartFrame = Frame + Rail_Portal_Wait(unit, RETRY_FRAMES);
			if (Rail_Portal_Unload_Cell(unit) == CELL_NONE && Rail_Portal_Is_At_End(unit)) {
				Rail_Portal_Arrive(unit);
			}
			return;
		}
		data.Visited.erase(std::remove(data.Visited.begin(), data.Visited.end(), data.Heading), data.Visited.end());
		data.Visited.push_back(data.Heading);
		Rail_Portal_Arrive(unit);
		ShuttleTypeData const * type = Shuttle_Types().Find(unit->Class);
		data.DepartFrame = Frame + Rail_Portal_Stop_Time(unit, type != nullptr ? type->StopTime : ShuttleTypeData().StopTime);
		for (BuildingClass * station : Stations()) {
			if (station->PositionCoord.As_Cell() == data.Heading) {
				Deliver(unit, station, data.Platform);
				break;
			}
		}
		return;
	}
	if (Rail_Portal_Unloads(unit)) {
		data.DepartFrame = std::max(data.DepartFrame, Frame + UNLOADED_FRAMES);
		return;
	}
	Cell const unload = Rail_Portal_Unload_Cell(unit);
	std::vector<Cell> near_unload = unload != CELL_NONE && Visit_Rank(data, unload) == 0 ? Rail_Station_Track_Near(unload) : std::vector<Cell>();
	near_unload.resize(std::min<std::size_t>(near_unload.size(), 1));
	if (Rail_Cells_Meet(Rail_Train_Cells(unit), near_unload)) {
		// The train has come out of the tunnel right at the place.
		data.Visited.push_back(unload);
		Rail_Portal_Arrive(unit);
		return;
	}
	if (Frame >= data.DepartFrame && Rail_Portal_Is_Train(unit) && Station_Trips(unit, data, true).empty()) {
		data.DepartFrame = Frame + Rail_Portal_Send(unit);
		return;
	}
	if (Frame >= data.DepartFrame && !Depart(unit, data)) {
		data.DepartFrame = Frame + RETRY_FRAMES;
	}
}


std::vector<Cell> Rail_Station_Platforms(void)
{
	std::vector<Cell> cells;
	for (BuildingClass const * station : Stations()) {
		std::vector<Cell> const own = Platform_Cells(station);
		cells.insert(cells.end(), own.begin(), own.end());
	}
	return(cells);
}


bool Rail_Station_Was_Served(UnitClass const * engine)
{
	ShuttleData const * data = Shuttles().Find(engine);
	return(data != nullptr && !data->Visited.empty());
}


void Rail_Station_Drive(UnitClass * engine, RailTrip const & trip)
{
	ShuttleData & data = Shuttles().Fetch(engine);
	data.Heading = CELL_NONE;
	Start(engine, data, trip);
}


void Rail_Station_Object_Destroyed(AbstractClass const * object)
{
	Station_Types().Remove(object);
	Shuttle_Types().Remove(object);
	Shuttles().Remove(object);
}


void Rail_Station_Serialize(SaveStreamClass & stream)
{
	Station_Types().Serialize(stream, [](SaveStreamClass & s, StationTypeData & data) {
		s.Serialize(data.IsStation);
		s.Serialize(data.Range);
		s.Serialize(data.Money);
		s.Serialize(data.Units);
	});
	Shuttle_Types().Serialize(stream, [](SaveStreamClass & s, ShuttleTypeData & data) {
		s.Serialize(data.IsShuttle);
		s.Serialize(data.StopTime);
	});
	Shuttles().Serialize(stream, [](SaveStreamClass & s, ShuttleData & data) {
		s.Serialize(data.IsTravelling);
		int count = (int)data.Visited.size();
		s.Serialize(count);
		if (s.Is_Loading() && !s.Reserve(data.Visited, count)) {
			return;
		}
		for (Cell & cell : data.Visited) {
			s.Serialize(cell);
		}
		s.Serialize(data.Heading);
		s.Serialize(data.Platform);
		s.Serialize(data.Stop);
		s.Serialize(data.DepartFrame);
	});
}


void Rail_Station_Post_Load(void)
{
	Station_Types().Reindex();
	Shuttle_Types().Reindex();
	Shuttles().Reindex();
}
