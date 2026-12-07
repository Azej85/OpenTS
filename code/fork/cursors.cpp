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
#include "ccini.h"
#include "fork/fork.h"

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
