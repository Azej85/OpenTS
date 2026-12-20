/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/wreck.h"

#include "_map.h"
#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "inline.h"
#include "houstype.h"
#include "rules.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cstring>


// What the [General] section of the rules sets for wrecks.
struct WreckRules
{
	// Percent chance that a destroyed vehicle leaves a wreck, unless its type sets Ext.WreckChance=.
	int Chance = 30;

	// Percent of full strength a wreck has.
	int Strength = 5;

	// Minutes after which a wreck that nothing tows is removed.
	int Lifetime = 5;
};

static WreckRules WreckGeneral;

// A towed wreck passes to its puller's house when the wreck or the puller comes this close to the centre of that house's repair bay.
static constexpr int DELIVERY_RANGE = CELL_LEPTON_W * 4;


struct WreckTypeData
{
	// Percent chance that a destroyed vehicle of this type leaves a wreck; -1 takes Ext.WreckChance= from [General].
	int Chance = -1;

	// Whether a vehicle of this type couples wrecks on its tow hook.
	bool TowsWrecks = false;
};


struct WreckUnitData
{
	// Game frame at which a wreck that nothing tows is removed.
	int Expires = 0;
};


static SideTable<WreckTypeData> & Types(void)
{
	static SideTable<WreckTypeData> * table = new SideTable<WreckTypeData>;
	return(*table);
}


static SideTable<WreckUnitData> & Wrecks(void)
{
	static SideTable<WreckUnitData> * table = new SideTable<WreckUnitData>;
	return(*table);
}


static WreckTypeData const & Type_Data(UnitTypeClass const * type)
{
	static WreckTypeData const _none;
	WreckTypeData const * data = Types().Find(type);
	return(data != nullptr ? *data : _none);
}


/// <summary>
/// Reads Ext.WreckChance=, Ext.WreckStrength= and Ext.WreckLifetime= from [General]. Reading the rules file
/// starts from the defaults, so a scenario's values do not carry over to the next scenario.
/// </summary>
void Wreck_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		WreckGeneral = WreckRules{};
	}
	WreckGeneral.Chance = std::clamp(ini.Get_Int("General", FORK_INI_KEY("WreckChance"), WreckGeneral.Chance), 0, 100);
	WreckGeneral.Strength = std::clamp(ini.Get_Int("General", FORK_INI_KEY("WreckStrength"), WreckGeneral.Strength), 1, 100);
	WreckGeneral.Lifetime = std::max(0, ini.Get_Int("General", FORK_INI_KEY("WreckLifetime"), WreckGeneral.Lifetime));
}


/// <summary>
/// Reads Ext.WreckChance= and Ext.TowsWrecks=. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Wreck_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	bool const chance = ini.Is_Present(name, FORK_INI_KEY("WreckChance"));
	bool const tows = ini.Is_Present(name, FORK_INI_KEY("TowsWrecks"));
	if (!chance && !tows) {
		return;
	}
	WreckTypeData & data = Types().Fetch(type);
	if (chance) {
		data.Chance = std::clamp(ini.Get_Int(name, FORK_INI_KEY("WreckChance"), 0), 0, 100);
	}
	if (tows) {
		data.TowsWrecks = ini.Get_Bool(name, FORK_INI_KEY("TowsWrecks"), false);
	}
}


bool Is_Wreck(UnitClass const * unit)
{
	return(unit != nullptr && Wrecks().Find(unit) != nullptr);
}


bool Tows_Wrecks(UnitTypeClass const * type)
{
	return(Type_Data(type).TowsWrecks);
}


// Wrecks belong to the Special house, or to Neutral when the scenario has no Special house.
static HouseClass * Wreck_House(void)
{
	HouseClass * neutral = nullptr;
	for (int index = 0; index < Houses.Count(); index++) {
		HouseClass * house = Houses[index];
		if (house == nullptr || !house->Class->IsMultiplayPassive) {
			continue;
		}
		if (stricmp(house->Class->IniName, "Special") == 0) {
			return(house);
		}
		if (neutral == nullptr) {
			neutral = house;
		}
	}
	return(neutral);
}


/// <summary>
/// Leaves an ownerless wreck where a destroyed vehicle stood, with the chance its type or [General] sets.
/// A train, a trailer, a wreck, a vehicle over water or one destroyed by the firestorm leaves none, nor does
/// one whose cell cannot take the wreck. The wreck has Ext.WreckStrength= percent of full strength
/// (5 by default) and is removed after Ext.WreckLifetime= minutes (5 by default) unless something tows it.
/// </summary>
void Leave_Wreck(UnitClass const * unit, WarheadTypeClass const * warhead)
{
	if (unit == nullptr || unit->Class->IsTrain || unit->Class->IsNonVehicle || Is_Trailer_Type(unit->Class) || Is_Wreck(unit) || unit->IsInLimbo) {
		return;
	}
	if (warhead != nullptr && warhead == Rule->FirestormWarhead) {
		return;
	}
	if (unit->HeightAGL > 10 || Map[unit->Get_Coord()].Land_Type() == LAND_WATER) {
		return;
	}
	int const chance = Type_Data(unit->Class).Chance >= 0 ? Type_Data(unit->Class).Chance : WreckGeneral.Chance;
	if (chance <= 0 || Random_Pick(1, 100) > chance) {
		return;
	}
	HouseClass * house = Wreck_House();
	if (house == nullptr) {
		return;
	}

	UnitClass * wreck = (UnitClass *)unit->Class->Create_One_Of(house);
	if (wreck == nullptr) {
		return;
	}
	wreck->Strength = std::max(1, (int)unit->Class->MaxStrength * WreckGeneral.Strength / 100);
	Wrecks().Fetch(wreck).Expires = Frame + WreckGeneral.Lifetime * TICKS_PER_MINUTE;

	wreck->IsOnBridge = unit->IsOnBridge;
	ScenarioInit++;
	bool const placed = wreck->Unlimbo(unit->PositionCoord, unit->PrimaryFacing.Current().As_Dir256());
	ScenarioInit--;
	if (!placed) {
		Wrecks().Remove(wreck);
		delete wreck;
		return;
	}
	wreck->Assign_Mission(MISSION_SLEEP);
	wreck->Commence();
}


static UnitClass * Puller_Of(UnitClass const * unit)
{
	for (int index = 0; index < Units.Count(); index++) {
		if (Units[index]->FollowingMe == unit && Units[index]->IsActive) {
			return(Units[index]);
		}
	}
	return(nullptr);
}


static BuildingClass * Repair_Bay_Near(UnitClass const * wreck, UnitClass const * puller)
{
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (building->House == puller->House && building->Class->IsCanUnitRepair && building->IsActive && !building->IsInLimbo &&
				(wreck->Distance(building->Center_Coord()) <= DELIVERY_RANGE || puller->Distance(building->Center_Coord()) <= DELIVERY_RANGE)) {
			return(building);
		}
	}
	return(nullptr);
}


/// <summary>
/// Runs a wreck for one frame: a wreck that nothing tows is removed when its time is up, and a towed
/// wreck brought within four cells of a repair bay of its puller's house is uncoupled, passes to that house
/// keeping its strength, and rolls onto the bay to be repaired.
/// </summary>
void Wreck_AI(UnitClass * unit)
{
	WreckUnitData * data = Wrecks().Find(unit);
	if (data == nullptr || !unit->IsActive || unit->IsInLimbo) {
		return;
	}
	if (!unit->IsFollowing) {
		if (Frame >= data->Expires) {
			unit->Delete_Me();
			return;
		}
		// Removing the destroyed vehicle can clear the cell the wreck stands on, so the wreck marks it again.
		CellClass const & cell = Map[unit->Get_Coord()];
		if (!(unit->IsOnBridge ? cell.BridgeFlag.Occupy.Vehicle : cell.Flag.Occupy.Vehicle)) {
			unit->Mark(MARK_UP);
			unit->Mark(MARK_DOWN);
		}
		return;
	}
	// A towed wreck does not age, so it has its whole lifetime left when it is unhitched.
	data->Expires = Frame + WreckGeneral.Lifetime * TICKS_PER_MINUTE;
	UnitClass * puller = Puller_Of(unit);
	BuildingClass * bay = puller != nullptr ? Repair_Bay_Near(unit, puller) : nullptr;
	if (bay == nullptr) {
		return;
	}
	puller->FollowingMe = nullptr;
	unit->IsFollowing = false;
	Clear_Trailer_Gap(unit);
	// A towed wreck stops off its cell centre, and a vehicle driving from there passes beside the repair pad.
	unit->Mark(MARK_UP);
	unit->Set_Coord(Map[unit->Get_Coord()].Cell_Coord());
	unit->Mark(MARK_DOWN);
	Wrecks().Remove(unit);
	unit->Captured(puller->House);
	unit->Assign_Target(nullptr);
	if (unit->Transmit_Message(RADIO_HELLO, bay) == RADIO_ROGER) {
		unit->Assign_Mission(MISSION_ENTER);
		unit->Assign_Destination(bay);
	}
}


void Wreck_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Wrecks().Remove(object);
}


void Wreck_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(WreckGeneral.Chance);
	stream.Serialize(WreckGeneral.Strength);
	stream.Serialize(WreckGeneral.Lifetime);
	Types().Serialize(stream, [](SaveStreamClass & s, WreckTypeData & data) {
		s.Serialize(data.Chance);
		s.Serialize(data.TowsWrecks);
	});
	Wrecks().Serialize(stream, [](SaveStreamClass & s, WreckUnitData & data) {
		s.Serialize(data.Expires);
	});
}


void Wreck_Post_Load(void)
{
	Types().Reindex();
	Wrecks().Reindex();
}
