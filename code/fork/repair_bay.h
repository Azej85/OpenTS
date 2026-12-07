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
class CellClass;
class CRCEngine;
class FootClass;
class HouseClass;
class SaveStreamClass;
class TechnoClass;


/*
 * Repair bays that repair a vehicle on each of up to four pads at once, and buildings that dock
 * vehicles away from their centre. A building type is a multi-pad repair bay when its INI names
 * at least one Ext.RepairPadN= point.
 */

void Repair_Bay_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini);
void Repair_Bay_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);

int Repair_Pad_Count(BuildingTypeClass const * type);
bool Docking_Offset(BuildingTypeClass const * type, Coord & offset);
bool Repair_Pad_Point(AbstractClass const * target, Coord & point);
bool Repair_Bay_Take_Customer(FootClass * customer, TechnoClass * contact);
bool Repair_Bay_Lets_Through(BuildingClass const * bay, CellClass const * cell, HouseClass const * house);
void Repair_Pads_AI(BuildingClass * bay);

void Repair_Bay_Object_Destroyed(AbstractClass const * object);
void Repair_Bay_Serialize(SaveStreamClass & stream);
void Repair_Bay_Post_Load(void);
