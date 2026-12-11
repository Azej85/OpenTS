/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/cursors.h"

#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "fork/fork.h"
#include "fork/prisoners.h"
#include "globals.h"
#include "unit.h"
#include "unittype.h"

#include <cstring>
#include <string>


/// <summary>
/// Returns the cursor shown when a carryall can lift the vehicle under the mouse.
/// Ext.CarryallCursor=Original in the settings file's [Options] section keeps the original tote cursor;
/// the file is read once, so a change takes effect at the next start.
/// </summary>
MouseType Tote_Mouse(void)
{
	static bool const original = stricmp(ConfigINI.Get_String("Options", FORK_INI_KEY("CarryallCursor"), "Carryall").c_str(), "Original") == 0;
	return(original ? MOUSE_TOTE : MOUSE_TOTE_CARRYALL);
}

static bool Original_Harvest_Cursors(void)
{
	static bool const original = stricmp(ConfigINI.Get_String("Options", FORK_INI_KEY("HarvestCursor"), "Harvest").c_str(), "Original") == 0;
	return(original);
}


/// <summary>
/// Returns the cursor shown when a harvester can gather Tiberium under the mouse.
/// Ext.HarvestCursor=Original in the settings file's [Options] section keeps the original attack cursor here
/// and the original enter cursor at refineries; the file is read once, so a change takes effect at the next start.
/// </summary>
MouseType Harvest_Mouse(void)
{
	return(Original_Harvest_Cursors() ? MOUSE_CAN_ATTACK : MOUSE_HARVEST);
}


/// <summary>
/// Returns the unload cursor when a selected harvester would unload at the target refinery or a selected
/// truck would deliver its Tiberium trailer there or a prisoner carrier would hand over its prisoners; any other enter action keeps the original enter cursor.
/// </summary>
MouseType Enter_Mouse(ObjectClass const * target)
{
	if (target == NULL || Original_Harvest_Cursors()) {
		return(MOUSE_ENTER);
	}
	bool const refinery = target->RTTI == RTTI_BUILDING && ((BuildingClass const *)target)->Class->IsRefinery;
	for (int index = 0; index < CurrentObject.Count(); index++) {
		ObjectClass const * object = CurrentObject[index];
		if (object == NULL || object->RTTI != RTTI_UNIT) {
			continue;
		}
		UnitClass const * unit = (UnitClass const *)object;
		if ((refinery && unit->Class->IsToHarvest) || unit->Can_Deliver_To(target) || Prisoner_Order(unit, target) == MISSION_DROP_OFF) {
			return(MOUSE_UNLOAD);
		}
	}
	return(MOUSE_ENTER);
}


/// <summary>
/// Returns the collect-prisoner cursor when a selected prisoner carrier would take aboard the soldier
/// under the mouse; any other capture action keeps the original enter cursor.
/// </summary>
MouseType Capture_Mouse(ObjectClass const * target)
{
	for (int index = 0; target != NULL && index < CurrentObject.Count(); index++) {
		ObjectClass const * object = CurrentObject[index];
		if (object != NULL && object->RTTI == RTTI_UNIT && Prisoner_Order((UnitClass const *)object, target) == MISSION_COLLECT) {
			return(MOUSE_COLLECT_PRISONER);
		}
	}
	return(MOUSE_ENTER);
}
