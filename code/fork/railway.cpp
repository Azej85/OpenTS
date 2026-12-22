/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/railway.h"

#include "_rules.h"
#include "ccini.h"
#include "fork/fork.h"
#include "savestream.h"


static bool IsRailwayEnabled = true;


bool Railway_Enabled(void)
{
	return(IsRailwayEnabled);
}


/// <summary>
/// Reads Ext.Railway= from [General]. Reading the rules file starts from the default of yes,
/// so a scenario's value does not carry over to the next scenario.
/// </summary>
void Railway_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		IsRailwayEnabled = true;
	}
	IsRailwayEnabled = ini.Get_Bool("General", FORK_INI_KEY("Railway"), IsRailwayEnabled);
}


void Railway_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(IsRailwayEnabled);
}
