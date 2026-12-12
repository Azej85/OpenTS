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
class ObjectClass;
class SaveStreamClass;
class TechnoTypeClass;


/*
 * Hints.
 * Ext.Hint=text on any unit, infantry, aircraft or building type replaces the object's name in the tooltip
 * that pops up while the mouse rests on it, whoever owns it. A | in the text starts a new line, so a map can
 * place objects that explain what to try around them.
 */

void Hint_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini);

char const * Hint_Text(ObjectClass const * object);

void Hint_Object_Destroyed(AbstractClass const * object);
void Hint_Serialize(SaveStreamClass & stream);
void Hint_Post_Load(void);
