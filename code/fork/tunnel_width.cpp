/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/tunnel_width.h"
#include "fork/fork.h"
#include "ccini.h"
#include "cell.h"
#include "_rules.h"
#include "savestream.h"


static bool AnyWidth = false;

static int const ORIGINAL_WIDTH = 3;


/// <summary>
/// Reads the tunnel width key of [General]. A key the INI omits keeps the value an earlier INI gave. Reading the
/// rules file starts from off, so a scenario's value does not carry over to the next scenario.
/// </summary>
void Tunnel_Width_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		AnyWidth = false;
	}
	AnyWidth = ini.Get_Bool("General", FORK_INI_KEY("TunnelAnyWidth"), AnyWidth);
}


static int Run_Length(CellClass const & cell, FacingType forward, FacingType back)
{
	int count = 1;
	for (CellClass const * next = &cell.Adjacent_Cell(forward); next->Has_Tunnel() && count < ORIGINAL_WIDTH; next = &next->Adjacent_Cell(forward)) {
		count++;
	}
	for (CellClass const * next = &cell.Adjacent_Cell(back); next->Has_Tunnel() && count < ORIGINAL_WIDTH; next = &next->Adjacent_Cell(back)) {
		count++;
	}
	return(count);
}


/// <summary>
/// Should this tunnel cell link to its own exit for route finding? True for every cell of a mouth narrower than
/// three cells when Ext.TunnelAnyWidth is on; each such cell then leads only to the exit its own tunnel names.
/// </summary>
bool Tunnel_Width_Is_Link_Cell(CellClass const & cell)
{
	if (!AnyWidth || !cell.Has_Tunnel()) {
		return(false);
	}
	return(Run_Length(cell, FACING_E, FACING_W) < ORIGINAL_WIDTH && Run_Length(cell, FACING_S, FACING_N) < ORIGINAL_WIDTH);
}


void Tunnel_Width_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(AnyWidth);
}
