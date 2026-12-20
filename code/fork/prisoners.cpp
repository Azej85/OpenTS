/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/prisoners.h"

#include "_map.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "fork/barracks.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "infantry.h"
#include "infatype.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cstring>


static constexpr int MAX_PRISONERS = 8;

// A vehicle loads a pinned soldier from this distance, in leptons.
static constexpr int LOAD_DISTANCE = CELL_LEPTON * 3 / 2;

// An idle vehicle looks for pinned soldiers this far away, in leptons, once every SCAN_INTERVAL frames.
static constexpr int SCAN_DISTANCE = CELL_LEPTON * 5;
static constexpr int SCAN_INTERVAL = 15;

// A carrier fills at most this many trailers behind it.
static constexpr int MAX_CARS = 8;

// A carrier waiting for an occupied prisoner dock stops this far from it, in leptons.
static constexpr int QUEUE_DISTANCE = CELL_LEPTON * 4;


struct PrisonerTypeData
{
	int Capacity = 0;
};


struct PrisonerState
{
	InfantryClass * Prisoners[MAX_PRISONERS] {};
	int Count = 0;

	// The soldier of a collect order or the barracks of a drop-off order.
	TechnoClass * Target = nullptr;

	// Where the vehicle last loaded a prisoner; it drives back there after a drop-off.
	Cell Home = CELL_NONE;

	// The frame the drop-off order was given; the earliest order at a dock unloads first.
	long Ticket = 0;
};


static SideTable<PrisonerTypeData> & Types(void)
{
	static SideTable<PrisonerTypeData> * table = new SideTable<PrisonerTypeData>;
	return(*table);
}


static SideTable<PrisonerState> & States(void)
{
	static SideTable<PrisonerState> * table = new SideTable<PrisonerState>;
	return(*table);
}


static int Capacity(UnitClass const * unit)
{
	PrisonerTypeData const * data = Types().Find(unit->Class);
	return(data != nullptr ? data->Capacity : 0);
}


static int Prisoner_Count(UnitClass const * unit)
{
	PrisonerState const * state = States().Find(unit);
	return(state != nullptr ? state->Count : 0);
}


// Returns the next vehicle of the carrier's line that holds prisoners: its trailer behind, or null.
static UnitClass * Next_Car(UnitClass const * car)
{
	UnitClass * trailer = car->FollowingMe;
	return(trailer != nullptr && trailer != car && Is_Trailer(trailer) ? trailer : nullptr);
}


// Calls the function for the carrier and each trailer it pulls, front to back.
template<typename F>
static void For_Each_Car(UnitClass const * unit, F function)
{
	UnitClass * car = (UnitClass *)unit;
	for (int link = 0; car != nullptr && link <= MAX_CARS; link++) {
		function(car);
		car = Next_Car(car);
	}
}


// Free places for prisoners in the carrier and the trailers it pulls.
static int Room(UnitClass const * unit)
{
	int room = 0;
	For_Each_Car(unit, [&room](UnitClass * car) { room += Capacity(car) - Prisoner_Count(car); });
	return(room);
}


// Prisoners held in the carrier and the trailers it pulls.
static int Total_Count(UnitClass const * unit)
{
	int count = 0;
	For_Each_Car(unit, [&count](UnitClass * car) { count += Prisoner_Count(car); });
	return(count);
}


// Puts the soldier, already in limbo, into the first vehicle of the line with a free place.
static bool Stow(UnitClass * unit, InfantryClass * soldier)
{
	UnitClass * car = unit;
	for (int link = 0; car != nullptr && link <= MAX_CARS; link++, car = Next_Car(car)) {
		if (Prisoner_Count(car) < Capacity(car)) {
			PrisonerState & state = States().Fetch(car);
			state.Prisoners[state.Count++] = soldier;
			return(true);
		}
	}
	return(false);
}


/// <summary>
/// Reads Ext.PrisonerCapacity=, the number of pinned soldiers the vehicle carries at once.
/// </summary>
void Prisoners_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("PrisonerCapacity"))) {
		return;
	}
	PrisonerTypeData & data = Types().Fetch(type);
	data.Capacity = std::clamp(ini.Get_Int(name, FORK_INI_KEY("PrisonerCapacity"), data.Capacity), 0, MAX_PRISONERS);
}


void Prisoners_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc)
{
	PrisonerTypeData const * data = Types().Find(type);
	if (data != nullptr) {
		crc(data->Capacity);
	}
}


static bool Can_Collect(UnitClass const * unit, ObjectClass const * object)
{
	if (object == nullptr || object->RTTI != RTTI_INFANTRY || Room(unit) <= 0) {
		return(false);
	}
	InfantryClass const * soldier = (InfantryClass const *)object;
	return(!soldier->IsInLimbo && soldier->IsActive && soldier->Strength > 0 && !soldier->Class->IsCyborg
		&& soldier->Is_Immobilized() && !unit->House->Is_Ally(soldier));
}


static bool Can_Drop_Off(UnitClass const * unit, ObjectClass const * object)
{
	if (object == nullptr || object->RTTI != RTTI_BUILDING || Total_Count(unit) == 0) {
		return(false);
	}
	BuildingClass const * barracks = (BuildingClass const *)object;
	return(!barracks->IsInLimbo && barracks->IsActive && barracks->Strength > 0 && barracks->House == unit->House
		&& Barracks_Prisoner_Room(barracks) > 0);
}


/// <summary>
/// Returns the order a click on the object gives the vehicle: MISSION_COLLECT for a pinned enemy
/// soldier it has room for, MISSION_DROP_OFF for a barracks of its owner with room for prisoners
/// while it carries any, and MISSION_NONE otherwise.
/// </summary>
MissionType Prisoner_Order(UnitClass const * unit, ObjectClass const * object)
{
	if (Capacity(unit) == 0 || Is_Trailer(unit)) {
		return(MISSION_NONE);
	}
	if (Can_Collect(unit, object)) {
		return(MISSION_COLLECT);
	}
	if (Can_Drop_Off(unit, object)) {
		return(MISSION_DROP_OFF);
	}
	return(MISSION_NONE);
}


/// <summary>
/// Records the soldier of a collect order or the barracks of a drop-off order, and returns where
/// the vehicle drives: next to the barracks for a drop-off, the target itself otherwise.
/// </summary>
AbstractClass * Prisoners_Destination(UnitClass * unit, AbstractClass * target)
{
	if (target == NULL || Capacity(unit) == 0) {
		return(target);
	}
	ObjectClass * object = dynamic_cast<ObjectClass *>(target);
	bool const collect = unit->Mission == MISSION_COLLECT || unit->MissionQueue == MISSION_COLLECT;
	bool const drop_off = unit->Mission == MISSION_DROP_OFF || unit->MissionQueue == MISSION_DROP_OFF;
	if (collect && Can_Collect(unit, object)) {
		States().Fetch(unit).Target = (TechnoClass *)object;
	} else if (drop_off && Can_Drop_Off(unit, object)) {
		PrisonerState & state = States().Fetch(unit);
		if (state.Target != object || state.Ticket == 0) {
			state.Ticket = Frame + 1;
		}
		state.Target = (TechnoClass *)object;
		Cell const dock = Barracks_Prisoner_Dock((BuildingClass const *)object);
		if (dock != CELL_NONE) {
			return(&Map[dock]);
		}
		Cell const cell = unit->Nearby_Location((TechnoClass *)object);
		if (cell != CELL_NONE) {
			return(&Map[cell]);
		}
	}
	return(target);
}


static BuildingClass * Nearest_Drop_Off(UnitClass const * unit)
{
	BuildingClass * best = nullptr;
	int best_distance = 0;
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (Can_Drop_Off(unit, building)) {
			int const distance = unit->Distance(building);
			if (best == nullptr || distance < best_distance) {
				best = building;
				best_distance = distance;
			}
		}
	}
	return(best);
}


static void Order(UnitClass * unit, MissionType mission, AbstractClass * target)
{
	unit->Assign_Mission(mission);
	unit->Assign_Destination(target);
	unit->Commence();
}


// Counts the carriers ordered to the same dock earlier than this one that have not finished unloading.
static int Ahead_In_Queue(UnitClass const * unit, BuildingClass const * barracks)
{
	PrisonerState const * mine = States().Find(unit);
	long const ticket = mine != nullptr ? mine->Ticket : 0;
	int ahead = 0;
	for (int index = 0; index < Units.Count(); index++) {
		UnitClass const * other = Units[index];
		if (other == unit || !other->IsActive || other->IsInLimbo || other->Mission != MISSION_DROP_OFF) {
			continue;
		}
		PrisonerState const * state = States().Find(other);
		if (state == nullptr || state->Target != barracks) {
			continue;
		}
		if (state->Ticket < ticket || (state->Ticket == ticket && other->Fetch_ID() < unit->Fetch_ID())) {
			ahead++;
		}
	}
	return(ahead);
}


static bool Next_To(UnitClass const * unit, BuildingClass const * building)
{
	Cell const cell = unit->Get_Cell();
	Cell const origin = building->Get_Cell();
	return(cell.X >= origin.X - 1 && cell.X <= origin.X + building->Class->Width()
		&& cell.Y >= origin.Y - 1 && cell.Y <= origin.Y + building->Class->Height());
}


/// <summary>
/// Drives to the soldier of the collect order and takes it aboard once within reach. A full vehicle
/// then heads for the nearest barracks of its owner that has room for prisoners. The order ends,
/// with the vehicle idle, when the soldier frees itself, dies or no longer fits.
/// </summary>
int UnitClass::Do_MISSION_COLLECT(void)
{
	int const delay = Current_Mission_Control().Normal_Delay();
	PrisonerState & state = States().Fetch(this);
	TechnoClass * target = state.Target;
	if (!Can_Collect(this, target)) {
		state.Target = nullptr;
		Enter_Idle_Mode();
		return(delay);
	}

	if (Distance(target) > LOAD_DISTANCE) {
		if (NavCom == NULL && !Locomotion->Is_Moving()) {
			Assign_Destination(target);
		}
		return(1);
	}

	InfantryClass * soldier = (InfantryClass *)target;
	soldier->Remove_From_Team();
	soldier->Limbo();
	Stow(this, soldier);
	// Stowing may add a trailer to the table, which moves the entries.
	PrisonerState & loaded = States().Fetch(this);
	loaded.Target = nullptr;
	loaded.Home = Get_Cell();
	Assign_Destination(NULL);

	if (Room(this) <= 0) {
		BuildingClass * barracks = Nearest_Drop_Off(this);
		if (barracks != nullptr) {
			Order(this, MISSION_DROP_OFF, barracks);
			return(1);
		}
	}
	Enter_Idle_Mode();
	return(1);
}


/// <summary>
/// Drives next to the barracks of the drop-off order and hands it as many prisoners as it has room
/// for, then drives back to where the vehicle last loaded a prisoner. The order ends, with the
/// vehicle idle, when the barracks is lost or has no room left.
/// </summary>
int UnitClass::Do_MISSION_DROP_OFF(void)
{
	int const delay = Current_Mission_Control().Normal_Delay();
	PrisonerState & state = States().Fetch(this);
	BuildingClass * barracks = dynamic_cast<BuildingClass *>(state.Target);
	if (!Can_Drop_Off(this, barracks)) {
		state.Target = nullptr;
		Enter_Idle_Mode();
		return(delay);
	}

	Cell const dock = Barracks_Prisoner_Dock(barracks);
	if (dock != CELL_NONE) {
		// Carriers queue for an occupied dock and drive in one at a time, in the order they were sent.
		if (state.Ticket == 0) {
			state.Ticket = Frame + 1;
		}
		if (Ahead_In_Queue(this, barracks) > 0) {
			if (Distance(&Map[dock]) <= QUEUE_DISTANCE) {
				if (NavCom != NULL) {
					Assign_Destination(NULL);
				}
			} else if (NavCom == NULL && !Locomotion->Is_Moving()) {
				Assign_Destination(&Map[dock]);
			}
			return(TICKS_PER_SECOND / 2);
		}
		if (Get_Cell() != dock || Locomotion->Is_Moving()) {
			if (NavCom == NULL && !Locomotion->Is_Moving()) {
				Assign_Destination(&Map[dock]);
			}
			return(1);
		}
		// A carrier without trailers turns its back to the station, where its chambers open.
		if (Next_Car(this) == nullptr) {
			DirType const away = DirType(Dir256((Direction(barracks).As_Dir256() + 128) & 0xFF));
			int const off = (signed char)(PrimaryFacing.Current().As_Dir256() - away.As_Dir256());
			if (off > 4 || off < -4) {
				Locomotion->Do_Turn(away);
				return(1);
			}
		}
	} else if (!Next_To(this, barracks)) {
		if (NavCom == NULL && !Locomotion->Is_Moving()) {
			Assign_Destination(barracks);
		}
		return(1);
	}

	For_Each_Car(this, [barracks](UnitClass * car) {
		PrisonerState * held = States().Find(car);
		if (held == nullptr) {
			return;
		}
		int kept = 0;
		for (int index = 0; index < held->Count; index++) {
			if (!Barracks_Take_Prisoner(barracks, held->Prisoners[index])) {
				held->Prisoners[kept++] = held->Prisoners[index];
			}
		}
		std::fill(held->Prisoners + kept, held->Prisoners + MAX_PRISONERS, nullptr);
		held->Count = kept;
	});
	PrisonerState & done = States().Fetch(this);
	done.Target = nullptr;
	done.Ticket = 0;

	Cell home = done.Home;
	if (home == CELL_NONE && dock != CELL_NONE) {
		// A carrier with nowhere to return to clears the dock for the next one in the queue.
		Cell const middle = barracks->Center_Coord().As_Cell();
		Cell const ahead(dock.X + 3 * ((dock.X > middle.X) - (dock.X < middle.X)), dock.Y + 3 * ((dock.Y > middle.Y) - (dock.Y < middle.Y)));
		home = Map.Nearby_Location(ahead, Techno_Type_Class()->Speed, Map.Get_Cell_Zone(Get_Cell()));
	}
	if (home != CELL_NONE) {
		Order(this, MISSION_MOVE, &Map[home]);
	} else {
		Enter_Idle_Mode();
	}
	return(1);
}


/// <summary>
/// Sends an idle vehicle with room aboard to the nearest pinned enemy soldier within five cells.
/// Every machine of a network game runs this alike, so it gives orders directly.
/// </summary>
void Prisoners_AI(UnitClass * unit)
{
	if (Capacity(unit) == 0 || Is_Trailer(unit) || unit->IsInLimbo || (Frame + unit->Fetch_ID()) % SCAN_INTERVAL != 0) {
		return;
	}
	if (unit->Mission != MISSION_GUARD && unit->Mission != MISSION_GUARD_AREA) {
		return;
	}
	InfantryClass * best = nullptr;
	int best_distance = SCAN_DISTANCE + 1;
	for (int index = 0; index < Infantry.Count(); index++) {
		InfantryClass * soldier = Infantry[index];
		if (Can_Collect(unit, soldier)) {
			int const distance = unit->Distance(soldier);
			if (distance < best_distance) {
				best = soldier;
				best_distance = distance;
			}
		}
	}
	if (best != nullptr) {
		Order(unit, MISSION_COLLECT, best);
	}
}


/// <summary>
/// Puts a soldier held in limbo back on the map next to the given object, under its own owner,
/// and deletes it when no cell nearby takes it.
/// </summary>
void Release_Infantry(InfantryClass * soldier, TechnoClass const * place)
{
	Cell const cell = soldier->Nearby_Location(place);
	Coord coord = cell != CELL_NONE ? Map[cell].Closest_Free_Spot(Coord(cell, 0), false) : COORD_NONE;
	ScenarioInit++;
	bool const placed = coord != COORD_NONE && soldier->Unlimbo(coord, DIR_S);
	ScenarioInit--;
	if (!placed) {
		delete soldier;
		return;
	}
	soldier->Scatter(COORD_NONE, true);
}


/// <summary>
/// Frees every prisoner the vehicle carries next to it. Call it while the vehicle is still on the map.
/// Prisoners of a trailer destroyed by an enemy of its owner are rescued: they join the destroyer's
/// side. Any other prisoners go back to their own side.
/// </summary>
void Prisoners_Release(UnitClass * unit, TechnoClass const * source)
{
	PrisonerState * state = States().Find(unit);
	if (state == nullptr) {
		return;
	}
	int const count = state->Count;
	InfantryClass * prisoners[MAX_PRISONERS] {};
	std::copy(state->Prisoners, state->Prisoners + count, prisoners);
	std::fill(state->Prisoners, state->Prisoners + MAX_PRISONERS, nullptr);
	state->Count = 0;
	HouseClass * rescuer = nullptr;
	if (Is_Trailer(unit) && source != nullptr && source->House != nullptr && !source->House->Is_Ally(unit->House)) {
		rescuer = source->House;
	}
	for (int index = 0; index < count; index++) {
		InfantryClass * soldier = prisoners[index];
		if (rescuer != nullptr && soldier->House != rescuer) {
			InfantryClass * rescued = new InfantryClass(soldier->Class, rescuer);
			if (rescued != nullptr) {
				rescued->Strength = soldier->Strength;
				delete soldier;
				soldier = rescued;
			}
		}
		Release_Infantry(soldier, unit);
	}
}


/// <summary>
/// Fills a vehicle placed by the scenario with the prisoners the map lists for it. The map's
/// [Ext.PrisonerCargo] section names the vehicle by its key in the [Units] section and lists
/// infantry types, each optionally followed by a colon and the house it belongs to (Neutral when
/// left out), for example 3=E1NOD:Nod,CIV1,CIV2. Types beyond the vehicle's room are ignored.
/// </summary>
void Prisoners_Read_Map_Cargo(UnitClass * unit, CCINIClass const & ini, char const * entry)
{
	static char const * const SECTION = "Ext.PrisonerCargo";
	if (Capacity(unit) == 0 || !ini.Is_Present(SECTION, entry)) {
		return;
	}
	char buffer[512];
	ini.Get_String(SECTION, entry, "", buffer, sizeof(buffer));
	char * next = nullptr;
	for (char * token = strtok_s(buffer, ",", &next); token != nullptr; token = strtok_s(nullptr, ",", &next)) {
		if (Prisoner_Count(unit) >= Capacity(unit)) {
			break;
		}
		char * house_name = strchr(token, ':');
		if (house_name != nullptr) {
			*house_name++ = '\0';
		}
		InfantryType const id = InfantryTypeClass::From_Name(token);
		InfantryTypeClass * type = id != INFANTRY_NONE ? InfantryTypes[id] : nullptr;
		HouseClass * house = House_From_Name(house_name != nullptr ? house_name : "Neutral");
		if (type == nullptr || house == nullptr) {
			continue;
		}
		InfantryClass * soldier = new InfantryClass(type, house);
		if (soldier == nullptr) {
			break;
		}
		PrisonerState & state = States().Fetch(unit);
		state.Prisoners[state.Count++] = soldier;
	}
}


/// <summary>
/// Is the vehicle on a collect or drop-off order that still has its soldier or barracks? Such an
/// order ends only through its own mission code, not when the vehicle arrives where it drove to.
/// </summary>
bool Prisoner_Order_Running(UnitClass const * unit)
{
	if (unit->Mission != MISSION_COLLECT && unit->Mission != MISSION_DROP_OFF) {
		return(false);
	}
	PrisonerState const * state = States().Find(unit);
	return(state != nullptr && state->Target != nullptr);
}


/// <summary>
/// Returns how many prisoners the vehicle itself holds, its trailers not counted.
/// </summary>
int Prisoners_Held(UnitClass const * unit)
{
	return(Prisoner_Count(unit));
}


void Prisoners_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);

	// Prisoners still held when their vehicle leaves the game leave it too, so none stays hidden and counted.
	PrisonerState const * found = States().Find(object);
	if (found == nullptr) {
		return;
	}
	PrisonerState const state = *found;
	States().Remove(object);
	for (int index = 0; index < state.Count; index++) {
		delete state.Prisoners[index];
	}
}


void Prisoners_Detach_All(AbstractClass const * target, bool all)
{
	States().For_Each([target, all](AbstractClass *, PrisonerState & state) {
		if (state.Target == target) {
			state.Target = nullptr;
		}
		// Prisoners are held in limbo, so they leave the hold only when they leave the game.
		if (!all) {
			return;
		}
		int kept = 0;
		for (int index = 0; index < state.Count; index++) {
			if (state.Prisoners[index] != target) {
				state.Prisoners[kept++] = state.Prisoners[index];
			}
		}
		std::fill(state.Prisoners + kept, state.Prisoners + MAX_PRISONERS, nullptr);
		state.Count = kept;
	});
}


void Prisoners_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, PrisonerTypeData & data) {
		s.Serialize(data.Capacity);
	});
	States().Serialize(stream, [](SaveStreamClass & s, PrisonerState & state) {
		s.Serialize(state.Prisoners);
		s.Serialize(state.Count);
		s.Serialize(state.Target);
		s.Serialize(state.Home);
		s.Serialize(state.Ticket);
	});
}


void Prisoners_Post_Load(void)
{
	Types().Reindex();
	States().Reindex();
}
