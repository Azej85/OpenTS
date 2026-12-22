/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/rail_reverse.h"

#include "_astar.h"
#include "_map.h"
#include "astar.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/railway.h"
#include "fork/light_bridge.h"
#include "fork/rail_path.h"
#include "fork/rail_portal.h"
#include "fork/rail_traffic.h"
#include "fork/rail_train.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "inline.h"
#include "savestream.h"
#include "tube.h"
#include "tube.hh"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cmath>
#include <vector>


// Frames a reversing train waits for a blocked cell before it gives up.
static constexpr int BLOCKED_FRAMES_MAX = 150;

// Frames from standing to full speed.
static constexpr int ACCELERATION_FRAMES = 30;

// Marks a cell of a route that lies on the ground, where the ground gives the height.
static constexpr int ON_GROUND = -1;


struct ReverseTypeData
{
	bool CanReverse = false;
};


struct ReverseUnitData
{
	// The cell the engine was sent to.
	Cell Destination;

	// Cells from the rear car's cell to the destination.
	std::vector<Cell> Route;
	int Next = 0;

	// The height of the track in each cell of the route inside a tunnel, ON_GROUND outside.
	std::vector<int> Heights;

	// The track the train stands on, from behind the engine (oldest) to the rear car's centre (newest).
	std::vector<Coord> Line;

	int Speed = 0;
	int Blocked = 0;

	// Leptons the rear car has run past the end of the route.
	int Overrun = 0;
};


static SideTable<ReverseTypeData> & Types(void)
{
	static SideTable<ReverseTypeData> * table = new SideTable<ReverseTypeData>;
	return(*table);
}


static SideTable<ReverseUnitData> & Units_Data(void)
{
	static SideTable<ReverseUnitData> * table = new SideTable<ReverseUnitData>;
	return(*table);
}


// The cells moving engines were sent to that lie behind them: such a train stops first, then backs up.
struct PendingData
{
	Cell Destination;
};


static SideTable<PendingData> & Pending(void)
{
	static SideTable<PendingData> * table = new SideTable<PendingData>;
	return(*table);
}


static bool Can_Reverse(UnitTypeClass const * type)
{
	ReverseTypeData const * data = Types().Find(type);
	return(Railway_Enabled() && data != nullptr && data->CanReverse);
}


bool Rail_Reverse_Is_Allowed(UnitClass const * engine)
{
	return(Can_Reverse(engine->Class));
}


void Rail_Reverse_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	if (ini.Is_Present(type->Name(), FORK_INI_KEY("Reverse"))) {
		Types().Fetch(type).CanReverse = ini.Get_Bool(type->Name(), FORK_INI_KEY("Reverse"), false);
	}
}


int Rail_Flat_Distance(Coord const & from, Coord const & to)
{
	return(Coord(to.X - from.X, to.Y - from.Y, 0).Length());
}


// The engine and its rail cars, front to rear. Empty when anything but rail cars is coupled.
std::vector<UnitClass *> Rail_Train_Of(UnitClass * engine)
{
	std::vector<UnitClass *> train { engine };
	for (UnitClass * car = engine->FollowingMe; car != nullptr; car = car->FollowingMe) {
		if (!Is_Rail_Car(car) || car->IsInLimbo || std::find(train.begin(), train.end(), car) != train.end()) {
			return(std::vector<UnitClass *>());
		}
		train.push_back(car);
	}
	return(train);
}


// Leptons along the train from the rear car's centre to each unit's centre, in train order (the rear car's is 0).
std::vector<int> Rail_Train_Offsets(std::vector<UnitClass *> const & train)
{
	std::vector<int> offsets(train.size(), 0);
	int along = 0;
	for (size_t index = train.size() - 1; index > 0; index--) {
		along += Rail_Car_Gap(train[index]) + Hitch_Offset(train[index - 1]);
		offsets[index - 1] = along;
	}
	return(offsets);
}


// Finds the point the given distance back along the line from its newest point; a short line yields its oldest.
static Coord Line_Point(std::vector<Coord> const & line, int distance)
{
	int remaining = std::max(distance, 0);
	for (size_t index = line.size() - 1; index > 0; index--) {
		Coord const & front = line[index];
		Coord const & back = line[index - 1];
		int const length = Rail_Flat_Distance(back, front);
		if (length >= remaining && length > 0) {
			return(Coord(
				front.X + (back.X - front.X) * remaining / length,
				front.Y + (back.Y - front.Y) * remaining / length,
				front.Z + (back.Z - front.Z) * remaining / length));
		}
		remaining -= length;
	}
	return(line.front());
}


// The points of the line between two distances back from its newest point, the farther one first.
static std::vector<Coord> Line_Part(std::vector<Coord> const & line, int closer, int farther)
{
	std::vector<Coord> part { Line_Point(line, farther) };
	int along = 0;
	for (size_t index = line.size() - 1; index > 0; index--) {
		along += Rail_Flat_Distance(line[index - 1], line[index]);
		if (along > closer && along < farther) {
			part.insert(part.begin() + 1, line[index - 1]);
		}
	}
	std::reverse(part.begin() + 1, part.end());
	part.push_back(Line_Point(line, closer));
	return(part);
}


// Ground more than one level above a train is the cliff over its tunnel.
bool Rail_Under_Cliff(Coord const & at)
{
	return(Map.Get_Height_GL(at) > at.Z + LEVEL_LEPTON_H);
}


// The height of a point on the track: a train on a bridge deck stays on it, and so does one in a tunnel.
int Rail_Track_Height(Coord const & at, int previous)
{
	CellClass const & cell = Map[at.As_Cell()];
	int const ground = Map.Get_Height_GL(at);
	int const above = previous - ground;
	if (above < -LEVEL_LEPTON_H) {
		return(previous);
	}
	if (above > LEVEL_LEPTON_H && (cell.IsUnderBridge || Light_Bridge_Up_On_Deck(cell, above))) {
		return(previous);
	}
	return(ground);
}


void Rail_Place_Unit(UnitClass * unit, Coord const & spot, DirType const & facing)
{
	if (spot.As_Cell() != unit->PositionCoord.As_Cell()) {
		unit->Mark(MARK_UP);
		unit->PositionCoord = spot;
		unit->Mark(MARK_DOWN);
	} else {
		bool const down = unit->IsDown;
		unit->IsDown = false;
		unit->PositionCoord = spot;
		unit->IsDown = down;
	}
	unit->PrimaryFacing.Set(facing);
}


// Puts every unit of the train on the line, each its offset back from the rear car, facing the engine's end.
static void Place_Train(UnitClass * engine, std::vector<UnitClass *> const & train, std::vector<Coord> const & line)
{
	std::vector<int> const offsets = Rail_Train_Offsets(train);
	for (size_t index = 0; index < train.size(); index++) {
		int const at = offsets[index];
		Coord spot = Line_Point(line, at);
		Coord const behind = Line_Point(line, std::max(at - RAIL_HALF_WHEELBASE, 0));
		Coord const ahead = Line_Point(line, at + RAIL_HALF_WHEELBASE);
		Dir256 dir = Rail_Flat_Distance(behind, ahead) > 0 ? ::Direction(behind, ahead).As_Dir256() : train[index]->PrimaryFacing.Current().As_Dir256();
		int const z = spot.Z;
		if (!Rail_Under_Cliff(spot)) {
			Rail_Path_Snap(engine, spot, dir);
		}
		spot.Z = z;
		Rail_Place_Unit(train[index], spot, DirType(dir));
	}
}


// The cells of a tunnel from its entrance to its exit.
std::vector<Cell> Rail_Tube_Cells(TubeClass const & tube)
{
	std::vector<Cell> cells { tube.Enter };
	for (FacingType const face : tube.Dirs) {
		cells.push_back(Adjacent_Cell(cells.back(), face));
	}
	return(cells);
}


int Rail_Tube_Height(TubeClass const & tube, int step)
{
	int const enter = Map.Get_Height_GL(Coord(tube.Enter));
	return(enter + (Map.Get_Height_GL(Coord(tube.Exit)) - enter) * step / std::max((int)tube.Dirs.size(), 1));
}


// Finds the tunnel that leads on from a cell in the way given, and the step of the tunnel the cell is.
static TubeType Find_Tube(Cell const & cell, DirType const & facing, int & step)
{
	for (int index = 0; index < Tubes.Count(); index++) {
		TubeClass const & tube = *Tubes[index];
		std::vector<Cell> const cells = Rail_Tube_Cells(tube);
		for (step = 0; step < (int)tube.Dirs.size(); step++) {
			int const turn = (signed char)(unsigned char)((int)DirType(tube.Dirs[step]).As_Dir256() - (int)facing.As_Dir256());
			if (cells[step] == cell && std::abs(turn) <= 32) {
				return((TubeType)index);
			}
		}
	}
	return(TUBE_NONE);
}


// The cells of a path found from a cell, the cell itself first. A path takes a tunnel in one step.
static std::vector<Cell> Route_Of(Cell from, PathStruct const * path)
{
	std::vector<Cell> route { from };
	if (path == nullptr) {
		return(route);
	}
	for (int index = 0; index < path->Length; index++) {
		FacingType const face = path->Command[index];
		if (face == FACING_COUNT) {
			TubeClass const * tube = Map[from].Get_Tunnel();
			if (tube == nullptr || tube->Dirs.empty()) {
				break;
			}
			std::vector<Cell> const cells = Rail_Tube_Cells(*tube);
			route.insert(route.end(), cells.begin() + 1, cells.end());
			from = cells.back();
			continue;
		}
		if (face == FACING_NONE) {
			break;
		}
		from = Adjacent_Cell(from, face);
		route.push_back(from);
	}
	return(route);
}


// Finds the route the train would take from a cell when facing the given way; empty when there is none.
static std::vector<Cell> Find_Route(UnitClass * engine, Cell const & from, DirType const & facing, Cell const & to)
{
	static FacingType moves[PATH_LENGTH_MAX + 1];
	FacingClass const saved = engine->PrimaryFacing;
	engine->PrimaryFacing.Set(facing);
	PathStruct const * path = Search.Find_Path(from, to, engine, moves, -1, MZONE_NONE, (AStarClass::ObstacleAvoidanceType)0);
	std::vector<Cell> route;
	if (path != nullptr && path->Length > 0) {
		route = Route_Of(from, path);
	}
	engine->PrimaryFacing = saved;
	return(route);
}


// Finds the route from where a unit of the train stands; one inside a tunnel first runs on to the end of it.
static std::vector<Cell> Find_Route_From(UnitClass * engine, UnitClass const * unit, DirType const & facing, Cell const & to)
{
	Coord const at = unit->PositionCoord;
	if (!Rail_Under_Cliff(at)) {
		return(Find_Route(engine, at.As_Cell(), facing, to));
	}
	int step = 0;
	TubeType const index = Find_Tube(at.As_Cell(), facing, step);
	if (index == TUBE_NONE) {
		return(std::vector<Cell>());
	}
	std::vector<Cell> const cells = Rail_Tube_Cells(*Tubes[index]);
	std::vector<Cell> route(cells.begin() + step, cells.end());
	if (route.back() == to) {
		return(route);
	}
	std::vector<Cell> const onward = Find_Route(engine, cells.back(), DirType(Tubes[index]->Dirs.back()), to);
	if (onward.empty()) {
		return(std::vector<Cell>());
	}
	route.insert(route.end(), onward.begin() + 1, onward.end());
	return(route);
}


// The heights of the cells a route takes through tunnels. The route starts under the cliff when its first unit is there.
static std::vector<int> Route_Heights(std::vector<Cell> const & route, bool starts_under)
{
	std::vector<int> heights(route.size(), ON_GROUND);
	for (size_t index = 0; index + 1 < route.size(); index++) {
		int step = 0;
		TubeType const found = Find_Tube(route[index], ::Direction(Coord(route[index]), Coord(route[index + 1])), step);
		if (found == TUBE_NONE || (step > 0 && !(starts_under && index == 0))) {
			continue;
		}
		int const steps = (int)Tubes[found]->Dirs.size();
		if (step == 0 && (index + steps >= route.size() || route[index + steps] != Tubes[found]->Exit)) {
			continue;
		}
		for (; step < steps && index < route.size(); step++, index++) {
			heights[index] = step == 0 ? ON_GROUND : Rail_Tube_Height(*Tubes[found], step);
		}
		index--;
	}
	return(heights);
}


// Hands an engine that stands inside a tunnel back to the tunnel, which carries it on to the end it faces.
static void Enter_Tube(UnitClass * engine)
{
	int step = 0;
	TubeType const index = Find_Tube(engine->PositionCoord.As_Cell(), engine->PrimaryFacing.Current(), step);
	if (index == TUBE_NONE) {
		return;
	}
	engine->Mark(MARK_UP);
	engine->Set_Tube(index);
	engine->CurrentTubeDir = step;
	engine->LastTubeCoord = Map[Rail_Tube_Cells(*Tubes[index])[step + 1]].Cell_Coord();
	engine->LastTubeCoord.Z = Rail_Tube_Height(*Tubes[index], step + 1);
}


// The cell of a point on the track. A diagonal track runs through the corners of its cells, so a point next to a
// corner counts in the track cell beside it rather than in the cell without track it may lie in.
static Cell Track_Cell(Coord const & coord)
{
	static constexpr int NEAR_CORNER = 12;
	static int const nudges[4][2] = { { -NEAR_CORNER, 0 }, { NEAR_CORNER, 0 }, { 0, -NEAR_CORNER }, { 0, NEAR_CORNER } };

	Cell const cell = coord.As_Cell();
	if (Rail_Is_Track(Map[cell])) {
		return(cell);
	}
	for (auto const & nudge : nudges) {
		Coord near_point = coord;
		near_point.X += nudge[0];
		near_point.Y += nudge[1];
		Cell const near_cell = near_point.As_Cell();
		if (Rail_Is_Track(Map[near_cell])) {
			return(near_cell);
		}
	}
	return(cell);
}


void Rail_Set_Trails(std::vector<UnitClass *> const & train, std::vector<Coord> const & line)
{
	std::vector<int> const offsets = Rail_Train_Offsets(train);
	for (size_t index = 0; index + 1 < train.size(); index++) {
		int const hitch = CELL_LEPTON_W + offsets[index] - Hitch_Offset(train[index]);
		// A trail runs from behind the car to the leader's hitch, the hitch last.
		std::vector<Coord> trail = Line_Part(line, offsets[index + 1], hitch);
		std::reverse(trail.begin(), trail.end());
		Set_Rail_Trail(train[index], trail);
	}
}


static void Stop_Reversing(UnitClass * engine, std::vector<UnitClass *> const & train)
{
	ReverseUnitData * data = Units_Data().Find(engine);
	if (data == nullptr) {
		return;
	}

	// The cars keep their places when the engine drives forward again: each follows the line it stands on.
	if (train.size() > 1 && data->Line.size() > 1) {
		// The rear car needs a trail behind it too, so the line goes on one cell past its centre.
		std::vector<Coord> line = data->Line;
		Coord const before = Line_Point(line, RAIL_HALF_WHEELBASE);
		DirType const onward = Rail_Flat_Distance(before, line.back()) > 0 ? ::Direction(before, line.back()) : train.back()->PrimaryFacing.Current().Right_180();
		line.push_back(Move_Coord(line.back(), onward, CELL_LEPTON_W));
		Rail_Set_Trails(train, line);
	}
	Units_Data().Remove(engine);
	if (engine->IsActive && !engine->IsInLimbo && engine->CurrentTube == TUBE_NONE && Rail_Under_Cliff(engine->PositionCoord)) {
		Enter_Tube(engine);
	}
}


// Builds the line the train stands on, from the engine to the rear car, close to the track between the units.
std::vector<Coord> Rail_Train_Line(UnitClass * engine, std::vector<UnitClass *> const & train)
{
	std::vector<Coord> line;
	Coord const front = Move_Coord(engine->PositionCoord, engine->PrimaryFacing.Current(), RAIL_HALF_WHEELBASE);
	line.push_back(front);
	Coord previous = front;
	for (UnitClass * unit : train) {
		Coord const at = unit->PositionCoord;
		for (int step = 1; step <= 4; step++) {
			Coord point(
				previous.X + (at.X - previous.X) * step / 4,
				previous.Y + (at.Y - previous.Y) * step / 4,
				previous.Z + (at.Z - previous.Z) * step / 4);
			if (step < 4 && !Rail_Under_Cliff(point)) {
				Dir256 dir = ::Direction(previous, at).As_Dir256();
				Rail_Path_Snap(engine, point, dir);
			}
			if (Rail_Flat_Distance(line.back(), point) > 0) {
				line.push_back(point);
			}
		}
		previous = at;
	}
	return(line);
}


/// <summary>
/// Returns the cells the train would pass when ordered to a destination. The way behind the train counts only for a
/// type with Ext.Reverse=yes and rail cars alone, and is taken when it is the only one or the shorter one; backward
/// is then set and the route starts at the rear car. Returns no cells when the train cannot get there.
/// </summary>
std::vector<Cell> Rail_Route(UnitClass * engine, Cell const & destination, bool & backward)
{
	backward = false;
	std::vector<Cell> const ahead = Find_Route_From(engine, engine, engine->PrimaryFacing.Current(), destination);
	std::vector<UnitClass *> const train = Rail_Train_Of(engine);
	if (train.empty() || !Can_Reverse(engine->Class)) {
		return(ahead);
	}
	UnitClass const * rear = train.back();
	std::vector<Cell> const behind = Find_Route_From(engine, rear, rear->PrimaryFacing.Current().Right_180(), destination);
	if (behind.empty() || (!ahead.empty() && ahead.size() <= behind.size())) {
		return(ahead);
	}
	backward = true;
	return(behind);
}


bool Rail_Reaches(UnitClass * engine, bool rear, Cell const & from, DirType const & facing, Cell const & to)
{
	if (rear && (!Can_Reverse(engine->Class) || Rail_Train_Of(engine).empty())) {
		return(false);
	}
	return(from == to || !Find_Route(engine, from, facing, to).empty());
}


bool Rail_Reverse_Roll(UnitClass * engine)
{
	ReverseUnitData * data = Units_Data().Find(engine);
	if (data == nullptr) {
		return(false);
	}

	// The speed is cut to the engine's own limit in the next step.
	data->Speed = engine->Get_Max_Speed();
	return(true);
}


std::vector<Cell> Rail_Train_Cells(UnitClass * engine)
{
	std::vector<Cell> cells;
	std::vector<UnitClass *> const train = Rail_Train_Of(engine);
	if (train.empty()) {
		// Cars without rail coupling: only the cells under the vehicles are known.
		for (UnitClass * unit = engine; unit != nullptr && cells.size() < 64; unit = unit->FollowingMe) {
			cells.push_back(unit->PositionCoord.As_Cell());
		}
		return(cells);
	}
	for (Coord const & point : Rail_Train_Line(engine, train)) {
		Cell const cell = Track_Cell(point);
		if (cells.empty() || cells.back() != cell) {
			cells.push_back(cell);
		}
	}
	return(cells);
}


int Rail_Train_Length(UnitClass * engine)
{
	std::vector<UnitClass *> const train = Rail_Train_Of(engine);
	return(train.empty() ? 0 : Rail_Train_Offsets(train).front());
}


/// <summary>
/// Takes a move order given to a vehicle and returns it unchanged. A standing train engine of a type with
/// Ext.Reverse=yes that has only rail cars coupled starts to back up when the order names a cell it reaches only
/// behind it, or by a shorter way behind it than ahead; the engine keeps the cell as its destination while its own
/// driving is held. A moving train is told to stop instead and backs up once it stands. Any order, a stop included, ends a reversing that is under way.
/// </summary>
AbstractClass * Rail_Reverse_Order(UnitClass * unit, AbstractClass * target)
{
	if (Rail_Portal_Moves(unit)) {
		return(unit->NavCom);
	}
	Rail_Traffic_Order(unit, target);
	if (Units_Data().Find(unit) != nullptr) {
		Stop_Reversing(unit, Rail_Train_Of(unit));
	}
	// The engine drops its destination itself when it comes to a stop; only a stop order given on the way cancels.
	if (target != nullptr || unit->Locomotion->Is_Moving_Now()) {
		Pending().Remove(unit);
	}
	if (target == nullptr || !unit->Class->IsTrain || !Can_Reverse(unit->Class) || Is_Trailer(unit) || unit->IsInLimbo) {
		return(target);
	}
	std::vector<UnitClass *> const train = Rail_Train_Of(unit);
	if (train.empty()) {
		return(target);
	}

	Cell const destination = target->Destination_Coord().As_Cell();
	UnitClass * rear = train.back();
	if (rear->PositionCoord.As_Cell() == destination) {
		return(target);
	}
	bool backward = false;
	std::vector<Cell> const behind = Rail_Route(unit, destination, backward);
	if (!backward) {
		return(target);
	}
	if (unit->CurrentTube == TUBE_NONE && unit->Locomotion->Is_Moving_Now()) {
		Pending().Fetch(unit).Destination = destination;
		return(nullptr);
	}

	ReverseUnitData & data = Units_Data().Fetch(unit);
	data.Destination = destination;
	data.Route = behind;
	data.Heights = Route_Heights(behind, Rail_Under_Cliff(rear->PositionCoord));
	data.Next = 1;
	data.Speed = 0;
	data.Blocked = 0;
	data.Overrun = 0;
	data.Line = Rail_Train_Line(unit, train);
	if (unit->CurrentTube != TUBE_NONE) {
		unit->Set_Tube(TUBE_NONE);
		unit->Stop_Driver();
		unit->Mark(MARK_DOWN);
	}
	return(target);
}




/// <summary>
/// Moves a reversing train by one frame: the rear car runs on along its route, then on along the track until the
/// engine stands in the cell it was sent to, and the rest of the train is pushed after it. Returns whether the
/// train is reversing.
/// </summary>
bool Rail_Reverse_AI(UnitClass * unit)
{
	Rail_Portal_Enter(unit);
	if (Rail_Portal_Move(unit)) {
		return(true);
	}
	if (PendingData const * pending = Pending().Find(unit)) {
		if (unit->Locomotion->Is_Moving_Now()) {
			return(false);
		}
		Cell const destination = pending->Destination;
		unit->Assign_Mission(MISSION_MOVE);
		unit->Assign_Destination(&Map[destination]);
	}

	ReverseUnitData * data = Units_Data().Find(unit);
	if (data == nullptr) {
		return(false);
	}
	std::vector<UnitClass *> const train = Rail_Train_Of(unit);
	if (train.empty() || !unit->IsActive || unit->IsInLimbo) {
		Stop_Reversing(unit, train);
		return(false);
	}

	int const full = std::max(1, (int)(unit->Get_Max_Speed() * unit->House->GroundspeedBias * unit->SpeedBias));
	data->Speed = std::min(full, data->Speed + std::max(1, full / ACCELERATION_FRAMES));

	Coord const head = data->Line.back();
	Coord const engine_at = unit->PositionCoord;
	Coord const goal = Coord(data->Destination);

	// The engine has arrived when it stands in its cell within one frame's run of the centre.
	if (engine_at.As_Cell() == data->Destination && Rail_Flat_Distance(engine_at, goal) <= data->Speed) {
		Stop_Reversing(unit, train);
		unit->Assign_Destination(nullptr);
		return(false);
	}

	// A train that runs past the end of its route into a tunnel goes on through it.
	if (data->Next >= (int)data->Route.size()) {
		TubeClass const * tube = Map[head.As_Cell()].Get_Tunnel();
		Coord const before = Line_Point(data->Line, RAIL_HALF_WHEELBASE);
		int step = 0;
		if (tube != nullptr && !tube->Dirs.empty() && !Rail_Under_Cliff(head) && Rail_Flat_Distance(before, head) > 0
			&& Find_Tube(head.As_Cell(), ::Direction(before, head), step) == (TubeType)Map[head.As_Cell()].Tube && step == 0) {
			data->Route = Rail_Tube_Cells(*tube);
			data->Heights = Route_Heights(data->Route, false);
			data->Next = 1;
		}
	}

	Coord target;
	bool on_route = data->Next < (int)data->Route.size();
	if (on_route) {
		target = Coord(data->Route[data->Next]);
	} else {
		Coord const before = Line_Point(data->Line, RAIL_HALF_WHEELBASE);
		target = Move_Coord(head, Rail_Flat_Distance(before, head) > 0 ? ::Direction(before, head) : train.back()->PrimaryFacing.Current().Right_180(), CELL_LEPTON_W);
	}

	int const left = Rail_Flat_Distance(head, target);
	int const run = std::min(data->Speed, std::max(left, 1));
	Coord next = head;
	if (left > 0) {
		next.X += (target.X - head.X) * run / left;
		next.Y += (target.Y - head.Y) * run / left;
	}
	Dir256 dir = ::Direction(head, target).As_Dir256();
	Coord snapped = next;
	Dir256 snapped_dir = dir;
	bool const in_tunnel = Rail_Under_Cliff(head) || (on_route && data->Heights[data->Next] != ON_GROUND);
	if (!in_tunnel) {
		Rail_Path_Snap(unit, snapped, snapped_dir);
	}

	// Where track lines cross, as in a switch, the nearest line may run across the way to the next cell; the step
	// then goes straight on, since the centres of the cells on a route lie on its track.
	int const turn = std::abs((int)(signed char)(unsigned char)((int)snapped_dir - (int)dir));
	if (turn <= 32 && Rail_Flat_Distance(snapped, target) * 2 <= Rail_Flat_Distance(head, target) * 2 - run) {
		next = snapped;
		dir = snapped_dir;
	}
	if (on_route && data->Heights[data->Next] != ON_GROUND) {
		next.Z = head.Z + (data->Heights[data->Next] - head.Z) * run / std::max(left, 1);
	} else {
		next.Z = Rail_Track_Height(next, head.Z);
	}

	// The rear car's front end checks the cell it is about to enter.
	Coord const nose = Move_Coord(next, DirType(dir), RAIL_HALF_WHEELBASE);
	Cell const nose_cell = Track_Cell(nose);
	bool const leaving = nose_cell != Track_Cell(Move_Coord(head, DirType(dir), RAIL_HALF_WHEELBASE));
	bool inside = Rail_Under_Cliff(nose);
	for (int index = data->Next; index < std::min(data->Next + 2, (int)data->Route.size()); index++) {
		inside = inside || (data->Route[index] == nose_cell && data->Heights[index] != ON_GROUND);
	}
	bool const track = Rail_Is_Track(Map[nose_cell]) || Map[nose_cell].Land_Type() == LAND_TUNNEL;
	if (leaving && !inside && (!track || unit->Can_Enter_Cell(&Map[nose_cell]) != MOVE_OK)) {
		if (!on_route && !track) {
			Stop_Reversing(unit, train);
			unit->Assign_Destination(nullptr);
			return(false);
		}
		data->Speed = 0;
		if (++data->Blocked > BLOCKED_FRAMES_MAX) {
			Stop_Reversing(unit, train);
			unit->Assign_Destination(nullptr);
			return(false);
		}
		return(true);
	}
	data->Blocked = 0;

	if (on_route && left <= data->Speed) {
		data->Next++;
	}
	if (!on_route) {
		data->Overrun += Rail_Flat_Distance(head, next);
		int const length = Rail_Train_Offsets(train).front();
		if (data->Overrun > length + 2 * CELL_LEPTON_W) {
			Stop_Reversing(unit, train);
			unit->Assign_Destination(nullptr);
			return(false);
		}
	}

	if (Rail_Flat_Distance(head, next) > 0) {
		data->Line.push_back(next);
	}

	// Points well behind the engine are no longer needed.
	int const keep = Rail_Train_Offsets(train).front() + 2 * RAIL_HALF_WHEELBASE;
	int along = 0;
	size_t first = data->Line.size() - 1;
	while (first > 0 && along < keep) {
		along += Rail_Flat_Distance(data->Line[first - 1], data->Line[first]);
		first--;
	}
	if (first > 0) {
		data->Line.erase(data->Line.begin(), data->Line.begin() + first);
	}

	Place_Train(unit, train, data->Line);
	return(true);
}


/// <summary>
/// Returns whether a route may take the tunnel at a cell. A train of a type with Ext.Reverse=yes does not turn about in
/// a tunnel mouth: it enters the tunnel only in the way it comes to the mouth, or faces when it stands there.
/// </summary>
bool Rail_Reverse_Allows_Tunnel(FootClass const * foot, Cell const * before, Cell const & mouth)
{
	UnitClass const * unit = dynamic_cast<UnitClass const *>(foot);
	TubeClass const * tube = Map[mouth].Get_Tunnel();
	if (unit == nullptr || tube == nullptr || !Can_Reverse(unit->Class)) {
		return(true);
	}
	DirType const way = before != nullptr ? ::Direction(Coord(*before), Coord(mouth)) : unit->PrimaryFacing.Current();
	int const turn = (signed char)(unsigned char)((int)DirType(tube->EnterDir).As_Dir256() - (int)way.As_Dir256());
	return(std::abs(turn) <= 64);
}


/// <summary>
/// Returns whether the vehicle backs up as a train, so its own driving must not move it.
/// </summary>
bool Rail_Reverse_Holds_Drive(FootClass const * foot)
{
	return(Units_Data().Find(foot) != nullptr || Rail_Portal_Moves(foot));
}


void Rail_Reverse_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Units_Data().Remove(object);
	Pending().Remove(object);
}


void Rail_Reverse_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, ReverseTypeData & data) {
		s.Serialize(data.CanReverse);
	});
	Units_Data().Serialize(stream, [](SaveStreamClass & s, ReverseUnitData & data) {
		s.Serialize(data.Destination);
		int count = (int)data.Route.size();
		s.Serialize(count);
		if (s.Is_Loading() && !s.Reserve(data.Route, count)) {
			return;
		}
		for (Cell & cell : data.Route) {
			s.Serialize(cell);
		}
		if (s.Is_Loading()) {
			data.Heights.resize(data.Route.size(), ON_GROUND);
		}
		for (int & height : data.Heights) {
			s.Serialize(height);
		}
		s.Serialize(data.Next);
		count = (int)data.Line.size();
		s.Serialize(count);
		if (s.Is_Loading() && !s.Reserve(data.Line, count)) {
			return;
		}
		for (Coord & point : data.Line) {
			s.Serialize(point);
		}
		s.Serialize(data.Speed);
		s.Serialize(data.Blocked);
		s.Serialize(data.Overrun);
	});
	Pending().Serialize(stream, [](SaveStreamClass & s, PendingData & data) {
		s.Serialize(data.Destination);
	});
}


void Rail_Reverse_Post_Load(void)
{
	Types().Reindex();
	Units_Data().Reindex();
	Pending().Reindex();
}
