/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/rail_portal.h"

#include "_map.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "drive.h"
#include "fork/fork.h"
#include "fork/light_bridge.h"
#include "fork/rail_cargo.h"
#include "fork/rail_path.h"
#include "fork/rail_reverse.h"
#include "fork/rail_station.h"
#include "fork/rail_traffic.h"
#include "fork/rail_train.h"
#include "fork/railway.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "inline.h"
#include "savestream.h"
#include "scenario.h"
#include "tube.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>


// Frames between two looks of a portal, or of a train without a free way, at the track.
static constexpr int CHECK_FRAMES = 30;

// Cells between the building and the tunnel under it.
static constexpr int TUNNEL_CELLS = 2;

// Track cells a search visits at most.
static constexpr std::size_t WALK_CELLS_MAX = 8192;

// Cells before a tunnel mouth within which a portal takes over a train, before the engine slows down for the mouth.
static constexpr std::size_t APPROACH_CELLS = 4;

// Frames between two soldiers getting out of the same car, and those after which a train without room for them leaves.
static constexpr int UNLOAD_FRAMES = 12;
static constexpr int UNLOAD_FRAMES_MAX = 450;

// Leptons between the points of the line the cars are left on.
static constexpr int TRAIL_STEP = 64;


struct PortalTypeData
{
	bool IsPortal = false;
	int Interval = 900;
	int Wait = 225;

	// Comma-separated names of the vehicle types of a train, the engine's first.
	std::string Train;
};


struct PortalData
{
	int NextFrame = 0;

	// Whether a train of this portal was on the map at the last look.
	bool IsTrainOut = false;

	// Whether the last train came back without having reached a station.
	bool IsHeld = false;

	// What the map sets for this portal alone; an empty train or a number below 0 leaves it to the type.
	std::string Train;
	int Interval = -1;
	int Wait = -1;
	bool IsBackward = false;
	int Side = -1;
	int Switch = -1;

	// The soldiers each train brings and where they get out; how many trains are sent in all, and were sent so far.
	std::string Cargo;
	Cell Unload = CELL_NONE;
	int Count = -1;
	int Sent = 0;
};


struct PortalTrainData
{
	// The cell of the portal building the train came from.
	Cell Home = CELL_NONE;

	// The cell of the portal building it leaves through, or CELL_NONE before it is on its way there.
	Cell Leaving = CELL_NONE;

	// The last cells of its way there, the tunnel mouth last.
	std::vector<Cell> Approach;

	int Wait = 0;

	// Frames the train stops at a station, or below 0 when the map does not set it.
	int StopTime = -1;

	Cell Unload = CELL_NONE;

	// Whether soldiers are getting out, and the frame the last one did.
	bool IsUnloading = false;
	int UnloadFrame = 0;

	// Whether the train came out rear car first.
	bool IsBackward = false;

	// Whether the train has been to the end of the track to look for a way on.
	bool HasLooked = false;

	// Whether the train has just come out and the engine is yet to go on at the speed it came out with.
	bool IsRolling = false;
};


// A train on its way between a portal and the track outside.
struct PortalRunData
{
	bool IsOutward = false;

	// Whether the engine's front points away from the portal.
	bool IsFacingOut = false;

	// The track from the portal outwards.
	std::vector<Coord> Line;

	// Leptons from the portal to the engine's centre, and those at which the engine drives by itself.
	int Along = 0;
	int Release = 0;

	// Leptons from the portal to the tunnel mouth on the way out.
	int Mouth = 0;
};


static SideTable<PortalTypeData> & Types(void)
{
	static SideTable<PortalTypeData> * table = new SideTable<PortalTypeData>;
	return(*table);
}


static SideTable<PortalData> & Portals_Data(void)
{
	static SideTable<PortalData> * table = new SideTable<PortalData>;
	return(*table);
}


static SideTable<PortalTrainData> & Trains(void)
{
	static SideTable<PortalTrainData> * table = new SideTable<PortalTrainData>;
	return(*table);
}


static SideTable<PortalRunData> & Runs(void)
{
	static SideTable<PortalRunData> * table = new SideTable<PortalRunData>;
	return(*table);
}


void Rail_Portal_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("RailPortal"))
		&& !ini.Is_Present(name, FORK_INI_KEY("RailPortalTrain"))
		&& !ini.Is_Present(name, FORK_INI_KEY("RailPortalInterval"))
		&& !ini.Is_Present(name, FORK_INI_KEY("RailPortalWait"))) {
		return;
	}
	PortalTypeData & data = Types().Fetch(type);
	data.IsPortal = ini.Get_Bool(name, FORK_INI_KEY("RailPortal"), data.IsPortal);
	data.Interval = std::max(0, ini.Get_Int(name, FORK_INI_KEY("RailPortalInterval"), data.Interval));
	data.Wait = std::max(0, ini.Get_Int(name, FORK_INI_KEY("RailPortalWait"), data.Wait));
	char text[512];
	ini.Get_String(name, FORK_INI_KEY("RailPortalTrain"), data.Train.c_str(), text, sizeof(text));
	data.Train = text;
}


void Rail_Portal_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	PortalTypeData const * data = Types().Find(type);
	if (data == nullptr) {
		return;
	}
	crc(data->IsPortal);
	crc(data->Interval);
	crc(data->Wait);
	for (char const letter : data->Train) {
		crc((int)letter);
	}
}


static PortalTypeData const * Portal_Type(BuildingClass const * building)
{
	PortalTypeData const * data = Types().Find(building->Class);
	return(Railway_Enabled() && data != nullptr && data->IsPortal ? data : nullptr);
}


// What holds for one portal: the values of its type with those the map sets for it.
static PortalData Settings_Of(BuildingClass const * portal)
{
	PortalTypeData const * type = Portal_Type(portal);
	PortalData const * own = Portals_Data().Find(portal);
	PortalData settings = own != nullptr ? *own : PortalData();
	if (settings.Train.empty()) {
		settings.Train = type->Train;
	}
	if (settings.Interval < 0) {
		settings.Interval = type->Interval;
	}
	if (settings.Wait < 0) {
		settings.Wait = type->Wait;
	}
	return(settings);
}


static std::vector<BuildingClass *> Portals(void)
{
	std::vector<BuildingClass *> portals;
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (building->IsActive && !building->IsInLimbo && building->Strength > 0 && Portal_Type(building) != nullptr) {
			portals.push_back(building);
		}
	}
	return(portals);
}


void Rail_Portal_Read_Map(CCINIClass const & ini)
{
	for (BuildingClass const * portal : Portals()) {
		Cell const cell = portal->PositionCoord.As_Cell();
		char section[64];
		std::snprintf(section, sizeof(section), "Ext.RailPortal.%d.%d", (int)cell.X, (int)cell.Y);
		if (!ini.Is_Present(section)) {
			continue;
		}
		PortalData & data = Portals_Data().Fetch(portal);
		char text[512];
		ini.Get_String(section, FORK_INI_KEY("Train"), "", text, sizeof(text));
		data.Train = text;
		data.Interval = ini.Get_Int(section, FORK_INI_KEY("Interval"), -1);
		data.Wait = ini.Get_Int(section, FORK_INI_KEY("Wait"), -1);
		data.IsBackward = ini.Get_Bool(section, FORK_INI_KEY("Backward"), false);
		data.Side = ini.Get_Int(section, FORK_INI_KEY("Side"), -1);
		data.Switch = ini.Get_Int(section, FORK_INI_KEY("Switch"), -1);
		data.Count = ini.Get_Int(section, FORK_INI_KEY("Count"), -1);
		ini.Get_String(section, FORK_INI_KEY("Cargo"), "", text, sizeof(text));
		data.Cargo = text;
		ini.Get_String(section, FORK_INI_KEY("Unload"), "", text, sizeof(text));
		int x = 0;
		int y = 0;
		data.Unload = std::sscanf(text, "%d,%d", &x, &y) == 2 ? Cell((short)x, (short)y) : CELL_NONE;
	}
}


static BuildingClass * Portal_At(Cell const & cell)
{
	for (BuildingClass * portal : Portals()) {
		if (portal->PositionCoord.As_Cell() == cell) {
			return(portal);
		}
	}
	return(nullptr);
}


// A way through the tunnel under a portal, and the step of the tunnel the portal is at.
struct PortalTube
{
	TubeClass const * Tube;
	int Step;
};


// The ways through the tunnel nearest to a portal building, one for each direction it can be driven in.
static std::vector<PortalTube> Tubes_Of(BuildingClass const * portal)
{
	Cell const at = portal->PositionCoord.As_Cell();
	Cell spot = CELL_NONE;
	int least = (TUNNEL_CELLS + 1) * (TUNNEL_CELLS + 1);
	std::vector<PortalTube> found;
	for (int pass = 0; pass < 2; pass++) {
		for (int index = 0; index < Tubes.Count(); index++) {
			TubeClass const & tube = *Tubes[index];
			std::vector<Cell> const cells = Rail_Tube_Cells(tube);
			for (int step = 1; step < (int)tube.Dirs.size(); step++) {
				Coord coord(cells[step]);
				coord.Z = Rail_Tube_Height(tube, step);
				if (!Rail_Under_Cliff(coord)) {
					continue;
				}
				if (pass == 0) {
					int const dx = cells[step].X - at.X;
					int const dy = cells[step].Y - at.Y;
					if (dx * dx + dy * dy < least) {
						least = dx * dx + dy * dy;
						spot = cells[step];
					}
				} else if (cells[step] == spot) {
					found.push_back(PortalTube{ &tube, step });
					break;
				}
			}
		}
		if (spot == CELL_NONE) {
			break;
		}
	}
	return(found);
}


struct WalkStep
{
	Cell At;
	Cell Before;
	int Parent;
	TubeClass const * Tube;
};


static bool Can_Walk(Cell const & from, Cell const & to)
{
	if (!Map.In_Radar(to)) {
		return(false);
	}
	CellClass const & next = Map[to];
	if (!Rail_Is_Track(next) && next.Land_Type() != LAND_TUNNEL) {
		return(false);
	}
	CellClass const & here = Map[from];
	return(std::abs(here.Height - next.Height) <= 1 || Light_Bridge_Is_Rail_Deck(here, -1) || Light_Bridge_Is_Rail_Deck(next, -1));
}


// Every track cell a train gets to that comes from one cell and stands on another, the nearest first.
static std::vector<WalkStep> Walk(Cell const & before, Cell const & start)
{
	static int const around[8][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };
	std::vector<WalkStep> steps { WalkStep{ start, before, -1, nullptr } };
	std::set<std::tuple<int, int, int, int>> seen;
	auto const add = [&](Cell const & at, Cell const & last, int parent, TubeClass const * tube) {
		if (seen.insert({ at.X, at.Y, last.X, last.Y }).second) {
			steps.push_back(WalkStep{ at, last, parent, tube });
		}
	};
	for (std::size_t index = 0; index < steps.size() && index < WALK_CELLS_MAX; index++) {
		WalkStep const step = steps[index];
		int face = 0;
		while (face < 8 && (around[face][0] != step.At.X - step.Before.X || around[face][1] != step.At.Y - step.Before.Y)) {
			face++;
		}
		if (face == 8) {
			continue;
		}
		TubeClass const * tube = Map[step.At].Get_Tunnel();
		if (tube != nullptr && !tube->Dirs.empty() && (int)tube->EnterDir == face) {
			std::vector<Cell> const cells = Rail_Tube_Cells(*tube);
			add(cells.back(), cells[cells.size() - 2], (int)index, tube);
			continue;
		}
		for (int const turn : { 0, 1, 7 }) {
			int const * way = around[(face + turn) % 8];
			Cell const next((short)(step.At.X + way[0]), (short)(step.At.Y + way[1]));
			if (Can_Walk(step.At, next) && Rail_Path_Allows_Step(&step.Before, step.At, next)) {
				add(next, step.At, (int)index, nullptr);
			}
		}
	}
	return(steps);
}


// The step of a walk that comes to where the train is to go first: the place the map names, else a station or, failing
// that, a tunnel with another portal; -1 when none does.
static int Find_Goal(std::vector<WalkStep> const & walk, BuildingClass const * home)
{
	Cell const unload = Settings_Of(home).Unload;
	std::vector<Cell> const platforms = unload != CELL_NONE ? Rail_Station_Track_Near(unload) : Rail_Station_Platforms();
	for (std::size_t index = 1; index < walk.size(); index++) {
		if (std::find(platforms.begin(), platforms.end(), walk[index].At) != platforms.end()) {
			return((int)index);
		}
	}
	for (BuildingClass const * portal : Portals()) {
		if (portal == home) {
			continue;
		}
		std::vector<PortalTube> const tubes = Tubes_Of(portal);
		for (std::size_t index = 1; index < walk.size(); index++) {
			for (PortalTube const & way : tubes) {
				if (walk[index].Tube == way.Tube) {
					return((int)index);
				}
			}
		}
	}
	return(-1);
}


static int Steps_To(std::vector<WalkStep> const & walk, int index)
{
	int count = 0;
	for (; walk[index].Parent >= 0; index = walk[index].Parent) {
		count++;
	}
	return(count);
}


static int Find_End(std::vector<WalkStep> const & walk)
{
	int best = 0;
	int most = 0;
	for (std::size_t index = 0; index < walk.size(); index++) {
		int const count = Steps_To(walk, (int)index);
		if (count > most) {
			most = count;
			best = (int)index;
		}
	}
	return(best);
}


static std::vector<Cell> Cells_To(std::vector<WalkStep> const & walk, int index)
{
	std::vector<Cell> cells;
	for (; index >= 0; index = walk[index].Parent) {
		cells.push_back(walk[index].At);
		if (walk[index].Tube != nullptr) {
			std::vector<Cell> const inside = Rail_Tube_Cells(*walk[index].Tube);
			cells.insert(cells.end(), inside.rbegin() + 1, inside.rend() - 1);
		}
	}
	std::reverse(cells.begin(), cells.end());
	return(cells);
}


// Whether another train stands on or drives over one of the cells.
static bool Is_Taken(std::vector<Cell> const & cells, UnitClass const * engine)
{
	for (UnitClass * train : Rail_Trains()) {
		if (train != engine && Rail_Cells_Meet(cells, Rail_Held_Cells(train))) {
			return(true);
		}
	}
	return(false);
}


static Coord Line_Spot(std::vector<Coord> const & line, int along)
{
	int remaining = std::max(along, 0);
	for (std::size_t index = 1; index < line.size(); index++) {
		Coord const & from = line[index - 1];
		Coord const & to = line[index];
		int const length = Rail_Flat_Distance(from, to);
		if (length >= remaining && length > 0) {
			return(Coord(
				from.X + (to.X - from.X) * remaining / length,
				from.Y + (to.Y - from.Y) * remaining / length,
				from.Z + (to.Z - from.Z) * remaining / length));
		}
		remaining -= length;
	}
	return(line.back());
}


// The point of a run at a distance from the portal, on the track's centre line, with the facing of the track there.
static Coord Run_Spot(UnitClass * engine, PortalRunData const & run, int along, Dir256 & dir)
{
	Coord spot = Line_Spot(run.Line, along);
	Coord const inner = Line_Spot(run.Line, along - RAIL_HALF_WHEELBASE);
	Coord const outer = Line_Spot(run.Line, along + RAIL_HALF_WHEELBASE);
	dir = (run.IsFacingOut ? ::Direction(inner, outer) : ::Direction(outer, inner)).As_Dir256();
	if (!Rail_Under_Cliff(spot)) {
		int const z = spot.Z;
		Rail_Path_Snap(engine, spot, dir);
		spot.Z = Rail_Track_Height(spot, z);
	}
	return(spot);
}


// Leptons from the portal to the end of the train that is farther out.
static int Lead_Along(PortalRunData const & run, int length)
{
	return(run.IsFacingOut ? run.Along : run.Along + length);
}


// Leptons from the portal to a unit of the train; one that has not come out yet, or is back in, is at the portal.
static int Unit_Along(PortalRunData const & run, int behind_engine)
{
	return(std::max(run.IsFacingOut ? run.Along - behind_engine : run.Along + behind_engine, 0));
}


static void Place_Units(UnitClass * engine, std::vector<UnitClass *> const & train, PortalRunData const & run)
{
	std::vector<int> const offsets = Rail_Train_Offsets(train);
	for (std::size_t index = 0; index < train.size(); index++) {
		UnitClass * unit = train[index];
		Dir256 dir = DIR_N;
		Coord const spot = Run_Spot(engine, run, Unit_Along(run, offsets.front() - offsets[index]), dir);

		// Under the cliff the unit is off the map, as one is in a tunnel, so that it holds no cell on top of the cliff.
		if (Rail_Under_Cliff(spot)) {
			if (unit->IsDown) {
				unit->Mark(MARK_UP);
			}
			unit->PositionCoord = spot;
			unit->PrimaryFacing.Set(DirType(dir));
		} else if (!unit->IsDown) {
			unit->PositionCoord = spot;
			unit->PrimaryFacing.Set(DirType(dir));
			unit->Mark(MARK_DOWN);
		} else {
			Rail_Place_Unit(unit, spot, DirType(dir));
		}
	}
}


// Makes the vehicles of a train and puts them at the portal under the cliff.
static UnitClass * Create_Train(BuildingClass * portal, Coord const & at)
{
	std::string const names = Settings_Of(portal).Train;
	std::vector<UnitClass *> train;
	bool complete = true;
	for (std::size_t start = 0; start < names.size() && complete; ) {
		std::size_t const comma = std::min(names.find(',', start), names.size());
		std::string name = names.substr(start, comma - start);
		name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
		start = comma + 1;
		UnitType const type = UnitTypeClass::From_Name(name.c_str());
		UnitClass * unit = type != UNIT_NONE ? (UnitClass *)UnitTypes[type]->Create_One_Of(portal->House) : nullptr;
		if (unit == nullptr) {
			complete = false;
			break;
		}
		if (!train.empty()) {
			Couple_Trailer(train.back(), unit);
		}
		train.push_back(unit);
		ScenarioInit++;
		complete = unit->Unlimbo(at, DIR_N);
		ScenarioInit--;
	}
	if (!complete || train.empty() || !train.front()->Class->IsTrain || Rail_Train_Of(train.front()).size() != train.size()) {
		for (UnitClass * unit : train) {
			unit->Delete_Me();
		}
		return(nullptr);
	}
	for (UnitClass * unit : train) {
		unit->Assign_Mission(MISSION_GUARD);
	}
	return(train.front());
}


// Starts a train on the way out of the tunnel. Returns false when the track there is too short for it or taken.
static bool Launch(BuildingClass * portal, PortalTube const & way, std::vector<Cell> const & path)
{
	PortalRunData run;
	run.IsOutward = true;
	std::vector<Cell> cells = Rail_Tube_Cells(*way.Tube);
	cells.erase(cells.begin(), cells.begin() + way.Step);
	std::size_t const mouth = cells.size() - 1;
	for (std::size_t index = 0; index < cells.size(); index++) {
		Coord point(cells[index]);
		point.Z = Rail_Tube_Height(*way.Tube, way.Step + (int)index);
		run.Line.push_back(point);
		run.Mouth += index > 0 ? Rail_Flat_Distance(run.Line[index - 1], point) : 0;
	}
	for (std::size_t index = 1; index < path.size(); index++) {
		cells.push_back(path[index]);
		Coord point(path[index]);
		point.Z = Rail_Track_Height(point, run.Line.back().Z);
		run.Line.push_back(point);
	}
	if (Is_Taken(cells, nullptr)) {
		return(false);
	}

	UnitClass * engine = Create_Train(portal, run.Line.front());
	if (engine == nullptr) {
		return(false);
	}
	std::vector<UnitClass *> const train = Rail_Train_Of(engine);
	PortalData const settings = Settings_Of(portal);
	int const length = Rail_Train_Offsets(train).front();
	run.IsFacingOut = !settings.IsBackward || !Rail_Reverse_Is_Allowed(engine);
	run.Along = run.IsFacingOut ? 0 : -length;

	// The engine drives on by itself from a cell where the whole train is on the line: behind the engine, or ahead of
	// it when the train comes out backward.
	int const needed = run.IsFacingOut ? length + CELL_LEPTON_W : CELL_LEPTON_W;
	int whole = 0;
	for (std::size_t index = 1; index < run.Line.size(); index++) {
		whole += Rail_Flat_Distance(run.Line[index - 1], run.Line[index]);
	}
	int along = 0;
	for (std::size_t index = 1; index < run.Line.size(); index++) {
		along += Rail_Flat_Distance(run.Line[index - 1], run.Line[index]);
		if (index > mouth + 1 && along >= needed && (run.IsFacingOut || along + length <= whole)) {
			run.Release = along;
			break;
		}
	}
	if (run.Release == 0) {
		for (UnitClass * unit : train) {
			unit->Delete_Me();
		}
		return(false);
	}

	PortalTrainData & data = Trains().Fetch(engine);
	data.Home = portal->PositionCoord.As_Cell();
	data.Wait = settings.Wait;
	data.Unload = settings.Unload;
	data.StopTime = Portals_Data().Fetch(portal).Wait;
	data.IsBackward = !run.IsFacingOut;
	RailTrip trip;
	trip.Stop = cells.back();
	trip.Cells = cells;
	Rail_Traffic_Hold(engine, trip);
	Rail_Cargo_Board(train, settings.Cargo);
	Portals_Data().Fetch(portal).Sent++;
	Runs().Fetch(engine) = run;
	Place_Units(engine, train, run);
	return(true);
}


/// <summary>
/// Sends the next train out of a portal once the interval since the last one is over, no train is in the way, and,
/// after a train that came back without reaching anything, a station or another portal can be reached again.
/// </summary>
void Rail_Portal_AI(BuildingClass * building)
{
	PortalTypeData const * type = Portal_Type(building);
	if (type == nullptr || !building->IsActive || building->IsInLimbo || building->Strength <= 0) {
		return;
	}
	PortalData & data = Portals_Data().Fetch(building);
	if (Frame < data.NextFrame) {
		return;
	}
	data.NextFrame = Frame + CHECK_FRAMES;

	bool out = false;
	Trains().For_Each([&](AbstractClass const *, PortalTrainData const & train) {
		out = out || train.Home == building->PositionCoord.As_Cell();
	});
	if (out) {
		data.IsTrainOut = true;
		return;
	}
	PortalData const settings = Settings_Of(building);
	if (data.IsTrainOut) {
		data.IsTrainOut = false;
		data.NextFrame = Frame + settings.Interval;
		return;
	}
	bool is_on = true;
	if (settings.Count >= 0 && settings.Sent >= settings.Count) {
		return;
	}
	if (settings.Switch >= 0 && (!Scen->Fetch_Local_Value(settings.Switch, is_on) || !is_on)) {
		return;
	}

	std::vector<PortalTube> tubes = Tubes_Of(building);
	if (settings.Side >= 0) {
		tubes.erase(std::remove_if(tubes.begin(), tubes.end(), [&](PortalTube const & way) {
			return((int)way.Tube->Dirs.back() != settings.Side);
		}), tubes.end());
	}
	std::vector<std::vector<WalkStep>> walks;
	for (PortalTube const & way : tubes) {
		std::vector<Cell> const cells = Rail_Tube_Cells(*way.Tube);
		walks.push_back(Walk(cells[cells.size() - 2], cells.back()));
	}
	for (std::size_t index = 0; index < tubes.size(); index++) {
		int const goal = Find_Goal(walks[index], building);
		if (goal < 0) {
			continue;
		}
		data.IsHeld = false;

		// A station may lie close to the tunnel, so the track behind it counts as room for the train too.
		int const end = Find_End(walks[index]);
		std::vector<Cell> path = Cells_To(walks[index], goal);
		std::vector<Cell> const whole = Cells_To(walks[index], end);
		if (whole.size() > path.size() && std::equal(path.begin(), path.end(), whole.begin())) {
			path = whole;
		}
		if (Launch(building, tubes[index], path)) {
			return;
		}
	}
	if (data.IsHeld) {
		return;
	}
	for (std::size_t index = 0; index < tubes.size(); index++) {
		if (Find_Goal(walks[index], building) < 0
			&& Launch(building, tubes[index], Cells_To(walks[index], Find_End(walks[index])))) {
			return;
		}
	}
}


bool Rail_Portal_Is_Train(UnitClass const * unit)
{
	return(Trains().Find(unit) != nullptr);
}


bool Rail_Portal_Moves(FootClass const * foot)
{
	return(Runs().Find(foot) != nullptr);
}


int Rail_Portal_Stop_Time(UnitClass const * engine, int standard)
{
	PortalTrainData const * data = Trains().Find(engine);
	return(data != nullptr && data->StopTime >= 0 ? data->StopTime : standard);
}


Cell Rail_Portal_Unload_Cell(UnitClass const * engine)
{
	PortalTrainData const * data = Trains().Find(engine);
	return(data != nullptr ? data->Unload : CELL_NONE);
}


void Rail_Portal_Arrive(UnitClass const * engine)
{
	PortalTrainData * data = Trains().Find(engine);
	if (data != nullptr) {
		data->IsUnloading = true;
		data->UnloadFrame = Frame;
	}
}


/// <summary>
/// Lets the soldiers of a portal's train get out where it stands, one from each car at a time. Returns whether some are
/// still to come; a train that finds no room for them for a while keeps them aboard.
/// </summary>
bool Rail_Portal_Unloads(UnitClass * engine)
{
	PortalTrainData * data = Trains().Find(engine);
	if (data == nullptr || !data->IsUnloading) {
		return(false);
	}
	std::vector<UnitClass *> const train = Rail_Train_Of(engine);
	if (!Rail_Cargo_Is_Aboard(train) || Frame > data->UnloadFrame + UNLOAD_FRAMES_MAX) {
		data->IsUnloading = false;
		return(false);
	}
	if (Frame >= data->UnloadFrame + UNLOAD_FRAMES && Frame % UNLOAD_FRAMES == 0 && Rail_Cargo_Step_Out(train) > 0) {
		data->UnloadFrame = Frame;
	}
	return(true);
}


bool Rail_Portal_Is_At_End(UnitClass const * engine)
{
	PortalTrainData const * data = Trains().Find(engine);
	return(data != nullptr && data->HasLooked && !Rail_Station_Was_Served(engine));
}


int Rail_Portal_Wait(UnitClass const * engine, int normal)
{
	PortalTrainData const * data = Trains().Find(engine);
	return(data != nullptr && data->HasLooked ? data->Wait : normal);
}


bool Rail_Portal_Opens(CellClass const & mouth, FootClass const * foot)
{
	TubeClass const * tube = mouth.Get_Tunnel();
	if (tube == nullptr || Trains().Find(foot) == nullptr) {
		return(false);
	}
	for (BuildingClass const * portal : Portals()) {
		for (PortalTube const & way : Tubes_Of(portal)) {
			if (way.Tube->Enter == tube->Enter) {
				return(true);
			}
		}
	}
	return(false);
}


/// <summary>
/// Takes over a train on its way to a portal when its leading end, the engine or the rear car of a train that backs up,
/// comes to the last cells before the mouth of that portal's tunnel. From then on the portal moves the train.
/// </summary>
void Rail_Portal_Enter(UnitClass * unit)
{
	PortalTrainData const * data = Trains().Find(unit);
	if (data == nullptr || data->Leaving == CELL_NONE || data->Approach.empty() || Runs().Find(unit) != nullptr
		|| unit->IsInLimbo || unit->NavCom == nullptr || unit->NavCom->Destination_Coord().As_Cell() != data->Approach.back()) {
		return;
	}
	std::vector<UnitClass *> const train = Rail_Train_Of(unit);
	BuildingClass const * portal = Portal_At(data->Leaving);
	if (train.empty() || portal == nullptr) {
		return;
	}
	bool const backward = Rail_Reverse_Holds_Drive(unit);
	UnitClass const * lead = backward ? train.back() : unit;
	std::vector<Cell> const & approach = data->Approach;
	auto const found = std::find(approach.begin(), approach.end(), lead->PositionCoord.As_Cell());
	if (found == approach.end() || Rail_Under_Cliff(lead->PositionCoord)) {
		return;
	}
	TubeClass const * tube = nullptr;
	int step = 0;
	for (PortalTube const & way : Tubes_Of(portal)) {
		if (way.Tube->Enter == approach.back()) {
			tube = way.Tube;
			step = way.Step;
		}
	}
	if (tube == nullptr) {
		return;
	}

	// The line runs from the portal to the leading end of the train and on along the train.
	PortalRunData run;
	run.IsFacingOut = backward;
	std::vector<Cell> const cells = Rail_Tube_Cells(*tube);
	for (int index = step; index > 0; index--) {
		Coord point(cells[index]);
		point.Z = Rail_Tube_Height(*tube, index);
		run.Line.push_back(point);
	}
	for (auto cell = approach.end() - 1; cell > found; --cell) {
		Coord point(*cell);
		point.Z = Rail_Track_Height(point, lead->PositionCoord.Z);
		run.Line.push_back(point);
	}
	std::vector<Coord> body = Rail_Train_Line(unit, train);
	if (backward) {
		std::reverse(body.begin(), body.end());
	}
	body.erase(body.begin(), std::find(body.begin(), body.end(), lead->PositionCoord));
	if (body.empty()) {
		return;
	}
	run.Line.push_back(body.front());
	for (std::size_t index = 1; index < run.Line.size(); index++) {
		run.Along += Rail_Flat_Distance(run.Line[index - 1], run.Line[index]);
	}
	run.Line.insert(run.Line.end(), body.begin() + 1, body.end());
	if (backward) {
		run.Along += Rail_Train_Length(unit);
	}

	// The engine lets go of the cell it is driving to.
	unit->Assign_Destination(nullptr);
	unit->Locomotion->Mark_All_Occupation_Bits(MARK_UP);
	unit->Stop_Driver();
	if (DriveLocomotionClass * drive = dynamic_cast<DriveLocomotionClass *>(unit->Locomotion.get())) {
		drive->Stop_Driver();
	}
	Runs().Fetch(unit) = run;
}


// Hands a train that is out of the tunnel over to its engine.
static void Release(UnitClass * engine, std::vector<UnitClass *> const & train)
{
	PortalRunData const run = *Runs().Find(engine);
	std::vector<Coord> line;
	int const rear = run.Along - Rail_Train_Offsets(train).front() - CELL_LEPTON_W;
	for (int along = run.Along + RAIL_HALF_WHEELBASE; along > rear; along -= TRAIL_STEP) {
		Dir256 dir = DIR_N;
		line.push_back(Run_Spot(engine, run, along, dir));
	}
	Dir256 dir = DIR_N;
	line.push_back(Run_Spot(engine, run, rear, dir));
	if (!run.IsFacingOut) {
		line.clear();
		int const last = run.Along + Rail_Train_Offsets(train).front() + CELL_LEPTON_W;
		for (int along = run.Along - RAIL_HALF_WHEELBASE; along < last; along += TRAIL_STEP) {
			line.push_back(Run_Spot(engine, run, along, dir));
		}
		line.push_back(Run_Spot(engine, run, last, dir));
	}
	Runs().Remove(engine);
	Rail_Set_Trails(train, line);
	Trains().Fetch(engine).IsRolling = true;
}


/// <summary>
/// Moves a train in or out of a portal by one frame. The units run along the line between the portal and the track
/// outside; those that have not come out yet, or are back in, stay at the portal under the cliff. A train that is
/// wholly back in is removed. Returns whether a portal moves the train.
/// </summary>
bool Rail_Portal_Move(UnitClass * unit)
{
	PortalRunData * run = Runs().Find(unit);
	if (run == nullptr) {
		PortalTrainData * data = Trains().Find(unit);
		if (data != nullptr && data->IsRolling && Rail_Reverse_Roll(unit)) {
			data->IsRolling = false;
		}
		if (data != nullptr && data->IsRolling && unit->Speed > 0) {
			data->IsRolling = false;
			unit->Set_Speed(1);
		}
		return(false);
	}
	std::vector<UnitClass *> const train = Rail_Train_Of(unit);
	if (train.empty() || !unit->IsActive || unit->IsInLimbo) {
		Runs().Remove(unit);
		return(false);
	}

	int const speed = std::max(1, (int)(unit->Get_Max_Speed() * unit->House->GroundspeedBias * unit->SpeedBias));
	if (run->IsOutward) {
		int const front = Lead_Along(*run, Rail_Train_Length(unit)) + RAIL_HALF_WHEELBASE;
		Coord const nose = Line_Spot(run->Line, front);
		Coord const next = Line_Spot(run->Line, front + speed);
		if (nose.As_Cell() != next.As_Cell() && front + speed > run->Mouth - CELL_LEPTON_W / 2
			&& unit->Can_Enter_Cell(&Map[next.As_Cell()]) != MOVE_OK) {
			return(true);
		}
		run->Along = std::min(run->Along + speed, run->Release);
		Place_Units(unit, train, *run);
		if (run->Along >= run->Release) {
			Release(unit, train);
			return(false);
		}
		return(true);
	}

	run->Along -= speed;
	int const length = Rail_Train_Length(unit);
	if (std::max(run->Along, run->IsFacingOut ? run->Along - length : run->Along + length) > 0) {
		Place_Units(unit, train, *run);
		return(true);
	}

	PortalTrainData const data = *Trains().Find(unit);
	BuildingClass const * portal = Portal_At(data.Leaving);
	if (portal != nullptr && data.Leaving == data.Home && !Rail_Station_Was_Served(unit)) {
		Portals_Data().Fetch(portal).IsHeld = true;
	}
	Trains().Remove(unit);
	Runs().Remove(unit);
	for (UnitClass * gone : train) {
		if (gone->IsDown) {
			gone->Mark(MARK_UP);
		}
		gone->Delete_Me();
	}
	return(true);
}


// Works out the drive to the mouth of a portal's tunnel, and the last cells of the way there. Returns false when the
// train cannot get there or would not come in the way the tunnel runs.
static bool Portal_Trip(UnitClass * engine, BuildingClass const * portal, RailTrip & trip, std::vector<Cell> & approach)
{
	for (PortalTube const & way : Tubes_Of(portal)) {
		RailTrip found;
		if (!Rail_Trip(engine, way.Tube->Enter, found) || (!trip.Cells.empty() && found.Cells.size() >= trip.Cells.size())) {
			continue;
		}
		auto const mouth = std::find(found.Cells.begin(), found.Cells.end(), way.Tube->Enter);
		if (mouth == found.Cells.end() || mouth == found.Cells.begin()
			|| Adjacent_Cell(*(mouth - 1), way.Tube->EnterDir) != *mouth) {
			continue;
		}
		trip = found;
		std::size_t const count = std::min(APPROACH_CELLS, (std::size_t)(mouth - found.Cells.begin()) + 1);
		approach.assign(mouth + 1 - count, mouth + 1);
	}
	return(!trip.Cells.empty());
}


/// <summary>
/// Sends a portal's train that has no more stations to call at on its way: through another portal, or back through its
/// own. One that has reached nothing yet first drives to the end of the track and waits there. Returns the frames until
/// it should be asked again.
/// </summary>
int Rail_Portal_Send(UnitClass * engine)
{
	PortalTrainData * data = Trains().Find(engine);
	if (data == nullptr) {
		return(CHECK_FRAMES);
	}

	RailTrip best;
	std::vector<Cell> approach;
	Cell leaving = CELL_NONE;
	for (BuildingClass const * portal : Portals()) {
		Cell const cell = portal->PositionCoord.As_Cell();
		RailTrip trip;
		std::vector<Cell> last;
		if (cell != data->Home && Portal_Trip(engine, portal, trip, last)
			&& (leaving == CELL_NONE || trip.Cells.size() < best.Cells.size())) {
			best = trip;
			approach = last;
			leaving = cell;
		}
	}

	if (leaving == CELL_NONE && !data->HasLooked && !Rail_Station_Was_Served(engine)) {
		std::vector<Cell> const body = Rail_Train_Cells(engine);
		if (body.size() >= 2) {
			// A train that backs up needs room for all of it past the cell its engine is sent to.
			std::size_t const last = body.size() - 1;
			std::vector<WalkStep> const walk = data->IsBackward ? Walk(body[last - 1], body[last]) : Walk(body[1], body[0]);
			for (int index = Find_End(walk); index > 0; index = walk[index].Parent) {
				RailTrip trip;
				if (walk[index].Tube == nullptr && Rail_Trip(engine, walk[index].At, trip)
					&& trip.IsBackward == data->IsBackward && (!trip.IsBackward || trip.IsComplete)) {
					if (Is_Taken(trip.Cells, engine)) {
						return(CHECK_FRAMES);
					}
					data->HasLooked = true;
					Rail_Station_Drive(engine, trip);
					return(0);
				}
			}
		}
		data->HasLooked = true;
		return(data->Wait);
	}

	if (leaving == CELL_NONE) {
		BuildingClass const * home = Portal_At(data->Home);
		if (home == nullptr || !Portal_Trip(engine, home, best, approach)) {
			return(CHECK_FRAMES);
		}
		leaving = data->Home;
	}
	if (Is_Taken(best.Cells, engine)) {
		return(CHECK_FRAMES);
	}
	data->Leaving = leaving;
	data->Approach = approach;
	Rail_Station_Drive(engine, best);
	return(0);
}


void Rail_Portal_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Portals_Data().Remove(object);
	Trains().Remove(object);
	Runs().Remove(object);
}


void Rail_Portal_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, PortalTypeData & data) {
		s.Serialize(data.IsPortal);
		s.Serialize(data.Interval);
		s.Serialize(data.Wait);
		s.Serialize(data.Train);
	});
	Portals_Data().Serialize(stream, [](SaveStreamClass & s, PortalData & data) {
		s.Serialize(data.NextFrame);
		s.Serialize(data.IsTrainOut);
		s.Serialize(data.IsHeld);
		s.Serialize(data.Train);
		s.Serialize(data.Interval);
		s.Serialize(data.Wait);
		s.Serialize(data.IsBackward);
		s.Serialize(data.Side);
		s.Serialize(data.Switch);
		s.Serialize(data.Cargo);
		s.Serialize(data.Unload);
		s.Serialize(data.Count);
		s.Serialize(data.Sent);
	});
	Trains().Serialize(stream, [](SaveStreamClass & s, PortalTrainData & data) {
		s.Serialize(data.Home);
		s.Serialize(data.Leaving);
		int count = (int)data.Approach.size();
		s.Serialize(count);
		if (s.Is_Loading() && !s.Reserve(data.Approach, count)) {
			return;
		}
		for (Cell & cell : data.Approach) {
			s.Serialize(cell);
		}
		s.Serialize(data.Wait);
		s.Serialize(data.StopTime);
		s.Serialize(data.Unload);
		s.Serialize(data.IsUnloading);
		s.Serialize(data.UnloadFrame);
		s.Serialize(data.IsBackward);
		s.Serialize(data.HasLooked);
		s.Serialize(data.IsRolling);
	});
	Runs().Serialize(stream, [](SaveStreamClass & s, PortalRunData & data) {
		s.Serialize(data.IsOutward);
		s.Serialize(data.IsFacingOut);
		int count = (int)data.Line.size();
		s.Serialize(count);
		if (s.Is_Loading() && !s.Reserve(data.Line, count)) {
			return;
		}
		for (Coord & point : data.Line) {
			s.Serialize(point);
		}
		s.Serialize(data.Along);
		s.Serialize(data.Release);
		s.Serialize(data.Mouth);
	});
}


void Rail_Portal_Post_Load(void)
{
	Types().Reindex();
	Portals_Data().Reindex();
	Trains().Reindex();
	Runs().Reindex();
}
