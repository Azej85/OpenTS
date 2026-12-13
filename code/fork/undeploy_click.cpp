/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/undeploy_click.h"

#include "_map.h"
#include "_rules.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "event.h"
#include "fork/fork.h"
#include "fork/hover_idle.h"
#include "fork/trailer.h"
#include "globals.h"
#include "house.h"
#include "savestream.h"
#include "session.h"


static bool UndeployClick = true;


/// <summary>
/// Reads Ext.UndeployClick= from [General]. Reading the rules file starts from on, so a scenario's value does not carry
/// over to the next scenario.
/// </summary>
void Undeploy_Click_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		UndeployClick = true;
	}
	UndeployClick = ini.Get_Bool("General", FORK_INI_KEY("UndeployClick"), UndeployClick);
}


/// <summary>
/// Returns whether the object is a deployed vehicle that a click on itself or the deploy key packs up, under the same
/// rules a move order follows.
/// </summary>
bool Undeploy_Click_Allowed(TechnoClass const * techno)
{
	if (!UndeployClick || techno == nullptr || techno->RTTI != RTTI_BUILDING || !techno->IsActive || techno->IsInLimbo) {
		return(false);
	}
	BuildingClass const * building = (BuildingClass const *)techno;
	BuildingTypeClass const * type = building->Class;
	if (type->UndeploysInto == nullptr || !building->Can_Redeploy() || building->StunDuration != 0) {
		return(false);
	}
	if (building->Mission == MISSION_CONSTRUCTION || building->Mission == MISSION_DECONSTRUCTION) {
		return(false);
	}
	return(type->Is_Mobile_Deployer() || type->Can_Always_Undeploy()
		|| (Session.Type != GAME_NORMAL && building->House->Is_Human_Player() && Session.Options.MCVRedeploy));
}


/// <summary>
/// Sends the deploy event that packs up a deployed vehicle the player clicked on itself and returns true; returns false
/// for any other object.
/// </summary>
bool Undeploy_Click_Self(TechnoClass const * techno)
{
	if (!Undeploy_Click_Allowed(techno)) {
		return(false);
	}
	OutList.push_back(EventClass(PlayerPtr->HeapID, EventClass::DEPLOY, TargetClass(techno)));
	return(true);
}


/// <summary>
/// Packs up a deployed vehicle where it stands and returns true; returns false for any other object. A construction
/// yard comes out as its vehicle beside the yard and drives back onto the yard's cell, as a move order to that cell
/// would send it.
/// </summary>
bool Undeploy_Click_Execute(TechnoClass * techno)
{
	if (!Undeploy_Click_Allowed(techno)) {
		return(false);
	}
	BuildingClass * building = (BuildingClass *)techno;
	if (!building->Class->Is_Mobile_Deployer() && !building->Class->Can_Always_Undeploy()) {
		building->ArchiveTarget = &Map[building->Get_Cell()];
	}
	building->Sell_Back(-1);
	return(true);
}


/// <summary>
/// Returns the cursor for a click of the selected object on itself: the undeploy cursor for a deployed vehicle and for
/// a flying unit in air mode, the deploy cursor for a flying unit in ground mode, and otherwise the stock cursor.
/// </summary>
MouseType Self_Click_Mouse(ObjectClass const * object)
{
	TechnoClass const * techno = dynamic_cast<TechnoClass const *>(object);
	if (Undeploy_Click_Allowed(techno)) {
		return(MOUSE_UNDEPLOY);
	}
	bool grounded = false;
	if (Hover_Idle_Mode(techno, grounded)) {
		return(grounded ? MOUSE_DEPLOY : MOUSE_UNDEPLOY);
	}
	return(Unhitch_Mouse(object));
}


void Undeploy_Click_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(UndeployClick);
}
