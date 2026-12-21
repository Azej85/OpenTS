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
#include "fork/rail_reverse.h"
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
#include <string>
#include <vector>


// Frames before a train that found no way, or was stopped on it, tries again.
static constexpr int RETRY_FRAMES = 90;

// Cells between the engine and its stopping place within which the train counts as arrived.
static constexpr int ARRIVAL_CELLS = 1;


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

	// The station the train drives to.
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
	return(data != nullptr && data->IsStation ? data : nullptr);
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


// The track cells within a station's reach, the nearest to the middle of its foundation first.
static std::vector<Cell> Platform_Cells(BuildingClass const * station)
{
	Cell const origin = station->PositionCoord.As_Cell();
	int const width = station->Class->Width();
	int const height = station->Class->Height();
	int const range = Station_Data(station)->Range;

	std::vector<Cell> cells;
	for (int y = -range; y < height + range; y++) {
		for (int x = -range; x < width + range; x++) {
			Cell const cell((short)(origin.X + x), (short)(origin.Y + y));
			if (Map.In_Radar(cell) && Map[cell].Land_Type() == LAND_RAILROAD) {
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
		if (!Map.In_Radar(next) || Map[next].Land_Type() != LAND_RAILROAD) {
			break;
		}
		cell = next;
	}
	return(cell);
}


// How long ago the train was at a station: 0 when never, then 1 for the oldest visit and more for later ones.
static int Visit_Rank(ShuttleData const & data, BuildingClass const * station)
{
	auto const found = std::find(data.Visited.begin(), data.Visited.end(), station->PositionCoord.As_Cell());
	return(found == data.Visited.end() ? 0 : (int)(found - data.Visited.begin()) + 1);
}


// Sends the train to the station it can reach and has not been at for the longest time, in map order among new ones.
static bool Depart(UnitClass * engine, ShuttleData & data)
{
	std::vector<BuildingClass *> stations = Stations();
	std::stable_sort(stations.begin(), stations.end(), [&](BuildingClass const * left, BuildingClass const * right) {
		return(Visit_Rank(data, left) < Visit_Rank(data, right));
	});

	for (BuildingClass const * station : stations) {
		for (Cell const & platform : Platform_Cells(station)) {
			bool backward = false;
			std::vector<Cell> const route = Rail_Route(engine, platform, backward);
			if (route.size() < 2) {
				continue;
			}
			Cell const stop = Engine_Cell(engine, platform, route, backward);
			if (Cell_Distance(engine->PositionCoord.As_Cell(), stop) <= ARRIVAL_CELLS) {
				break;
			}
			data.Heading = station->PositionCoord.As_Cell();
			data.Platform = platform;
			data.Stop = stop;
			data.IsTravelling = true;
			engine->Assign_Mission(MISSION_MOVE);
			engine->Assign_Destination(&Map[stop]);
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
	ShuttleTypeData const * type = Shuttle_Types().Find(unit->Class);
	if (type == nullptr || !type->IsShuttle || unit->House->Is_Human_Player() || unit->Team != nullptr) {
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
		data.Visited.erase(std::remove(data.Visited.begin(), data.Visited.end(), data.Heading), data.Visited.end());
		data.Visited.push_back(data.Heading);
		data.DepartFrame = Frame + type->StopTime;
		for (BuildingClass * station : Stations()) {
			if (station->PositionCoord.As_Cell() == data.Heading) {
				Deliver(unit, station, data.Platform);
				break;
			}
		}
		return;
	}
	if (Frame >= data.DepartFrame && !Depart(unit, data)) {
		data.DepartFrame = Frame + RETRY_FRAMES;
	}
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
