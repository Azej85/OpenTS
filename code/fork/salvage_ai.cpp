/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/salvage_ai.h"

#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "fork/fork.h"
#include "fork/immobile.h"
#include "fork/vehicle_capture.h"
#include "fork/wreck.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>


// Computer players look for salvage this often, in game frames.
static constexpr int SCAN_INTERVAL = 60;

// A wreck is fetched when it lies this close to a repair bay of the tow vehicle's house.
static constexpr int WRECK_RANGE = CELL_LEPTON_W * 12;

// A soldier takes over an empty vehicle this close to him.
static constexpr int EMPTY_VEHICLE_RANGE = CELL_LEPTON_W * 8;


static constexpr int ANY_DISTANCE = 0x3FFFFFFF;


static bool SalvageEnabled = true;


/// <summary>
/// Reads Ext.AISalvage= from [General]. Reading the rules file starts from the default of yes,
/// so a scenario's value does not carry over to the next scenario.
/// </summary>
void Salvage_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		SalvageEnabled = true;
	}
	SalvageEnabled = ini.Get_Bool("General", FORK_INI_KEY("AISalvage"), SalvageEnabled);
}


static bool Is_Computer_Scan(FootClass const * foot)
{
	if (!SalvageEnabled || Frame % SCAN_INTERVAL != 0 || !foot->IsActive || foot->IsInLimbo) {
		return(false);
	}
	HouseClass const * house = foot->House;
	return(!house->Is_Human_Player() && !house->Class->IsMultiplayPassive);
}


static bool Is_Idle(FootClass const * foot)
{
	return(foot->Mission == MISSION_GUARD || foot->Mission == MISSION_GUARD_AREA);
}


static bool Is_Claimed(AbstractClass const * target, FootClass const * self)
{
	for (int index = 0; index < Units.Count(); index++) {
		if (Units[index] != self && Units[index]->NavCom == target) {
			return(true);
		}
	}
	for (int index = 0; index < Infantry.Count(); index++) {
		if (Infantry[index] != self && Infantry[index]->NavCom == target) {
			return(true);
		}
	}
	return(false);
}


static BuildingClass * Nearest_Repair_Bay(HouseClass const * house, Coord const & coord, int range)
{
	BuildingClass * best = nullptr;
	int best_distance = range + 1;
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (building->House != house || !building->Class->IsCanUnitRepair || !building->IsActive || building->IsInLimbo) {
			continue;
		}
		int const distance = ::Distance(coord, building->Center_Coord());
		if (distance < best_distance) {
			best = building;
			best_distance = distance;
		}
	}
	return(best);
}


/// <summary>
/// Runs salvage for an idle vehicle of a computer player that tows wrecks: with a wreck in tow it heads
/// for its house's nearest repair bay, otherwise it couples the nearest wreck that lies near one of
/// those bays and that no other vehicle is heading for.
/// </summary>
void Salvage_AI(UnitClass * unit)
{
	if (!Is_Computer_Scan(unit) || !Is_Idle(unit) || !Tows_Wrecks(unit->Class) || Is_Crippled(unit)) {
		return;
	}

	if (unit->FollowingMe != nullptr) {
		if (Is_Wreck(unit->FollowingMe)) {
			BuildingClass * bay = Nearest_Repair_Bay(unit->House, unit->Center_Coord(), ANY_DISTANCE);
			if (bay != nullptr) {
				unit->Assign_Mission(MISSION_MOVE);
				unit->Assign_Destination(bay);
			}
		}
		return;
	}

	UnitClass * best = nullptr;
	int best_distance = 0;
	for (int index = 0; index < Units.Count(); index++) {
		UnitClass * wreck = Units[index];
		if (!Is_Wreck(wreck) || wreck->IsFollowing || wreck->IsInLimbo || Is_Claimed(wreck, unit)) {
			continue;
		}
		if (Nearest_Repair_Bay(unit->House, wreck->Center_Coord(), WRECK_RANGE) == nullptr) {
			continue;
		}
		int const distance = unit->Distance(wreck);
		if (best == nullptr || distance < best_distance) {
			best = wreck;
			best_distance = distance;
		}
	}
	if (best != nullptr) {
		unit->Assign_Mission(MISSION_HITCH);
		unit->Assign_Destination(best);
	}
}


/// <summary>
/// Runs salvage for a soldier of a computer player outside a team: when idle, or when heading for a building
/// to capture that is farther away, he takes over the nearest empty vehicle he may take over within eight
/// cells that no one else is heading for.
/// </summary>
void Salvage_AI(InfantryClass * soldier)
{
	if (!Is_Computer_Scan(soldier) || soldier->Team != nullptr) {
		return;
	}
	int reach = EMPTY_VEHICLE_RANGE;
	if (!Is_Idle(soldier)) {
		// A soldier heading for a building to capture turns to an empty vehicle only when it is the nearer one.
		AbstractClass const * goal = soldier->NavCom;
		if (soldier->Mission != MISSION_CAPTURE || goal == nullptr || goal->RTTI != RTTI_BUILDING) {
			return;
		}
		reach = std::min(reach, soldier->Distance(goal) - 1);
	}

	UnitClass * best = nullptr;
	int best_distance = reach + 1;
	for (int index = 0; index < Units.Count(); index++) {
		UnitClass * vehicle = Units[index];
		int const distance = soldier->Distance(vehicle);
		if (distance >= best_distance || !Can_Capture_Empty_Vehicle(soldier, vehicle) || Is_Claimed(vehicle, soldier)) {
			continue;
		}
		best = vehicle;
		best_distance = distance;
	}
	if (best != nullptr) {
		soldier->Assign_Mission(MISSION_CAPTURE);
		soldier->Assign_Destination(best);
	}
}


void Salvage_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(SalvageEnabled);
}
