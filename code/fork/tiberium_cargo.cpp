/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/tiberium_cargo.h"

#include "_map.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "findmake.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "inline.h"
#include "savestream.h"
#include "tiberium.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cstdlib>


// What a trailer type's INI sets for the Tiberium it carries.
struct CargoTypeData
{
	// Credits a full trailer of this type pays at a refinery.
	int TiberiumCargo = 0;

	// The type the trailer becomes once it has paid; a full trailer type without one cannot deliver.
	UnitTypeClass * EmptyTrailer = nullptr;

	// The Tiberium a destroyed full trailer spills around itself; none spills when unset.
	TiberiumClass * SpillTiberium = nullptr;
};


// What a vehicle keeps while it delivers a trailer's Tiberium.
struct CargoUnitData
{
	// The refinery the vehicle is delivering to.
	BuildingClass * Refinery = nullptr;

	// Frames the vehicle has waited in the current step of the delivery.
	int Paid = 0;

	// For a trailer: credits its cargo has paid so far. It stays with the trailer, so a delivery that is
	// interrupted and ordered again pays only what is left.
	int Delivered = 0;
};


// Leptons the vehicle backs up each frame towards the docking pad.
static constexpr int DELIVER_REVERSE_STEP = 8;

// Largest turn of the trailer towards the pad each frame while the vehicle backs it in, in 1/256ths of a turn.
static constexpr int DELIVER_STRAIGHTEN_STEP = 3;

// Frames between two payments; a full trailer pays in DELIVER_PAYMENTS parts.
static constexpr int DELIVER_PAY_DELAY = 2;
static constexpr int DELIVER_PAYMENTS = 40;

// Cells east of the pad the vehicle drives to once its trailer is empty.
static constexpr int DELIVER_EXIT_CELLS = 5;

// Frames the vehicle waits for a blocked cell on its way back before it gives up.
static constexpr int DELIVER_BLOCKED_LIMIT = 150;

// Game frames a vehicle waits for its approach cell or a clear lane to the pad before it gives up.
static constexpr int DELIVER_WAIT_LIMIT = 900;

// Game frames a stalled route to the end of the bib strip may last before the vehicle heads for the bib directly.
static constexpr int DELIVER_STAGING_STALL = 60;

// Share of a destroyed trailer's cargo that lands on the ground, in percent, and how far it scatters.
static constexpr int SPILL_PERCENT = 100;
static constexpr int SPILL_RADIUS = 2 * CELL_LEPTON_W;


static SideTable<CargoTypeData> & Types(void)
{
	static SideTable<CargoTypeData> * table = new SideTable<CargoTypeData>;
	return(*table);
}


static SideTable<CargoUnitData> & Units_Data(void)
{
	static SideTable<CargoUnitData> * table = new SideTable<CargoUnitData>;
	return(*table);
}


static CargoTypeData const & Type_Data(UnitTypeClass const * type)
{
	static CargoTypeData const empty;
	CargoTypeData const * data = Types().Find(type);
	return(data != nullptr ? *data : empty);
}


static int Ground_Distance(Coord const & from, Coord const & to)
{
	return(Coord(to.X - from.X, to.Y - from.Y, 0).Length());
}


/// <summary>
/// Returns the credits a full trailer of the given type pays at a refinery, or 0 when it carries
/// no Tiberium or has no empty type to become.
/// </summary>
int Tiberium_Cargo(UnitTypeClass const * type)
{
	CargoTypeData const & data = Type_Data(type);
	return(data.EmptyTrailer != nullptr ? data.TiberiumCargo : 0);
}


BuildingClass * Delivery_Target(UnitClass const * unit)
{
	CargoUnitData const * data = Units_Data().Find(unit);
	return(data != nullptr ? data->Refinery : nullptr);
}


void Set_Delivery_Target(UnitClass const * unit, BuildingClass * refinery)
{
	if (refinery == nullptr) {
		Units_Data().Remove(unit);
		return;
	}
	CargoUnitData & data = Units_Data().Fetch(unit);
	if (data.Refinery != refinery) {
		data.Paid = 0;
	}
	data.Refinery = refinery;
}


// The centre of a refinery's docking pad, where a harvester stands to unload.
static Coord Pad_Coord(BuildingClass const * refinery)
{
	return(Map[refinery->Get_Cell() + Cell(2, 1)].Cell_Coord());
}


// Where the vehicle's centre stands when its trailer rests on the pad, facing east like a docked harvester.
static Coord Docked_Coord(UnitClass const * unit, BuildingClass const * refinery)
{
	return(Move_Coord(Pad_Coord(refinery), DirType(DIR_E), Coupled_Length(unit)));
}


/// <summary>
/// Returns the cell a delivering vehicle drives to before it turns east and backs its trailer
/// onto the refinery's docking pad: the bib cell east of the pad, which any vehicle may enter.
/// </summary>
Cell Delivery_Approach_Cell(UnitClass const * unit, BuildingClass const * refinery)
{
	(void)unit;
	return(refinery->Get_Cell() + Cell(3, 1));
}


// Returns the open cell just past the north or south end of the bib strip that lies nearer the
// vehicle, or CELL_NONE when the vehicle already stands in the strip's column or both are blocked.
static Cell Delivery_Staging_Cell(UnitClass const * unit, BuildingClass const * refinery)
{
	Cell const approach = Delivery_Approach_Cell(unit, refinery);
	if (unit->Get_Cell().X == approach.X) {
		return(CELL_NONE);
	}
	int const height = refinery->Class->Height();
	Cell const ends[2] = { refinery->Get_Cell() + Cell(3, -1), refinery->Get_Cell() + Cell(3, height) };
	Cell best = CELL_NONE;
	int best_distance = 0;
	for (Cell const & end : ends) {
		if (!Map.In_Radar(end) || unit->Can_Enter_Cell(&Map[end]) != MOVE_OK) {
			continue;
		}
		int const distance = Ground_Distance(unit->PositionCoord, end.As_Coord());
		if (best == CELL_NONE || distance < best_distance) {
			best = end;
			best_distance = distance;
		}
	}
	return(best);
}


/// <summary>
/// Returns whether this vehicle can deliver its trailer's Tiberium to the given object: the object
/// is a refinery of this vehicle's house on the map, and the vehicle leads its line and pulls a
/// single trailer that is on the map and still carries Tiberium.
/// </summary>
bool UnitClass::Can_Deliver_To(ObjectClass const * object) const
{
	BuildingClass const * refinery = dynamic_cast<BuildingClass const *>(object);
	if (refinery == NULL || !refinery->IsActive || refinery->IsInLimbo || refinery->Strength <= 0 || !refinery->Class->IsRefinery) {
		return(false);
	}
	if (refinery->House != House || IsFollowing || IsInLimbo) {
		return(false);
	}
	UnitClass const * trailer = FollowingMe;
	if (trailer == NULL || trailer->FollowingMe != NULL || trailer->IsInLimbo || !Is_Trailer_Type(trailer->Class)) {
		return(false);
	}
	return(Tiberium_Cargo(trailer->Class) > 0);
}


// Ends a delivery order and leaves the vehicle idle where it stands.
static int Abort_Delivery(UnitClass * unit, int delay)
{
	Set_Delivery_Target(unit, nullptr);
	unit->Assign_Destination(NULL);
	unit->Enter_Idle_Mode();
	return(delay);
}


// Returns whether the vehicle may back its centre into the cell. The refinery's cells and the cells
// its own trailer stands in are open to it; any other object blocks it.
static bool Delivery_Cell_Open(UnitClass const * unit, BuildingClass const * refinery, Cell const & cell)
{
	if (cell == unit->PositionCoord.As_Cell()) {
		return(true);
	}
	CellClass const & cellptr = Map[cell];
	bool cleared = false;
	for (ObjectClass const * obj = cellptr.Cell_Occupier(); obj != NULL; obj = obj->Next) {
		if (obj == unit || obj == unit->FollowingMe || obj == refinery) {
			cleared = true;
			continue;
		}
		if (obj->Is_Techno()) {
			return(false);
		}
	}
	return(cleared || unit->Can_Enter_Cell(&cellptr) == MOVE_OK);
}


// Asks allied units that stand idle in the cell to move away, as a refinery does for its harvester.
// Trailers and vehicles busy with a delivery stay where they are.
static void Clear_Delivery_Cell(UnitClass const * unit, BuildingClass const * refinery, Cell const & cell)
{
	for (ObjectClass * obj = Map[cell].Cell_Occupier(); obj != NULL; obj = obj->Next) {
		if (obj == unit || obj == unit->FollowingMe || obj == refinery || !obj->Is_Foot()) {
			continue;
		}
		UnitClass const * other = dynamic_cast<UnitClass const *>(obj);
		if (other != NULL && (Is_Trailer(other) || other->Mission == MISSION_DELIVER)) {
			continue;
		}
		TechnoClass const * techno = static_cast<TechnoClass const *>(obj);
		if (unit->House->Is_Ally(techno) && !static_cast<FootClass const *>(obj)->Locomotion->Is_Moving()) {
			obj->Scatter(COORD_NONE, true, true);
		}
	}
}


// Returns whether every cell from the far end of the docked trailer to the approach cell is open to the vehicle.
static bool Delivery_Lane_Open(UnitClass const * unit, BuildingClass const * refinery)
{
	Coord const start = Move_Coord(Pad_Coord(refinery), DirType(DIR_W), CELL_LEPTON_W / 2);
	int const length = Ground_Distance(start, Delivery_Approach_Cell(unit, refinery).As_Coord());
	for (int step = 0; step <= length; step += CELL_LEPTON_W / 2) {
		if (!Delivery_Cell_Open(unit, refinery, Move_Coord(start, DirType(DIR_E), step).As_Cell())) {
			return(false);
		}
	}
	return(true);
}


static void Clear_Delivery_Lane(UnitClass const * unit, BuildingClass const * refinery)
{
	Coord const start = Move_Coord(Pad_Coord(refinery), DirType(DIR_W), CELL_LEPTON_W / 2);
	int const length = Ground_Distance(start, Delivery_Approach_Cell(unit, refinery).As_Coord());
	for (int step = 0; step <= length; step += CELL_LEPTON_W / 2) {
		Clear_Delivery_Cell(unit, refinery, Move_Coord(start, DirType(DIR_E), step).As_Cell());
	}
}


// Puts an empty trailer in place of the full one the vehicle pulls. Returns false and changes nothing on failure.
static bool Empty_Trailer(UnitClass * unit)
{
	UnitClass * full = unit->FollowingMe;
	UnitTypeClass * empty_type = Type_Data(full->Class).EmptyTrailer;
	if (empty_type == nullptr) {
		return(false);
	}
	UnitClass * empty = (UnitClass *)empty_type->Create_One_Of(unit->House);
	if (empty == NULL) {
		return(false);
	}

	Coord const where = full->PositionCoord;
	Dir256 const face = full->PrimaryFacing.Current().As_Dir256();
	int const strength = std::max(1, full->Strength * (int)empty_type->MaxStrength / std::max(1, (int)full->Class->MaxStrength));

	unit->FollowingMe = NULL;
	full->IsFollowing = false;
	full->Limbo();

	ScenarioInit++;
	bool const placed = empty->Unlimbo(where, face);
	ScenarioInit--;
	if (!placed) {
		delete empty;
		ScenarioInit++;
		full->Unlimbo(where, face);
		ScenarioInit--;
		unit->FollowingMe = full;
		full->IsFollowing = true;
		return(false);
	}

	empty->Strength = std::min(strength, (int)empty_type->MaxStrength);
	unit->FollowingMe = empty;
	empty->IsFollowing = true;
	Clear_Trailer_Gap(empty);
	full->Delete_Me();
	return(true);
}


/// <summary>
/// Delivers the Tiberium of the single trailer this vehicle pulls to the refinery named by the
/// player's order. The vehicle drives to the cell east of the refinery, turns east and backs the
/// trailer onto the docking pad, where the house is paid the trailer's Ext.TiberiumCargo= in parts.
/// The trailer then becomes its Ext.EmptyTrailer= type and the vehicle pulls it clear. Idle allied
/// units on the cell east of the refinery or in the lane to the pad are asked to move away. The order
/// ends, with the vehicle idle, when the refinery or the cargo is lost, when the vehicle cannot
/// reach the cell east of the refinery, or when a unit blocks the way back for too long.
/// </summary>
int UnitClass::Do_MISSION_DELIVER(void)
{
	int const delay = Current_Mission_Control().Normal_Delay();
	BuildingClass * refinery = Delivery_Target(this);
	CargoUnitData * data = Units_Data().Find(this);
	bool const paying = Status >= 4 && data != nullptr;
	if (data == nullptr || (!paying && !Can_Deliver_To(refinery))) {
		return(Abort_Delivery(this, delay));
	}
	if (paying && (FollowingMe == NULL || !Can_Deliver_To(refinery))) {
		return(Abort_Delivery(this, delay));
	}

	Coord const docked = Docked_Coord(this, refinery);
	UnitClass * trailer = FollowingMe;

	switch (Status) {
		case 0: {
			data->Paid = 0;
			Cell const staging = Delivery_Staging_Cell(this, refinery);
			if (staging != CELL_NONE) {
				Assign_Destination(&Map[staging]);
				Status = 5;
				return(1);
			}
			if (NavCom == NULL) {
				Assign_Destination(&Map[Delivery_Approach_Cell(this, refinery)]);
			}
			Status = 1;
			return(1);
		}

		// The vehicle reaches the end of the bib strip first, so it drives onto the bib along the strip
		// and its trailer swings a quarter turn onto the pad. A stalled route skips this step.
		case 5:
			if (Locomotion->Is_Moving() || Locomotion->Is_Moving_Now()) {
				data->Paid = 0;
				return(1);
			}
			if (NavCom != NULL && (data->Paid += delay) <= DELIVER_STAGING_STALL) {
				return(delay);
			}
			data->Paid = 0;
			Assign_Destination(&Map[Delivery_Approach_Cell(this, refinery)]);
			Status = 1;
			return(1);

		// The vehicle must stand on the approach cell itself, or it would back towards the pad at an angle.
		case 1: {
			if (Locomotion->Is_Moving() || Locomotion->Is_Moving_Now()) {
				data->Paid = 0;
				return(1);
			}
			Cell const approach = Delivery_Approach_Cell(this, refinery);
			if (Get_Cell() != approach) {
				// A route that stalls in front of a blocked cell counts towards the wait limit too.
				if ((data->Paid += delay) > DELIVER_WAIT_LIMIT) {
					return(Abort_Delivery(this, delay));
				}
				if (!Delivery_Cell_Open(this, refinery, approach)) {
					Clear_Delivery_Cell(this, refinery, approach);
				} else if (NavCom == NULL) {
					Assign_Destination(&Map[approach]);
				}
				return(delay);
			}
			Assign_Destination(NULL);
			data->Paid = 0;
			Status = 2;
			return(1);
		}

		// The vehicle backs only when no other object stands between it and the pad.
		case 2:
			if (PrimaryFacing.Is_Rotating()) {
				return(1);
			}
			if (PrimaryFacing.Current().As_Dir256() != DIR_E) {
				Locomotion->Do_Turn(DirType(DIR_E));
				return(1);
			}
			if (!Delivery_Lane_Open(this, refinery)) {
				Clear_Delivery_Lane(this, refinery);
				if ((data->Paid += delay) > DELIVER_WAIT_LIMIT) {
					return(Abort_Delivery(this, delay));
				}
				return(delay);
			}
			data->Paid = 0;
			Status = 3;
			return(1);

		case 3: {
			int const left = Ground_Distance(PositionCoord, docked);
			if (left > 0) {
				Coord next = docked;
				if (left > DELIVER_REVERSE_STEP) {
					next = PositionCoord;
					next.X += (docked.X - PositionCoord.X) * DELIVER_REVERSE_STEP / left;
					next.Y += (docked.Y - PositionCoord.Y) * DELIVER_REVERSE_STEP / left;
				}
				next.Z = Map.Get_Height_GL(next);
				if (!Delivery_Cell_Open(this, refinery, next.As_Cell())) {
					if (++data->Paid > DELIVER_BLOCKED_LIMIT) {
						return(Abort_Delivery(this, delay));
					}
					return(1);
				}
				data->Paid = 0;
				if (next.As_Cell() != PositionCoord.As_Cell()) {
					Mark(MARK_UP);
					PositionCoord = next;
					Mark(MARK_DOWN);
				} else {
					PositionCoord = next;
				}
			}

			// The trailer swings straight behind the vehicle as it backs, so it reaches the pad facing east.
			Coord const hitch = Hitch_Coord();
			int const gap = Ground_Distance(trailer->PositionCoord, hitch);
			if (gap > 0) {
				int const line = ::Direction(trailer->PositionCoord, hitch).As_Dir256();
				int const turn = std::clamp((int)(signed char)(DIR_E - line), -DELIVER_STRAIGHTEN_STEP, DELIVER_STRAIGHTEN_STEP);
				Dir256 const facing = (Dir256)(line + turn);
				Coord spot = Move_Coord(hitch, DirType(facing).Right_180(), gap);
				spot.Z = Map.Get_Height_GL(spot);
				if (spot.As_Cell() != trailer->PositionCoord.As_Cell()) {
					trailer->Mark(MARK_UP);
					trailer->PositionCoord = spot;
					trailer->Mark(MARK_DOWN);
				} else {
					trailer->PositionCoord = spot;
				}
				trailer->PrimaryFacing.Set(DirType(facing));
			}
			if (left > 0 || trailer->PrimaryFacing.Current().As_Dir256() != DIR_E) {
				return(1);
			}
			Status = 4;
			return(1);
		}

		case 4: {
			int const cargo = Tiberium_Cargo(trailer->Class);
			CargoUnitData & load = Units_Data().Fetch(trailer);
			int const part = std::min(std::max(1, cargo / DELIVER_PAYMENTS), cargo - load.Delivered);
			if (part > 0) {
				House->Refund_Money(part, INCOME_HARVESTED);
				load.Delivered += part;
			}
			if (load.Delivered < cargo) {
				return(DELIVER_PAY_DELAY);
			}
			Empty_Trailer(this);
			Set_Delivery_Target(this, nullptr);

			// The vehicle pulls clear of the cell east of the refinery, where the next delivery starts.
			Cell const ahead = Move_Coord(PositionCoord, DirType(DIR_E), DELIVER_EXIT_CELLS * CELL_LEPTON_W).As_Cell();
			Cell const spot = Map.Nearby_Location(ahead, Class->Speed, -1, MZONE_NORMAL, IsOnBridge, Point2D(1,1), false, true);
			if (spot != CELL_NONE && spot != Get_Cell()) {
				Assign_Mission(MISSION_MOVE);
				Assign_Destination(&Map[spot]);
			} else {
				Enter_Idle_Mode();
			}
			return(delay);
		}

		default:
			return(Abort_Delivery(this, delay));
	}
}


/// <summary>
/// Reads Ext.TiberiumCargo=, Ext.EmptyTrailer= and Ext.SpillTiberium=. A key the INI omits keeps the value an earlier
/// INI gave the type; a Tiberium name the game does not know leaves the spill unset.
/// </summary>
void Tiberium_Cargo_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("TiberiumCargo")) && !ini.Is_Present(name, FORK_INI_KEY("EmptyTrailer"))
		&& !ini.Is_Present(name, FORK_INI_KEY("SpillTiberium"))) {
		return;
	}
	CargoTypeData & data = Types().Fetch(type);
	data.TiberiumCargo = std::max(0, ini.Get_Int(name, FORK_INI_KEY("TiberiumCargo"), data.TiberiumCargo));
	data.EmptyTrailer = TGet_Class(ini, name, FORK_INI_KEY("EmptyTrailer"), data.EmptyTrailer);

	char buffer[128];
	if (ini.Get_String(name, FORK_INI_KEY("SpillTiberium"), "", buffer, sizeof(buffer)) != 0) {
		data.SpillTiberium = nullptr;
		for (int index = 0; index < Tiberiums.Count(); index++) {
			if (stricmp(Tiberiums[index]->Name(), buffer) == 0) {
				data.SpillTiberium = Tiberiums[index];
			}
		}
	}
}


/// <summary>
/// Scatters part of a destroyed trailer's Tiberium cargo on the ground around it, as a destroyed silo does.
/// A trailer type without Ext.SpillTiberium= or without cargo spills nothing.
/// </summary>
void Spill_Tiberium_Cargo(UnitClass const * unit)
{
	CargoTypeData const * data = Types().Find(unit->Class);
	if (data == nullptr || data->SpillTiberium == nullptr || data->TiberiumCargo <= 0) {
		return;
	}
	TiberiumType const tiberium = (TiberiumType)data->SpillTiberium->Fetch_Heap_ID();
	int bales = data->TiberiumCargo * SPILL_PERCENT / 100 / std::max(1, data->SpillTiberium->CreditValue);
	while (bales-- > 0) {
		Coord const coord = Coord_Scatter(unit->PositionCoord, Random_Pick(0, SPILL_RADIUS), true);
		Map[coord].Place_Tiberium(tiberium, 1);
	}
}


void Tiberium_Cargo_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc)
{
	CargoTypeData const * data = Types().Find(type);
	if (data == nullptr) {
		return;
	}
	crc(data->TiberiumCargo);
	if (data->EmptyTrailer != nullptr) crc(data->EmptyTrailer->Fetch_ID());
	if (data->SpillTiberium != nullptr) crc(data->SpillTiberium->Fetch_Heap_ID());
}


void Tiberium_Cargo_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Units_Data().Remove(object);
}


/// <summary>
/// Ends every delivery to the target and forgets it as any type's empty trailer.
/// </summary>
void Tiberium_Cargo_Detach_All(AbstractClass const * target)
{
	Units_Data().For_Each([target](AbstractClass *, CargoUnitData & data) {
		if (data.Refinery == target) {
			data.Refinery = nullptr;
		}
	});
	Types().For_Each([target](AbstractClass *, CargoTypeData & data) {
		if (data.EmptyTrailer == target) {
			data.EmptyTrailer = nullptr;
		}
		if (data.SpillTiberium == target) {
			data.SpillTiberium = nullptr;
		}
	});
}


void Tiberium_Cargo_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, CargoTypeData & data) {
		s.Serialize(data.TiberiumCargo);
		s.Serialize(data.EmptyTrailer);
		s.Serialize(data.SpillTiberium);
	});
	Units_Data().Serialize(stream, [](SaveStreamClass & s, CargoUnitData & data) {
		s.Serialize(data.Refinery);
		s.Serialize(data.Paid);
		s.Serialize(data.Delivered);
	});
}


void Tiberium_Cargo_Post_Load(void)
{
	Types().Reindex();
	Units_Data().Reindex();
}
