/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

class AbstractClass;
class CCINIClass;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;
class WarheadTypeClass;


/*
 * Driver kill: a hit from a warhead with Ext.DriverKillChance= may kill a vehicle's driver.
 * The vehicle stays on the map, empty and ownerless, until an engineer takes it over.
 */

void Driver_Kill_Read_INI(WarheadTypeClass const * warhead, CCINIClass const & ini);
void Driver_Kill_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);

void Driver_Kill_On_Hit(UnitClass * unit, WarheadTypeClass const * warhead);

void Driver_Kill_Object_Destroyed(AbstractClass const * object);
void Driver_Kill_Serialize(SaveStreamClass & stream);
void Driver_Kill_Post_Load(void);
