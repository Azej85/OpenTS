/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "coord.h"

class AbstractClass;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class CRCEngine;
class InfantryClass;
class InfantryTypeClass;
class SaveStreamClass;
class TechnoClass;


/*
 * Barracks that place their infantry at one fixed point, hold each soldier for a pre-exit
 * animation, and convert allied infantry that walks in into another infantry type.
 *
 * Building keys:
 *   Ext.SpawnPoint=X,Y,Z     leptons from the top corner of the foundation; infantry always appears here
 *   Ext.ExitDelay=N          game frames a soldier waits inside while PreProductionAnim plays
 *   Ext.ConvertsInfantry=yes allied infantry with Ext.ConvertsTo= may enter and leave as that type
 *   Ext.PrisonerCapacity=N   prisoners the barracks holds and converts one after another
 *   Ext.PrisonerDock=X,Y     cell, counted from the top cell, where a prisoner carrier backs up to unload
 *   Ext.ConvertDefault=TYPE  what a prisoner becomes whose type has no Ext.ConvertsTo=
 * Infantry keys:
 *   Ext.ConvertsTo=TYPE      what a converting barracks makes of this soldier
 */

void Barracks_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini);
void Barracks_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);
void Barracks_Read_INI(InfantryTypeClass const * type, CCINIClass const & ini);
void Barracks_Compute_CRC(InfantryTypeClass const * type, CRCEngine & crc);

void Barracks_Spawn_Coord(BuildingClass const * barracks, Coord & exitcoord);
void Barracks_Place_At_Spawn(BuildingClass const * barracks, TechnoClass * techno);
bool Barracks_Hold_Exit(BuildingClass * barracks, TechnoClass * techno);
bool Barracks_Accepts(BuildingClass const * barracks, AbstractClass const * object);
int Barracks_Convert_Mission(BuildingClass * barracks);
void Barracks_AI(BuildingClass * barracks);
int Barracks_Prisoner_Room(BuildingClass const * barracks);
Cell Barracks_Prisoner_Dock(BuildingClass const * barracks);
bool Barracks_Take_Prisoner(BuildingClass * barracks, InfantryClass * prisoner);
void Barracks_Release_All(BuildingClass * barracks);

void Barracks_Object_Destroyed(AbstractClass const * object);
void Barracks_Detach_All(AbstractClass const * target, bool all);
void Barracks_Serialize(SaveStreamClass & stream);
void Barracks_Post_Load(void);
