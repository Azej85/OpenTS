/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/driver_kill.h"

#include "ccini.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "house.h"
#include "houstype.h"
#include "inline.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"
#include "warhead.h"

#include <algorithm>
#include <cstring>


struct DriverKillWarheadData
{
	// Percent chance that a damaging hit kills the driver of a vehicle that has one.
	int Chance = 0;
};


struct DriverKillTypeData
{
	// Whether vehicles of this type run without a driver, such as robots and drones.
	bool NoDriver = false;
};


static SideTable<DriverKillWarheadData> & Warheads(void)
{
	static SideTable<DriverKillWarheadData> * table = new SideTable<DriverKillWarheadData>;
	return(*table);
}


static SideTable<DriverKillTypeData> & Types(void)
{
	static SideTable<DriverKillTypeData> * table = new SideTable<DriverKillTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.DriverKillChance= for a warhead. A key the INI omits keeps the value an earlier INI gave the warhead.
/// </summary>
void Driver_Kill_Read_INI(WarheadTypeClass const * warhead, CCINIClass const & ini)
{
	char const * const name = warhead->Name();
	if (ini.Is_Present(name, FORK_INI_KEY("DriverKillChance"))) {
		Warheads().Fetch(warhead).Chance = std::clamp(ini.Get_Int(name, FORK_INI_KEY("DriverKillChance"), 0), 0, 100);
	}
}


/// <summary>
/// Reads Ext.NoDriver= for a vehicle type. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Driver_Kill_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (ini.Is_Present(name, FORK_INI_KEY("NoDriver"))) {
		Types().Fetch(type).NoDriver = ini.Get_Bool(name, FORK_INI_KEY("NoDriver"), false);
	}
}


// Empty vehicles belong to the Neutral house, or to Special when the scenario has no Neutral house.
static HouseClass * Empty_Vehicle_House(void)
{
	HouseClass * special = nullptr;
	for (int index = 0; index < Houses.Count(); index++) {
		HouseClass * house = Houses[index];
		if (house == nullptr || !house->Class->IsMultiplayPassive) {
			continue;
		}
		if (stricmp(house->Class->IniName, "Neutral") == 0) {
			return(house);
		}
		if (special == nullptr) {
			special = house;
		}
	}
	return(special);
}


static bool Has_Driver(UnitClass const * unit)
{
	UnitTypeClass const * type = unit->Class;
	if (type->IsTrain || type->IsNonVehicle || type->IsLimpetDrone || Is_Trailer(unit) || unit->House->Class->IsMultiplayPassive) {
		return(false);
	}
	DriverKillTypeData const * data = Types().Find(type);
	return(data == nullptr || !data->NoDriver);
}


/// <summary>
/// Called after a vehicle survives a damaging hit. With the warhead's Ext.DriverKillChance=, the driver
/// dies: the vehicle and the trailers it pulls pass to a passive house, stop and stay empty until an
/// engineer takes them over. A vehicle without a driver, a train, a trailer, a wreck or a vehicle that
/// already belongs to a passive house is never affected.
/// </summary>
void Driver_Kill_On_Hit(UnitClass * unit, WarheadTypeClass const * warhead)
{
	if (unit == nullptr || warhead == nullptr || !unit->IsActive || unit->IsInLimbo || unit->Strength <= 0) {
		return;
	}
	DriverKillWarheadData const * data = Warheads().Find(warhead);
	if (data == nullptr || data->Chance <= 0 || !Has_Driver(unit)) {
		return;
	}
	if (Random_Pick(1, 100) > data->Chance) {
		return;
	}
	HouseClass * house = Empty_Vehicle_House();
	if (house == nullptr) {
		return;
	}
	unit->Captured(house);
	unit->Assign_Target(nullptr);
	unit->Assign_Destination(nullptr);
	unit->Assign_Mission(MISSION_SLEEP);
	unit->Commence();
}


void Driver_Kill_Object_Destroyed(AbstractClass const * object)
{
	Warheads().Remove(object);
	Types().Remove(object);
}


void Driver_Kill_Serialize(SaveStreamClass & stream)
{
	Warheads().Serialize(stream, [](SaveStreamClass & s, DriverKillWarheadData & data) {
		s.Serialize(data.Chance);
	});
	Types().Serialize(stream, [](SaveStreamClass & s, DriverKillTypeData & data) {
		s.Serialize(data.NoDriver);
	});
}


void Driver_Kill_Post_Load(void)
{
	Warheads().Reindex();
	Types().Reindex();
}
