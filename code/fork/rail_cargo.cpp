/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/rail_cargo.h"

#include "_map.h"
#include "cell.h"
#include "fork/rail_path.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"
#include "voc.h"

#include <algorithm>
#include <cstdlib>


// Soldiers of one name in the list at most.
static constexpr int SOLDIERS_MAX = 500;

// Cells a soldier walks from the track at most.
static constexpr int WALK_CELLS_MAX = 8;

// Frames between two soldiers leaving a car that lost its engine.
static constexpr int BAIL_FRAMES = 12;


// The vehicles soldiers boarded before their train set out.
struct CargoData
{
	int BoardFrame = 0;
};


static SideTable<CargoData> & Cargo_Data(void)
{
	static SideTable<CargoData> * table = new SideTable<CargoData>;
	return(*table);
}


void Rail_Cargo_Board(std::vector<UnitClass *> const & train, std::string const & names)
{
	// Passengers leave in the reverse order of boarding, so the first name boards last.
	std::vector<InfantryType> types;
	for (std::size_t start = 0; start < names.size(); ) {
		std::size_t const comma = std::min(names.find(',', start), names.size());
		std::string name = names.substr(start, comma - start);
		name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
		start = comma + 1;
		std::size_t const star = name.find('*');
		int const count = star != std::string::npos ? std::clamp(std::atoi(name.c_str() + star + 1), 0, SOLDIERS_MAX) : 1;
		name.resize(std::min(star, name.size()));
		InfantryType const type = name.empty() ? INFANTRY_NONE : InfantryTypeClass::From_Name(name.c_str());
		if (type != INFANTRY_NONE) {
			types.insert(types.begin(), count, type);
		}
	}

	std::vector<UnitClass *> vehicles(train.begin() + 1, train.end());
	vehicles.push_back(train.front());
	for (InfantryType const type : types) {
		InfantryClass * soldier = (InfantryClass *)InfantryTypes[type]->Create_One_Of(train.front()->House);
		if (soldier == nullptr) {
			continue;
		}

		// The emptiest vehicle comes next, so the soldiers spread over the train.
		UnitClass * best = nullptr;
		for (UnitClass * vehicle : vehicles) {
			if (vehicle->Can_Fit_Passenger(soldier) && (best == nullptr || (vehicle != train.front() && vehicle->Cargo.How_Many() < best->Cargo.How_Many()))) {
				best = vehicle;
			}
		}
		if (best == nullptr) {
			delete soldier;
			continue;
		}
		best->Cargo.Attach(soldier);
		Cargo_Data().Fetch(best).BoardFrame = Frame;
	}
}


bool Rail_Cargo_Is_Aboard(std::vector<UnitClass *> const & train)
{
	return(std::any_of(train.begin(), train.end(), [](UnitClass const * unit) { return(unit->Cargo.Is_Something_Attached()); }));
}


// Puts a soldier on a free cell beside a vehicle and sends it a cell or more farther. Returns false when there is no room.
static bool Step_Out(UnitClass const * vehicle, FootClass * soldier)
{
	static FacingType const sides[] = { FACING_E, FACING_W, FACING_NE, FACING_NW, FACING_SE, FACING_SW };

	Cell const from = vehicle->PositionCoord.As_Cell();
	FacingType const front = (FacingType)vehicle->PrimaryFacing.Current().Round_To_8();
	bool const is_left = vehicle->Cargo.How_Many() % 2 != 0;
	for (int index = 0; index < (int)ARRAY_SIZE(sides); index++) {
		FacingType const way = Facing_Add(front, sides[is_left ? index ^ 1 : index]);
		Cell const beside = Adjacent_Cell(from, way);
		if (!Map.In_Radar(beside) || Rail_Is_Track(Map[beside]) || Map[beside].IsUnderBridge
			|| soldier->Can_Enter_Cell(&Map[beside], way, vehicle->Get_Cell_Height()) != MOVE_OK) {
			continue;
		}
		ScenarioInit++;
		bool const placed = soldier->Unlimbo(Map.Closest_Free_Spot(beside.As_Coord()), DirType(way).As_Dir256());
		ScenarioInit--;
		if (!placed) {
			continue;
		}
		Cell goal = beside;
		Cell next = beside;
		int const wanted = 2 + vehicle->Cargo.How_Many() / 2 % 3;
		for (int step = 1; step < WALK_CELLS_MAX && (step < wanted || goal == beside); step++) {
			next = Adjacent_Cell(next, way);
			MoveType const move = Map.In_Radar(next) && !Rail_Is_Track(Map[next]) ? soldier->Can_Enter_Cell(&Map[next], way, vehicle->Get_Cell_Height()) : MOVE_NO;
			if (move == MOVE_NO) {
				break;
			}
			if (move == MOVE_OK) {
				goal = next;
			}
		}
		soldier->Assign_Mission(MISSION_MOVE);
		soldier->Assign_Destination(&Map[goal]);
		return(true);
	}
	return(false);
}


int Rail_Cargo_Step_Out(std::vector<UnitClass *> const & train)
{
	int count = 0;
	for (UnitClass * vehicle : train) {
		if (!vehicle->Cargo.Is_Something_Attached()) {
			continue;
		}
		FootClass * soldier = vehicle->Cargo.Detach_Object();
		if (Step_Out(vehicle, soldier)) {
			Sound_Effect(vehicle->Class->LeaveTransportSound, vehicle->PositionCoord);
			count++;
		} else {
			vehicle->Cargo.Attach(soldier);
		}
	}
	return(count);
}


/// <summary>
/// Lets the soldiers a train brought get out of a car whose engine is gone.
/// </summary>
void Rail_Cargo_AI(UnitClass * unit)
{
	if (Cargo_Data().Find(unit) == nullptr) {
		return;
	}
	if (!unit->Cargo.Is_Something_Attached()) {
		Cargo_Data().Remove(unit);
		return;
	}
	if (Frame % BAIL_FRAMES != 0 || !unit->IsActive || unit->IsInLimbo || unit->Class->IsTrain || unit->Locomotion->Is_Moving()) {
		return;
	}
	UnitClass const * front = unit;
	for (int link = 0; link < Units.Count() && front != nullptr && !front->Class->IsTrain; link++) {
		UnitClass const * puller = nullptr;
		for (int index = 0; index < Units.Count() && puller == nullptr; index++) {
			puller = Units[index]->FollowingMe == front && Units[index]->IsActive ? Units[index] : nullptr;
		}
		front = puller;
	}
	if (front == nullptr) {
		Rail_Cargo_Step_Out({ unit });
	}
}


void Rail_Cargo_Object_Destroyed(AbstractClass const * object)
{
	Cargo_Data().Remove(object);
}


void Rail_Cargo_Serialize(SaveStreamClass & stream)
{
	Cargo_Data().Serialize(stream, [](SaveStreamClass & s, CargoData & data) {
		s.Serialize(data.BoardFrame);
	});
}


void Rail_Cargo_Post_Load(void)
{
	Cargo_Data().Reindex();
}
