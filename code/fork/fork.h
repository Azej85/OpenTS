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
class SaveStreamClass;


// Every INI key a fork module reads carries this prefix, so it never clashes with a key the engine adds.
#define FORK_INI_KEY(name) "Ext." name


// The engine calls these few hooks; each passes the event on to every fork module.
void Fork_Object_Destroyed(AbstractClass const * object);
void Fork_Detach_All(AbstractClass const * target, bool all);
void Fork_Serialize(SaveStreamClass & stream);
void Fork_Post_Load(void);
