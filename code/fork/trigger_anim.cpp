/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/trigger_anim.h"

#include "animtype.h"
#include "dbgprint.h"
#include "globals.h"
#include "vector.h"

#include <cctype>


/// <summary>
/// Reads the animation parameter of a trigger action.
/// A number is kept as the animation's index, as the original format has it. Any other text is
/// looked up by animation name, so a map can name the animation instead of counting the list.
/// </summary>
/// <returns>int; The animation index, or the number given when the text is a number.</returns>
int Trigger_Anim_Read(char const * text, int value)
{
	if (text == NULL) return(value);
	while (*text == ' ') text++;
	if (*text == '\0' || *text == '-' || std::isdigit((unsigned char)*text)) return(value);

	AnimType anim = AnimTypeClass::From_Name(text);
	if (anim == ANIM_NONE) {
		DebugString("TRIGGER ANIM: animation '%s' is not in any [Animations] list; the action plays animation 0\n", text);
		return(0);
	}
	DebugString("TRIGGER ANIM: '%s' is animation %d\n", text, (int)anim);
	return((int)anim);
}


/// <summary>
/// Notes in the debug log that a trigger started an animation, so a mission maker can see the trigger fire.
/// </summary>
void Trigger_Anim_Played(int anim, int waypoint)
{
	char const * name = (anim >= 0 && anim < AnimTypes.Count()) ? AnimTypes[anim]->Name() : "?";
	DebugString("TRIGGER ANIM: playing %s (%d) at waypoint %d\n", name, anim, waypoint);
}
