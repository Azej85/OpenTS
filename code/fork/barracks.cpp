/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/barracks.h"

#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "crc.h"
#include "findmake.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "house.h"
#include "infantry.h"
#include "infatype.h"
#include "rules.h"
#include "savestream.h"

#include <algorithm>


static constexpr int MAX_WAITING = 8;

// Frames to wait before a soldier that could not leave tries again.
static constexpr int RETRY_DELAY = 15;


struct BarracksTypeData
{
	bool HasSpawnPoint = false;
	int SpawnX = 0;
	int SpawnY = 0;
	int SpawnZ = 0;
	int ExitDelay = 0;
	bool ConvertsInfantry = false;
};


struct ConvertibleTypeData
{
	InfantryTypeClass * ConvertsTo = nullptr;
};


// Soldiers wait in limbo in queue order; the first one leaves once Frame reaches ReleaseFrame.
struct BarracksState
{
	TechnoClass * Waiting[MAX_WAITING] {};
	int WaitingCount = 0;
	int ReleaseFrame = 0;

	// Frame at which the soldier inside becomes ConvertTarget; 0 while nobody is being converted.
	int ConvertFrame = 0;
	InfantryTypeClass * ConvertTarget = nullptr;
};


static SideTable<BarracksTypeData> & Types(void)
{
	static SideTable<BarracksTypeData> * table = new SideTable<BarracksTypeData>;
	return(*table);
}


static SideTable<ConvertibleTypeData> & Convertibles(void)
{
	static SideTable<ConvertibleTypeData> * table = new SideTable<ConvertibleTypeData>;
	return(*table);
}


static SideTable<BarracksState> & States(void)
{
	static SideTable<BarracksState> * table = new SideTable<BarracksState>;
	return(*table);
}


// Set while the module itself sends a waiting soldier out, so Barracks_Hold_Exit lets it pass.
static bool Releasing = false;


/// <summary>
/// Reads Ext.SpawnPoint=, Ext.ExitDelay= and Ext.ConvertsInfantry=. A key the INI omits keeps
/// the value an earlier INI gave the type.
/// </summary>
void Barracks_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("SpawnPoint"))
		&& !ini.Is_Present(name, FORK_INI_KEY("ExitDelay"))
		&& !ini.Is_Present(name, FORK_INI_KEY("ConvertsInfantry"))) {
		return;
	}

	BarracksTypeData & data = Types().Fetch(type);
	if (ini.Is_Present(name, FORK_INI_KEY("SpawnPoint"))) {
		TPoint3D<int> const point = ini.Get_Point(name, FORK_INI_KEY("SpawnPoint"), TPoint3D<int>(data.SpawnX, data.SpawnY, data.SpawnZ));
		data.SpawnX = point.X;
		data.SpawnY = point.Y;
		data.SpawnZ = point.Z;
		data.HasSpawnPoint = true;
	}
	data.ExitDelay = std::max(0, ini.Get_Int(name, FORK_INI_KEY("ExitDelay"), data.ExitDelay));
	data.ConvertsInfantry = ini.Get_Bool(name, FORK_INI_KEY("ConvertsInfantry"), data.ConvertsInfantry);
}


void Barracks_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	BarracksTypeData const * data = Types().Find(type);
	if (data == nullptr) {
		return;
	}
	crc(data->HasSpawnPoint);
	crc(data->SpawnX);
	crc(data->SpawnY);
	crc(data->SpawnZ);
	crc(data->ExitDelay);
	crc(data->ConvertsInfantry);
}


/// <summary>
/// Reads Ext.ConvertsTo=. A soldier whose type names another infantry type may enter a
/// converting barracks of an allied owner.
/// </summary>
void Barracks_Read_INI(InfantryTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("ConvertsTo"))) {
		return;
	}
	ConvertibleTypeData & data = Convertibles().Fetch(type);
	data.ConvertsTo = TGet_Class(ini, name, FORK_INI_KEY("ConvertsTo"), data.ConvertsTo);
	if (data.ConvertsTo == type) {
		data.ConvertsTo = nullptr;
	}
}


void Barracks_Compute_CRC(InfantryTypeClass const * type, CRCEngine & crc)
{
	ConvertibleTypeData const * data = Convertibles().Find(type);
	if (data != nullptr && data->ConvertsTo != nullptr) {
		crc(data->ConvertsTo->Fetch_ID());
	}
}


/// <summary>
/// Moves the coordinate a soldier appears at to the barracks type's Ext.SpawnPoint=, measured
/// from the top corner of the foundation. Leaves it unchanged for every other building.
/// </summary>
void Barracks_Spawn_Coord(BuildingClass const * barracks, Coord & exitcoord)
{
	BarracksTypeData const * data = Types().Find(barracks->Class);
	if (data == nullptr || !data->HasSpawnPoint) {
		return;
	}
	exitcoord = barracks->PositionCoord + Coord(data->SpawnX - CELL_LEPTON / 2, data->SpawnY - CELL_LEPTON / 2, data->SpawnZ);
}


/// <summary>
/// Moves a soldier that has just left the barracks onto the exact Ext.SpawnPoint=, which
/// Unlimbo moves to the nearest infantry spot of the cell. Does nothing for other buildings.
/// </summary>
void Barracks_Place_At_Spawn(BuildingClass const * barracks, TechnoClass * techno)
{
	BarracksTypeData const * data = Types().Find(barracks->Class);
	if (data == nullptr || !data->HasSpawnPoint || techno->IsInLimbo) {
		return;
	}
	Coord spawn = techno->PositionCoord;
	Barracks_Spawn_Coord(barracks, spawn);
	techno->Mark(MARK_UP);
	techno->Set_Coord(spawn);
	techno->Mark(MARK_DOWN);
}


static void Start_Wait(BuildingClass * barracks, BarracksState & state, int delay)
{
	state.ReleaseFrame = Frame + delay;
	if (delay > 0) {
		barracks->Begin_Anim(BANIM_PRE_PRODUCTION, barracks->HealthRatio <= Rule->ConditionYellow);
	}
}


static bool Enqueue(BuildingClass * barracks, TechnoClass * techno)
{
	BarracksTypeData const * data = Types().Find(barracks->Class);
	int const delay = data != nullptr ? data->ExitDelay : 0;
	BarracksState & state = States().Fetch(barracks);
	if (state.WaitingCount >= MAX_WAITING) {
		return(false);
	}
	state.Waiting[state.WaitingCount++] = techno;
	if (state.WaitingCount == 1) {
		Start_Wait(barracks, state, delay);
	}
	return(true);
}


/// <summary>
/// Keeps a soldier that is about to leave a barracks with Ext.ExitDelay= inside while the
/// pre-production animation plays, and returns true when it did. The soldier stays in limbo
/// until Barracks_AI sends it out. Returns false, and keeps nothing, for every other building
/// and when the queue is full.
/// </summary>
bool Barracks_Hold_Exit(BuildingClass * barracks, TechnoClass * techno)
{
	if (Releasing || techno == nullptr || techno->RTTI != RTTI_INFANTRY) {
		return(false);
	}
	BarracksTypeData const * data = Types().Find(barracks->Class);
	if (data == nullptr || data->ExitDelay <= 0) {
		return(false);
	}
	return(Enqueue(barracks, techno));
}


static InfantryTypeClass * Conversion_Of(AbstractClass const * object)
{
	if (object == nullptr || object->RTTI != RTTI_INFANTRY) {
		return(nullptr);
	}
	ConvertibleTypeData const * data = Convertibles().Find(((InfantryClass const *)object)->Class);
	return(data != nullptr ? data->ConvertsTo : nullptr);
}


/// <summary>
/// Returns true when the building converts infantry and the object is a soldier whose type has
/// Ext.ConvertsTo=. The caller still checks the owner and whether the building is free.
/// </summary>
bool Barracks_Accepts(BuildingClass const * barracks, AbstractClass const * object)
{
	BarracksTypeData const * data = Types().Find(barracks->Class);
	return(data != nullptr && data->ConvertsInfantry && Conversion_Of(object) != nullptr);
}


/// <summary>
/// Runs MISSION_REPAIR for a converting barracks: the soldier inside becomes its Ext.ConvertsTo=
/// type after that type's build time, then leaves like a newly built soldier. Returns the
/// frames until the next call.
/// </summary>
int Barracks_Convert_Mission(BuildingClass * barracks)
{
	BarracksState & state = States().Fetch(barracks);
	FootClass * inside = barracks->Cargo.Attached_Object();
	if (inside == nullptr) {
		state.ConvertFrame = 0;
		barracks->Assign_Mission(MISSION_GUARD);
		return(1);
	}

	if (state.ConvertFrame == 0) {
		state.ConvertTarget = Conversion_Of(inside);
		if (state.ConvertTarget == nullptr) {
			Enqueue(barracks, barracks->Cargo.Detach_Object());
			barracks->Assign_Mission(MISSION_GUARD);
			return(1);
		}
		state.ConvertFrame = Frame + std::max(1, state.ConvertTarget->Time_To_Build());

		// Production must not wait for the soldier inside, so the building keeps no radio contact with it.
		if (barracks->In_Radio_Contact()) {
			barracks->Transmit_Message(RADIO_OVER_OUT);
		}
		return(1);
	}

	if (Frame < state.ConvertFrame || state.WaitingCount >= MAX_WAITING) {
		return(RETRY_DELAY);
	}

	InfantryClass * converted = new InfantryClass(state.ConvertTarget, barracks->House);
	if (converted == nullptr) {
		return(RETRY_DELAY);
	}
	FootClass * old = barracks->Cargo.Detach_Object();
	delete old;
	state.ConvertFrame = 0;
	state.ConvertTarget = nullptr;
	Enqueue(barracks, converted);
	barracks->Assign_Mission(MISSION_GUARD);
	return(1);
}


/// <summary>
/// Sends the first waiting soldier out once its wait has passed. A soldier that cannot leave
/// yet tries again a little later.
/// </summary>
void Barracks_AI(BuildingClass * barracks)
{
	BarracksState * state = States().Find(barracks);
	if (state == nullptr || state->WaitingCount == 0 || Frame < state->ReleaseFrame) {
		return;
	}

	TechnoClass * techno = state->Waiting[0];
	InfantryType const building = barracks->House->BuildInfantry;
	Releasing = true;
	int const result = barracks->Exit_Object(techno);
	Releasing = false;
	barracks->House->BuildInfantry = building;

	if (result != 2) {
		state->ReleaseFrame = Frame + RETRY_DELAY;
		return;
	}

	std::move(state->Waiting + 1, state->Waiting + state->WaitingCount, state->Waiting);
	state->Waiting[--state->WaitingCount] = nullptr;
	if (state->WaitingCount > 0) {
		BarracksTypeData const * data = Types().Find(barracks->Class);
		Start_Wait(barracks, *state, data != nullptr ? data->ExitDelay : 0);
	} else {
		barracks->End_Anim(BANIM_PRE_PRODUCTION);
	}
}


void Barracks_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Convertibles().Remove(object);
	States().Remove(object);
}


void Barracks_Detach_All(AbstractClass const * target)
{
	States().For_Each([target](AbstractClass *, BarracksState & state) {
		int kept = 0;
		for (int index = 0; index < state.WaitingCount; index++) {
			if (state.Waiting[index] != target) {
				state.Waiting[kept++] = state.Waiting[index];
			}
		}
		for (int index = kept; index < state.WaitingCount; index++) {
			state.Waiting[index] = nullptr;
		}
		state.WaitingCount = kept;
	});
}


void Barracks_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, BarracksTypeData & data) {
		s.Serialize(data.HasSpawnPoint);
		s.Serialize(data.SpawnX);
		s.Serialize(data.SpawnY);
		s.Serialize(data.SpawnZ);
		s.Serialize(data.ExitDelay);
		s.Serialize(data.ConvertsInfantry);
	});
	Convertibles().Serialize(stream, [](SaveStreamClass & s, ConvertibleTypeData & data) {
		s.Serialize(data.ConvertsTo);
	});
	States().Serialize(stream, [](SaveStreamClass & s, BarracksState & state) {
		s.Serialize(state.Waiting);
		s.Serialize(state.WaitingCount);
		s.Serialize(state.ReleaseFrame);
		s.Serialize(state.ConvertFrame);
		s.Serialize(state.ConvertTarget);
	});
}


void Barracks_Post_Load(void)
{
	Types().Reindex();
	Convertibles().Reindex();
	States().Reindex();
}
