/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "mission.hh"

class AbstractClass;
class CCINIClass;
class CRCEngine;
class InfantryClass;
class ObjectClass;
class SaveStreamClass;
class TechnoClass;
class UnitClass;
class UnitTypeClass;


/*
 * Vehicles that carry enemy infantry pinned by a web to a converting barracks. A vehicle type
 * carries prisoners when its INI sets Ext.PrisonerCapacity= above 0. Prisoners keep their owner
 * and leave alive when the vehicle is destroyed.
 */

void Prisoners_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Prisoners_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc);

MissionType Prisoner_Order(UnitClass const * unit, ObjectClass const * object);
AbstractClass * Prisoners_Destination(UnitClass * unit, AbstractClass * target);
void Prisoners_AI(UnitClass * unit);
void Prisoners_Release(UnitClass * unit);
void Release_Infantry(InfantryClass * soldier, TechnoClass const * near);

void Prisoners_Object_Destroyed(AbstractClass const * object);
void Prisoners_Detach_All(AbstractClass const * target, bool all);
void Prisoners_Serialize(SaveStreamClass & stream);
void Prisoners_Post_Load(void);
