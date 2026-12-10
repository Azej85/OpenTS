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
 * Wrecks: a destroyed vehicle may stay on the map as an ownerless wreck that does not move or fire.
 * A vehicle whose type sets Ext.TowsWrecks=yes couples it on its tow hook like a full trailer, and
 * a wreck towed to a repair bay passes to the house that owns the bay.
 */

void Wreck_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Wreck_Read_General(CCINIClass const & ini);

bool Is_Wreck(UnitClass const * unit);
bool Tows_Wrecks(UnitTypeClass const * type);

// Called for a vehicle that is destroyed, before it is deleted.
void Leave_Wreck(UnitClass const * unit, WarheadTypeClass const * warhead);

void Wreck_AI(UnitClass * unit);

void Wreck_Object_Destroyed(AbstractClass const * object);
void Wreck_Serialize(SaveStreamClass & stream);
void Wreck_Post_Load(void);
