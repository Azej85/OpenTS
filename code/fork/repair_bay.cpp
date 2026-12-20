/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/repair_bay.h"

#include "_map.h"
#include "_rules.h"
#include "anim.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "house.h"
#include "rules.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"
#include "vox.h"

#include <algorithm>
#include <cmath>


static constexpr int MAX_REPAIR_PADS = 4;


// What a building type's INI sets for docking and repair pads.
struct RepairBayTypeData
{
	bool IsDockingOffset = false;
	int DockingOffsetX = 0;
	int DockingOffsetY = 0;
	int DockingOffsetZ = 0;

	// Pad points in leptons from the building's centre; pad N drives the animation in slot ActiveAnim, ActiveAnimTwo, Three or Four.
	int PadCount = 0;
	int PadX[MAX_REPAIR_PADS] {};
	int PadY[MAX_REPAIR_PADS] {};

	// The first ArmExtendFrames frames of a pad animation take the arm from rest to work; the next ArmWorkFrames loop while it repairs.
	int ArmExtendFrames = 1;
	int ArmWorkFrames = 1;
};


// What a repair bay keeps for each pad between frames.
struct RepairBayState
{
	int ArmFrame[MAX_REPAIR_PADS] {};
	int Timer[MAX_REPAIR_PADS] {};
	bool NoCash[MAX_REPAIR_PADS] {};
};


static SideTable<RepairBayTypeData> & Types(void)
{
	static SideTable<RepairBayTypeData> * table = new SideTable<RepairBayTypeData>;
	return(*table);
}


static SideTable<RepairBayState> & States(void)
{
	static SideTable<RepairBayState> * table = new SideTable<RepairBayState>;
	return(*table);
}


static RepairBayTypeData const * Type_Data(BuildingTypeClass const * type)
{
	return(Types().Find(type));
}


/// <summary>
/// Reads Ext.DockingOffset=, Ext.RepairPad1= to Ext.RepairPad4=, Ext.RepairArmExtendFrames= and Ext.RepairArmWorkFrames=.
/// A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Repair_Bay_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini)
{
	static char const * const _pad_keys[MAX_REPAIR_PADS] = {
		FORK_INI_KEY("RepairPad1"), FORK_INI_KEY("RepairPad2"), FORK_INI_KEY("RepairPad3"), FORK_INI_KEY("RepairPad4")
	};
	char const * const name = type->Name();

	bool present = ini.Is_Present(name, FORK_INI_KEY("DockingOffset"))
		|| ini.Is_Present(name, FORK_INI_KEY("RepairArmExtendFrames"))
		|| ini.Is_Present(name, FORK_INI_KEY("RepairArmWorkFrames"));
	for (int pad = 0; pad < MAX_REPAIR_PADS; pad++) {
		present = present || ini.Is_Present(name, _pad_keys[pad]);
	}
	if (!present) {
		return;
	}

	RepairBayTypeData & data = Types().Fetch(type);
	if (ini.Is_Present(name, FORK_INI_KEY("DockingOffset"))) {
		TPoint3D<int> const dock = ini.Get_Point(name, FORK_INI_KEY("DockingOffset"), TPoint3D<int>(data.DockingOffsetX, data.DockingOffsetY, data.DockingOffsetZ));
		data.DockingOffsetX = dock.X;
		data.DockingOffsetY = dock.Y;
		data.DockingOffsetZ = dock.Z;
		data.IsDockingOffset = true;
	}
	for (int pad = 0; pad < MAX_REPAIR_PADS; pad++) {
		if (ini.Is_Present(name, _pad_keys[pad])) {
			TPoint3D<int> const point = ini.Get_Point(name, _pad_keys[pad], TPoint3D<int>(data.PadX[pad], data.PadY[pad], 0));
			data.PadX[pad] = point.X;
			data.PadY[pad] = point.Y;
			data.PadCount = std::max(data.PadCount, pad + 1);
		}
	}
	data.ArmExtendFrames = std::max(1, ini.Get_Int(name, FORK_INI_KEY("RepairArmExtendFrames"), data.ArmExtendFrames));
	data.ArmWorkFrames = std::max(1, ini.Get_Int(name, FORK_INI_KEY("RepairArmWorkFrames"), data.ArmWorkFrames));
}


void Repair_Bay_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	RepairBayTypeData const * data = Type_Data(type);
	if (data == nullptr) {
		return;
	}
	crc(data->IsDockingOffset);
	crc(data->DockingOffsetX);
	crc(data->DockingOffsetY);
	crc(data->DockingOffsetZ);
	crc(data->PadCount);
	for (int pad = 0; pad < MAX_REPAIR_PADS; pad++) {
		crc(data->PadX[pad]);
		crc(data->PadY[pad]);
	}
	crc(data->ArmExtendFrames);
	crc(data->ArmWorkFrames);
}


/// <summary>
/// Returns how many repair pads the type has; 0 for every building that is not a multi-pad repair bay.
/// </summary>
int Repair_Pad_Count(BuildingTypeClass const * type)
{
	RepairBayTypeData const * data = Type_Data(type);
	return(data != nullptr ? data->PadCount : 0);
}


/// <summary>
/// Returns true, with the offset in leptons from the building's centre, when the type docks
/// vehicles and aircraft away from its centre.
/// </summary>
bool Docking_Offset(BuildingTypeClass const * type, Coord & offset)
{
	RepairBayTypeData const * data = Type_Data(type);
	if (data == nullptr || !data->IsDockingOffset) {
		return(false);
	}
	offset = Coord(data->DockingOffsetX, data->DockingOffsetY, data->DockingOffsetZ);
	return(true);
}


static Coord Pad_Coord(BuildingClass const * bay, RepairBayTypeData const & data, int pad)
{
	return(bay->Center_Coord() + Coord(data.PadX[pad], data.PadY[pad], 0));
}


/// <summary>
/// Returns true, with the pad point, when the target is a cell that holds a pad of a multi-pad
/// repair bay. Otherwise returns false and leaves point unchanged.
/// </summary>
bool Repair_Pad_Point(AbstractClass const * target, Coord & point)
{
	if (target == NULL || target->RTTI != RTTI_CELL) return(false);
	CellClass const * cell = (CellClass const *)target;
	BuildingClass const * bay = cell->Cell_Building();
	if (bay == NULL) return(false);
	RepairBayTypeData const * data = Type_Data(bay->Class);
	if (data == nullptr) return(false);
	for (int pad = 0; pad < data->PadCount; pad++) {
		Coord const pad_point = Pad_Coord(bay, *data, pad);
		if (pad_point.As_Cell() == cell->CellID) {
			point = pad_point;
			return(true);
		}
	}
	return(false);
}


// Returns the allied vehicle parked on the pad, or NULL when the pad is empty or the vehicle on it is still driving.
static UnitClass * Pad_Unit(BuildingClass const * bay, RepairBayTypeData const & data, int pad)
{
	CellClass const & cell = Map[Pad_Coord(bay, data, pad)];
	for (ObjectClass * obj = cell.Cell_Occupier(); obj != NULL; obj = obj->Next) {
		if (obj->RTTI != RTTI_UNIT || obj->IsInLimbo) continue;
		UnitClass * unit = (UnitClass *)obj;
		if (!bay->House->Is_Ally(unit) || !unit->House->Is_Ally(bay->House)) continue;
		if (unit->NavCom != NULL || unit->Locomotion->Is_Moving()) continue;
		return(unit);
	}
	return(NULL);
}


// Returns the first pad that holds no vehicle and that no other vehicle drives to, or -1 when every pad is taken.
static int Free_Pad(BuildingClass const * bay, RepairBayTypeData const & data, TechnoClass const * customer)
{
	for (int pad = 0; pad < data.PadCount; pad++) {
		CellClass const * cell = &Map[Pad_Coord(bay, data, pad)];
		bool taken = false;
		for (ObjectClass * obj = cell->Cell_Occupier(); obj != NULL && !taken; obj = obj->Next) {
			taken = obj->RTTI == RTTI_UNIT && obj != customer;
		}
		for (int i = 0; i < Units.Count() && !taken; i++) {
			UnitClass const * unit = Units[i];
			taken = unit != customer && !unit->IsInLimbo && unit->NavCom == cell;
		}
		if (!taken) return(pad);
	}
	return(-1);
}


/// <summary>
/// Takes a vehicle whose enter order names a multi-pad repair bay: sends it to a free pad, or,
/// when every pad is taken, keeps the bay as its target so it asks again. Returns false, changing
/// nothing, when the contact is not a multi-pad repair bay or the customer is not a vehicle.
/// </summary>
bool Repair_Bay_Take_Customer(FootClass * customer, TechnoClass * contact)
{
	if (contact == NULL || contact->RTTI != RTTI_BUILDING || customer->RTTI != RTTI_UNIT) {
		return(false);
	}
	BuildingClass * bay = (BuildingClass *)contact;
	RepairBayTypeData const * data = Type_Data(bay->Class);
	if (data == nullptr || data->PadCount == 0) {
		return(false);
	}

	int const pad = Free_Pad(bay, *data, customer);
	if (customer->Contact_With_Whom() == bay) {
		customer->Transmit_Message(RADIO_OVER_OUT);
	}
	if (pad < 0) {
		customer->ArchiveTarget = bay;
		return(true);
	}
	customer->Assign_Target(NULL);
	customer->Assign_Mission(MISSION_MOVE);
	customer->Assign_Destination(&Map[Pad_Coord(bay, *data, pad)]);
	return(true);
}


/// <summary>
/// Returns whether a vehicle of the house may drive into the cell of the building because it is
/// an allied multi-pad repair bay. The centre cell of an odd-sized bay holds its tower and stays blocked.
/// </summary>
bool Repair_Bay_Lets_Through(BuildingClass const * bay, CellClass const * cell, HouseClass const * house)
{
	if (Repair_Pad_Count(bay->Class) == 0 || !bay->House->Is_Ally(house)) {
		return(false);
	}
	bool const tower_cell = bay->Class->Width() % 2 == 1 && bay->Class->Height() % 2 == 1 && cell->CellID == bay->Center_Coord().As_Cell();
	return(!tower_cell);
}


// Rolls a vehicle that ended its drive near the pad point onto that point at its own speed, easing in.
static void Glide_Onto_Pad(UnitClass * unit, Coord const & target)
{
	Coord pos = unit->PositionCoord;
	int const dx = target.X - pos.X;
	int const dy = target.Y - pos.Y;
	int const dist = (int)std::sqrt(double(dx) * dx + double(dy) * dy);
	if (dist == 0) {
		return;
	}

	int top = std::max(4, unit->Get_Max_Speed());
	// The drive's last step to the cell centre is short, so the first glide step covers it as well.
	Coord const cell_centre = Map[pos].Cell_Coord();
	if (pos.X == cell_centre.X && pos.Y == cell_centre.Y) {
		top *= 2;
	}
	int const step = std::min(dist, std::max(3, int(top * std::sqrt(std::min(dist, 96) / 96.0))));
	pos.X += dx * step / dist;
	pos.Y += dy * step / dist;
	if (step == dist) {
		pos.X = target.X;
		pos.Y = target.Y;
	}
	unit->Mark(MARK_UP);
	unit->Set_Coord(pos);
	unit->Mark(MARK_DOWN);
}


// Sends a repaired vehicle off its pad: to where the AI had it going, to the bay's rally point, or two cells aside.
static void Leave_Pad(BuildingClass * bay, RepairBayTypeData const & data, int pad, UnitClass * unit)
{
	if (unit->ArchiveTarget != NULL && !unit->House->Is_Human_Player()) {
		unit->Assign_Mission(MISSION_MOVE);
		unit->Assign_Destination(unit->ArchiveTarget);
		unit->ArchiveTarget = NULL;
		return;
	}
	Cell exit_cell = Pad_Coord(bay, data, pad).As_Cell() + Cell(data.PadX[pad] < 0 ? -2 : 2, 0);
	auto rally_point = bay->Rally_Point_For(unit);
	if (rally_point != NULL && unit->Is_In_Same_Zone(rally_point->Center_Coord().As_Cell())) {
		exit_cell = rally_point->Center_Coord().As_Cell();
	}
	unit->Assign_Mission(MISSION_MOVE);
	unit->Assign_Destination(&Map[exit_cell]);
}


/// <summary>
/// Runs every pad of a multi-pad repair bay for one frame: moves each arm between rest and work,
/// repairs the vehicle on a working pad one step per repair interval, and sends it off the pad
/// once it is fully repaired. Does nothing for any other building.
/// </summary>
void Repair_Pads_AI(BuildingClass * bay)
{
	RepairBayTypeData const * data = Type_Data(bay->Class);
	if (data == nullptr || data->PadCount == 0) {
		return;
	}
	if (bay->IsInLimbo || bay->BState == BSTATE_CONSTRUCTION || bay->Mission == MISSION_CONSTRUCTION || bay->Mission == MISSION_DECONSTRUCTION) {
		return;
	}

	RepairBayState & state = States().Fetch(bay);
	int const extend = data->ArmExtendFrames;
	int const work = data->ArmWorkFrames;
	int const step_time = std::max(1, int(Rule->URepairRate * TICKS_PER_MINUTE));
	bool const arm_tick = (Frame % 2) == 0;

	for (int pad = 0; pad < data->PadCount; pad++) {
		UnitClass * unit = Pad_Unit(bay, *data, pad);
		bool const damaged = unit != NULL && unit->Strength < (int)unit->Class->MaxStrength;
		if (unit == NULL || !damaged || unit->House->Available_Money() >= unit->Class->Repair_Cost()) {
			state.NoCash[pad] = false;
		}
		bool const busy = damaged && bay->IsOn && !state.NoCash[pad];

		if (unit != NULL) {
			Glide_Onto_Pad(unit, Pad_Coord(bay, *data, pad));
		}

		int & frame = state.ArmFrame[pad];
		if (arm_tick) {
			if (busy) {
				frame = frame < extend - 1 ? frame + 1 : extend + ((frame >= extend ? frame - extend + 1 : 0) % work);
			} else if (frame >= extend) {
				frame = extend - 1;
			} else if (frame > 0) {
				frame--;
			}
		}

		BAnimType const slot = BAnimType(BANIM_ACTIVE_ONE + pad);
		if (bay->Anims[slot] == NULL) {
			bay->Begin_Anim(slot, bay->HealthRatio <= Rule->ConditionYellow);
		}
		if (bay->Anims[slot] != NULL) {
			bay->Anims[slot]->Set_Rate(0);
			bay->Anims[slot]->Set_Stage(frame);
		}

		if (unit == NULL) {
			state.Timer[pad] = 0;
			continue;
		}

		if (!damaged) {
			if (frame == 0) {
				Leave_Pad(bay, *data, pad, unit);
			}
			continue;
		}

		if (frame < extend || ++state.Timer[pad] < step_time) {
			continue;
		}
		state.Timer[pad] = 0;

		switch (bay->Transmit_Message(RADIO_REPAIR, unit)) {
			case RADIO_CANT:
				state.NoCash[pad] = true;
				if (bay->IsOwnedByPlayer) Speak(VOX_NO_CASH);
				break;

			case RADIO_ALL_DONE:
				if (bay->IsOwnedByPlayer) Speak(VOX_UNIT_REPAIRED);
				break;

			default:
				break;
		}
	}
}


void Repair_Bay_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	States().Remove(object);
}


void Repair_Bay_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, RepairBayTypeData & data) {
		s.Serialize(data.IsDockingOffset);
		s.Serialize(data.DockingOffsetX);
		s.Serialize(data.DockingOffsetY);
		s.Serialize(data.DockingOffsetZ);
		s.Serialize(data.PadCount);
		s.Serialize(data.PadX);
		s.Serialize(data.PadY);
		s.Serialize(data.ArmExtendFrames);
		s.Serialize(data.ArmWorkFrames);
	});
	States().Serialize(stream, [](SaveStreamClass & s, RepairBayState & state) {
		s.Serialize(state.ArmFrame);
		s.Serialize(state.Timer);
		s.Serialize(state.NoCash);
	});
}


void Repair_Bay_Post_Load(void)
{
	Types().Reindex();
	States().Reindex();
}
