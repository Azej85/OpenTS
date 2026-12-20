/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/steered_turn.h"

#include "_map.h"
#include "_rules.h"
#include "ccini.h"
#include "classids.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/immobile.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "inline.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>


// An arc of 45 degrees a cell has a radius of about 1.3 cells, so a destination 3 cells away lies outside it.
static constexpr int DEFAULT_MIN_DISTANCE = 3;


struct SteeredTypeData
{
	// -1 takes the value from [General].
	int Enabled = -1;
	int MinDistance = -1;
	int WalkTurn = -1;
};


static bool SteeredGeneral = false;
static int MinDistanceGeneral = DEFAULT_MIN_DISTANCE;
static bool WalkTurnGeneral = false;


static SideTable<SteeredTypeData> & Types(void)
{
	static SideTable<SteeredTypeData> * table = new SideTable<SteeredTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.SteeredTurn=, Ext.SteerMinDistance= and Ext.WalkWhileTurning= for a vehicle type. A key the INI omits keeps the value an
/// earlier INI gave the type.
/// </summary>
void Steered_Turn_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (ini.Is_Present(name, FORK_INI_KEY("SteeredTurn"))) {
		Types().Fetch(type).Enabled = ini.Get_Bool(name, FORK_INI_KEY("SteeredTurn"), false) ? 1 : 0;
	}
	if (ini.Is_Present(name, FORK_INI_KEY("SteerMinDistance"))) {
		Types().Fetch(type).MinDistance = std::clamp(ini.Get_Int(name, FORK_INI_KEY("SteerMinDistance"), DEFAULT_MIN_DISTANCE), 0, 20);
	}
	if (ini.Is_Present(name, FORK_INI_KEY("WalkWhileTurning"))) {
		Types().Fetch(type).WalkTurn = ini.Get_Bool(name, FORK_INI_KEY("WalkWhileTurning"), false) ? 1 : 0;
	}
}


/// <summary>
/// Reads Ext.SteeredTurn=, Ext.SteerMinDistance= and Ext.WalkWhileTurning= from [General], the values for
/// vehicle types that set none of them. Ext.SteeredTurn= from [General] applies only to wheeled types
/// (SpeedType=Wheel, the default without Crusher=yes); a tracked type keeps turning on the spot unless its own
/// section sets Ext.SteeredTurn=yes. Reading the rules file starts from both features off and 3 cells, so a
/// scenario's values do not carry over to the next scenario.
/// </summary>
void Steered_Turn_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		SteeredGeneral = false;
		MinDistanceGeneral = DEFAULT_MIN_DISTANCE;
		WalkTurnGeneral = false;
	}
	SteeredGeneral = ini.Get_Bool("General", FORK_INI_KEY("SteeredTurn"), SteeredGeneral);
	MinDistanceGeneral = std::clamp(ini.Get_Int("General", FORK_INI_KEY("SteerMinDistance"), MinDistanceGeneral), 0, 20);
	WalkTurnGeneral = ini.Get_Bool("General", FORK_INI_KEY("WalkWhileTurning"), WalkTurnGeneral);
}


static int Min_Distance(UnitTypeClass const * type)
{
	SteeredTypeData const * data = Types().Find(type);
	int const cells = data != nullptr && data->MinDistance >= 0 ? data->MinDistance : MinDistanceGeneral;
	return(cells * CELL_LEPTON_W);
}


/// <summary>
/// Returns the direction a vehicle curves into after one cell straight on, when its path asks it to face another
/// way: toward the wanted direction by at most max_step eighths of a turn, 1 for 45 degrees or 2 for 90. It returns FACING_NONE when the vehicle already faces the wanted
/// way, is turning, lies closer than min_distance leptons to its destination, or cannot enter the cell straight
/// ahead; the vehicle then turns on the spot.
/// </summary>
FacingType Steer_Arc_Facing(UnitClass * unit, FacingType wanted, Coord const & destination, int min_distance, int max_step)
{
	if (unit == nullptr || wanted < FACING_FIRST || wanted >= FACING_COUNT || unit->PrimaryFacing.Is_Rotating()) {
		return(FACING_NONE);
	}
	FacingType const facing = unit->PrimaryFacing.Current().As_Dir8();
	int const turn = ((wanted - facing) + FACING_COUNT) % FACING_COUNT;
	if (turn == 0 || destination == COORD_NONE || unit->Distance(destination) < min_distance) {
		return(FACING_NONE);
	}
	Cell const cell = Adjacent_Cell(unit->Get_Cell(), facing);
	if (!Map.In_Radar(cell)) {
		return(FACING_NONE);
	}
	int const step = std::min(turn <= FACING_COUNT / 2 ? turn : FACING_COUNT - turn, std::clamp(max_step, 1, 2));
	FacingType const arc = (FacingType)((facing + (turn <= FACING_COUNT / 2 ? step : FACING_COUNT - step)) % FACING_COUNT);
	// The curve drives on through the cell ahead and the cell after it, so a vehicle beside a wall or a narrow tunnel turns on the spot.
	Cell const after = Adjacent_Cell(cell, arc);
	if (!Map.In_Radar(after)) {
		return(FACING_NONE);
	}
	unit->Mark(MARK_UP);
	MoveType const move = unit->Can_Enter_Cell(&Map[cell], facing, unit->Get_Cell_Height());
	MoveType const move_after = move == MOVE_OK ? unit->Can_Enter_Cell(&Map[after], arc, Map[cell].Height, &Map[cell]) : MOVE_NO;
	unit->Mark(MARK_DOWN);
	if (move != MOVE_OK || move_after != MOVE_OK) {
		return(FACING_NONE);
	}
	return(arc);
}


/// <summary>
/// Returns the direction a vehicle with steered turns curves into instead of turning on the spot, or FACING_NONE
/// when it turns as before: for a vehicle without steered turns, a train, a trailer, a vehicle pulling a trailer
/// (the trailer module steers it), and every case Steer_Arc_Facing lists.
/// </summary>
FacingType Steered_Turn_Facing(FootClass * object, FacingType wanted, Coord const & destination)
{
	UnitClass * unit = dynamic_cast<UnitClass *>(object);
	if (unit == nullptr || unit->Class->IsTrain || Is_Trailer(unit) || Is_Crippled(unit)) {
		return(FACING_NONE);
	}
	if (unit->FollowingMe != nullptr && Is_Trailer(unit->FollowingMe)) {
		return(FACING_NONE);
	}
	SteeredTypeData const * data = Types().Find(unit->Class);
	bool const enabled = data != nullptr && data->Enabled >= 0 ? data->Enabled != 0 : SteeredGeneral && unit->Class->Speed == SPEED_WHEEL;
	if (!enabled) {
		return(FACING_NONE);
	}
	return(Steer_Arc_Facing(unit, wanted, destination, Min_Distance(unit->Class), 2));
}


/// <summary>
/// Returns the closest distance, in leptons, at which a vehicle of this type still curves instead of turning on
/// the spot: Ext.SteerMinDistance= of the type, or of [General] when the type sets none.
/// </summary>
int Steer_Min_Distance(UnitTypeClass const * type)
{
	return(Min_Distance(type));
}


/// <summary>
/// Returns whether a walker with Ext.WalkWhileTurning=yes, of its type or of [General], is turning on the spot
/// and should show its walk frames although it has no destination.
/// </summary>
bool Walk_While_Turning(UnitClass const * unit)
{
	if (unit == nullptr || unit->Class->Locomotor != ClassID_MechLocomotion || !unit->PrimaryFacing.Is_Rotating()) {
		return(false);
	}
	SteeredTypeData const * data = Types().Find(unit->Class);
	return(data != nullptr && data->WalkTurn >= 0 ? data->WalkTurn != 0 : WalkTurnGeneral);
}


void Steered_Turn_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Steered_Turn_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(SteeredGeneral);
	stream.Serialize(MinDistanceGeneral);
	stream.Serialize(WalkTurnGeneral);
	Types().Serialize(stream, [](SaveStreamClass & s, SteeredTypeData & data) {
		s.Serialize(data.Enabled);
		s.Serialize(data.MinDistance);
		s.Serialize(data.WalkTurn);
	});
}


void Steered_Turn_Post_Load(void)
{
	Types().Reindex();
}
