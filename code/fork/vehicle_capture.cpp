/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/vehicle_capture.h"

#include "_rules.h"
#include "ccini.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "savestream.h"
#include "fork/wreck.h"
#include "unit.h"
#include "unittype.h"

#include <cstring>
#include <string>


// What a type's INI sets for taking over empty vehicles; -1 keeps the default.
struct CaptureTypeData
{
	// A vehicle type: whether a soldier may take it over when it is empty.
	int Capturable = -1;

	// An infantry type: whether it takes over empty vehicles.
	int CapturesVehicles = -1;
};


static SideTable<CaptureTypeData> & Types(void)
{
	static SideTable<CaptureTypeData> * table = new SideTable<CaptureTypeData>;
	return(*table);
}


static CaptureTypeData const & Type_Data(TechnoTypeClass const * type)
{
	static CaptureTypeData const _none;
	CaptureTypeData const * data = Types().Find(type);
	return(data != nullptr ? *data : _none);
}


enum CaptureRule
{
	CAPTURE_OFF,
	CAPTURE_ENGINEERS,
	CAPTURE_INFANTRY
};


/// <summary>
/// Returns who takes over empty vehicles under Ext.EmptyVehicleCapture= in the settings file's [Options]
/// section: Engineers (the default), Infantry for every soldier, or Off.
/// </summary>
static CaptureRule Capture_Rule(void)
{
	static CaptureRule const rule = [] {
		std::string const value = ConfigINI.Get_String("Options", FORK_INI_KEY("EmptyVehicleCapture"), "Engineers");
		if (stricmp(value.c_str(), "Off") == 0) {
			return(CAPTURE_OFF);
		}
		return(stricmp(value.c_str(), "Infantry") == 0 ? CAPTURE_INFANTRY : CAPTURE_ENGINEERS);
	}();
	return(rule);
}


/// <summary>
/// Returns whether this soldier may take over the given vehicle. The vehicle belongs to a passive house
/// (civilian or neutral), is not a trailer, a train or out of play, and its type does not set Ext.Capturable=no.
/// The soldier is an engineer, or any soldier under Ext.EmptyVehicleCapture=Infantry; an infantry type's
/// Ext.CapturesVehicles= overrides either. Entering the vehicle uses the engine's own capture: the soldier
/// walks into the vehicle's cell, the vehicle changes house with any trailers it pulls, and the soldier is gone.
/// </summary>
bool Can_Capture_Empty_Vehicle(InfantryClass const * soldier, ObjectClass const * object)
{
	UnitClass const * unit = dynamic_cast<UnitClass const *>(object);
	if (soldier == nullptr || unit == nullptr || Capture_Rule() == CAPTURE_OFF) {
		return(false);
	}
	if (unit->House == nullptr || !unit->House->Class->IsMultiplayPassive || unit->House == soldier->House) {
		return(false);
	}
	if (unit->IsInLimbo || unit->Strength <= 0 || unit->Class->IsTrain || Is_Trailer(unit) || unit->IsFollowing) {
		return(false);
	}
	if (Type_Data(unit->Class).Capturable == 0) {
		return(false);
	}

	int const captures = Type_Data(soldier->Class).CapturesVehicles;
	if (captures >= 0) {
		return(captures != 0);
	}
	return(soldier->Class->IsEngineer || Capture_Rule() == CAPTURE_INFANTRY);
}


/// <summary>
/// Reads Ext.Capturable= and Ext.CapturesVehicles=. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Vehicle_Capture_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	bool const capturable = ini.Is_Present(name, FORK_INI_KEY("Capturable"));
	bool const captures = ini.Is_Present(name, FORK_INI_KEY("CapturesVehicles"));
	if (!capturable && !captures) {
		return;
	}
	CaptureTypeData & data = Types().Fetch(type);
	if (capturable) {
		data.Capturable = ini.Get_Bool(name, FORK_INI_KEY("Capturable"), true) ? 1 : 0;
	}
	if (captures) {
		data.CapturesVehicles = ini.Get_Bool(name, FORK_INI_KEY("CapturesVehicles"), false) ? 1 : 0;
	}
}


void Vehicle_Capture_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Vehicle_Capture_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, CaptureTypeData & data) {
		s.Serialize(data.Capturable);
		s.Serialize(data.CapturesVehicles);
	});
}


void Vehicle_Capture_Post_Load(void)
{
	Types().Reindex();
}


bool Can_Take_Over_Vehicle(ObjectClass const * object)
{
	return(object == nullptr || object->RTTI != RTTI_UNIT || !Is_Wreck((UnitClass const *)object));
}
