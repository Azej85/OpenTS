/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/immobile.h"

#include "_map.h"
#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "house.h"
#include "savestream.h"
#include "unit.h"
#include "unittype.h"

#include <algorithm>


// An immobile vehicle may still roll onto an allied repair bay whose centre is this close.
static constexpr int REPAIR_BAY_REACH = CELL_LEPTON_W * 6;


struct ImmobileTypeData
{
	// Percent of full strength below which a vehicle of this type cannot drive; -1 takes Ext.ImmobileStrength= from [General].
	int Percent = -1;
};


static int ImmobileGeneral = 10;


static SideTable<ImmobileTypeData> & Types(void)
{
	static SideTable<ImmobileTypeData> * table = new SideTable<ImmobileTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.ImmobileStrength= for a vehicle type. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Immobile_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("ImmobileStrength"))) {
		return;
	}
	Types().Fetch(type).Percent = std::clamp(ini.Get_Int(name, FORK_INI_KEY("ImmobileStrength"), 0), 0, 100);
}


/// <summary>
/// Reads Ext.ImmobileStrength= from [General]; 0 turns immobile vehicles off. Reading the rules file
/// starts from the default of 10, so a scenario's value does not carry over to the next scenario.
/// </summary>
void Immobile_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		ImmobileGeneral = 10;
	}
	ImmobileGeneral = std::clamp(ini.Get_Int("General", FORK_INI_KEY("ImmobileStrength"), ImmobileGeneral), 0, 100);
}


/// <summary>
/// Returns whether the vehicle is too damaged to drive. Trains, trailers and wrecks are never immobile:
/// they do not drive themselves.
/// </summary>
bool Is_Crippled(UnitClass const * unit)
{
	if (unit == nullptr || unit->IsInLimbo || unit->Strength <= 0 || unit->Class->IsTrain || Is_Trailer(unit)) {
		return(false);
	}
	ImmobileTypeData const * data = Types().Find(unit->Class);
	int const percent = data != nullptr && data->Percent >= 0 ? data->Percent : ImmobileGeneral;
	return(unit->Strength * 100 < (int)unit->Class->MaxStrength * percent);
}


static BuildingClass const * Repair_Bay_Of(AbstractClass const * target)
{
	if (target == nullptr) {
		return(nullptr);
	}
	if (target->RTTI == RTTI_BUILDING) {
		BuildingClass const * building = (BuildingClass const *)target;
		return(building->Class->IsCanUnitRepair ? building : nullptr);
	}
	if (target->RTTI == RTTI_CELL) {
		BuildingClass const * building = ((CellClass const *)target)->Cell_Building();
		return(building != nullptr && building->Class->IsCanUnitRepair ? building : nullptr);
	}
	return(nullptr);
}


/// <summary>
/// Returns whether the vehicle may head for the target. An immobile vehicle may only head for an
/// allied repair bay, or a cell of one, whose centre is within six cells.
/// </summary>
bool Immobile_Allows_Destination(UnitClass const * unit, AbstractClass const * target)
{
	if (target == nullptr || !Is_Crippled(unit)) {
		return(true);
	}
	BuildingClass const * bay = Repair_Bay_Of(target);
	return(bay != nullptr && bay->House->Is_Ally(unit->House) && unit->Distance(bay->Center_Coord()) <= REPAIR_BAY_REACH);
}


/// <summary>
/// Returns the action an immobile vehicle takes on the target in place of the given one: it keeps
/// selecting, firing, deploying and dropping trailers, and shows the no-move cursor for orders that need driving.
/// A vehicle that can drive keeps the given action.
/// </summary>
ActionType Immobile_Action(UnitClass const * unit, AbstractClass const * target, ActionType action)
{
	if (!Is_Crippled(unit)) {
		return(action);
	}
	switch (action) {
		case ACTION_NONE:
		case ACTION_NOMOVE:
		case ACTION_SELF:
		case ACTION_ATTACK:
		case ACTION_ATTACK_SUPPORT:
		case ACTION_SELECT:
		case ACTION_TOGGLE_SELECT:
		case ACTION_REPAIR:
		case ACTION_HEAL:
		case ACTION_UNHITCH:
		case ACTION_NO_DEPLOY:
		case ACTION_NO_ENTER:
			return(action);

		case ACTION_ENTER:
			return(Immobile_Allows_Destination(unit, target) ? action : ACTION_NOMOVE);

		default:
			return(ACTION_NOMOVE);
	}
}


/// <summary>
/// Stops an immobile vehicle that is driving anywhere other than a repair bay it may still roll onto.
/// </summary>
void Immobile_AI(UnitClass * unit)
{
	if (!unit->IsActive || unit->NavCom == nullptr || Immobile_Allows_Destination(unit, unit->NavCom)) {
		return;
	}
	unit->Assign_Destination(nullptr);
}


void Immobile_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Immobile_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(ImmobileGeneral);
	Types().Serialize(stream, [](SaveStreamClass & s, ImmobileTypeData & data) {
		s.Serialize(data.Percent);
	});
}


void Immobile_Post_Load(void)
{
	Types().Reindex();
}
