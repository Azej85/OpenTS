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
class CCINIClass;
class CRCEngine;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;


/*
 * Tiberium cargo: a trailer that carries refined Tiberium pays its owner when a vehicle pulling it
 * alone backs it onto a refinery's docking pad, and then becomes its empty trailer type. A full trailer
 * that is destroyed can spill part of its cargo as Tiberium on the ground.
 * The UnitClass delivery members are defined in fork/tiberium_cargo.cpp.
 */

void Tiberium_Cargo_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Tiberium_Cargo_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc);

int Tiberium_Cargo(UnitTypeClass const * type);
Cell Delivery_Approach_Cell(UnitClass const * unit, BuildingClass const * refinery);
BuildingClass * Delivery_Target(UnitClass const * unit);
void Set_Delivery_Target(UnitClass const * unit, BuildingClass * refinery);
void Spill_Tiberium_Cargo(UnitClass const * unit);

void Tiberium_Cargo_Object_Destroyed(AbstractClass const * object);
void Tiberium_Cargo_Detach_All(AbstractClass const * target);
void Tiberium_Cargo_Serialize(SaveStreamClass & stream);
void Tiberium_Cargo_Post_Load(void);
