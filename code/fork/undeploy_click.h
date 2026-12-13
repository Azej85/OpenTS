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

class CCINIClass;
class ObjectClass;
class SaveStreamClass;
class TechnoClass;


/*
 * Undeploy click: a deployed vehicle that may pack up again packs up where it stands when the player clicks it or
 * presses the deploy key, under the undeploy cursor. A move order still packs it up and drives it off as before.
 * Ext.UndeployClick=no in [General] turns this off.
 */

void Undeploy_Click_Read_General(CCINIClass const & ini);

bool Undeploy_Click_Allowed(TechnoClass const * techno);
bool Undeploy_Click_Self(TechnoClass const * techno);
bool Undeploy_Click_Execute(TechnoClass * techno);
MouseType Self_Click_Mouse(ObjectClass const * object);

void Undeploy_Click_Serialize(SaveStreamClass & stream);
