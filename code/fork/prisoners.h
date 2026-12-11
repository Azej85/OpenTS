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
 * carries prisoners when its INI sets Ext.PrisonerCapacity= above 0; a trailer type with it holds
 * prisoners too, filled by the carrier that pulls it once the carrier is full. Prisoners keep their
 * owner and leave alive when the vehicle is destroyed; those of a trailer destroyed by an enemy of its
 * owner join the destroyer. A map fills scenario vehicles through its [Ext.PrisonerCargo] section.
 */

void Prisoners_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Prisoners_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc);

MissionType Prisoner_Order(UnitClass const * unit, ObjectClass const * object);
AbstractClass * Prisoners_Destination(UnitClass * unit, AbstractClass * target);
void Prisoners_AI(UnitClass * unit);
void Prisoners_Release(UnitClass * unit, TechnoClass const * source);
void Prisoners_Read_Map_Cargo(UnitClass * unit, CCINIClass const & ini, char const * entry);
void Release_Infantry(InfantryClass * soldier, TechnoClass const * place);

int Prisoners_Held(UnitClass const * unit);
bool Prisoner_Order_Running(UnitClass const * unit);
void Prisoners_Object_Destroyed(AbstractClass const * object);
void Prisoners_Detach_All(AbstractClass const * target, bool all);
void Prisoners_Serialize(SaveStreamClass & stream);
void Prisoners_Post_Load(void);
