/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "facing.hh"

class AbstractClass;
class SaveStreamClass;
class CCINIClass;
class Coord;
class FootClass;
class UnitClass;
class UnitTypeClass;


/*
 * Steered turns: a vehicle with Ext.SteeredTurn=yes does not turn on the spot when its path asks it to face
 * another way. It drives one cell straight on into a curve of up to 90 degrees and plans again, so it sweeps
 * round in an arc. Close to its destination, within Ext.SteerMinDistance= cells, or with the cell ahead blocked, it turns
 * on the spot as before. Ext.SteeredTurn= in [General] covers wheeled vehicles only; a tracked vehicle needs
 * the key in its own section. The idea follows CNSteeredMobile from the Crystallized Nexus mod by Astor (GPL-3).
 *
 * Walking turns: a walker with Ext.WalkWhileTurning=yes plays its walk frames while it turns on the spot, also
 * when it has no destination, such as when it turns to face a target.
 */

void Steered_Turn_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Steered_Turn_Read_General(CCINIClass const & ini);

FacingType Steered_Turn_Facing(FootClass * object, FacingType wanted, Coord const & destination);
FacingType Steer_Arc_Facing(UnitClass * unit, FacingType wanted, Coord const & destination, int min_distance, int max_step);
int Steer_Min_Distance(UnitTypeClass const * type);
bool Walk_While_Turning(UnitClass const * unit);

void Steered_Turn_Object_Destroyed(AbstractClass const * object);
void Steered_Turn_Serialize(SaveStreamClass & stream);
void Steered_Turn_Post_Load(void);
