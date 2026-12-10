/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "action.hh"

class AbstractClass;
class CCINIClass;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;


/*
 * Immobile vehicles: a vehicle whose strength falls below Ext.ImmobileStrength= percent stops where it is.
 * It can still turn and fire, and it can still roll onto an allied repair bay close to it.
 */

void Immobile_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Immobile_Read_General(CCINIClass const & ini);

bool Is_Crippled(UnitClass const * unit);
bool Immobile_Allows_Destination(UnitClass const * unit, AbstractClass const * target);
ActionType Immobile_Action(UnitClass const * unit, AbstractClass const * target, ActionType action);
void Immobile_AI(UnitClass * unit);

void Immobile_Object_Destroyed(AbstractClass const * object);
void Immobile_Serialize(SaveStreamClass & stream);
void Immobile_Post_Load(void);
