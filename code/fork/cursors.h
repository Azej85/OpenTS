/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "mouse.hh"


// Returns the cursor for a carryall lifting a vehicle: the carryall cursor from OTSMOUSE.SHP, or the original tote cursor.
MouseType Tote_Mouse(void);

class ObjectClass;

// Returns the cursor for a harvester over Tiberium: the harvest cursor from OTSMOUSE.SHP, or the original attack cursor.
MouseType Harvest_Mouse(void);

// Returns the cursor for an enter action on the object given: the unload cursor when a selected harvester
// or Tiberium trailer truck would unload there, otherwise the original enter cursor.
MouseType Enter_Mouse(ObjectClass const * target);

// Returns the cursor for a capture action on the object given: the collect-prisoner cursor when a selected
// prisoner carrier would take the soldier aboard, otherwise the original enter cursor.
MouseType Capture_Mouse(ObjectClass const * target);
