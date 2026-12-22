/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include <string>
#include <vector>

class AbstractClass;
class SaveStreamClass;
class UnitClass;


/*
 * Soldiers carried by a train: they board the cars before it sets out and leave them on both sides of the track where it
 * stops. They are ordinary passengers of the cars, so a car that is destroyed takes them along or lets them escape as
 * any transport does. Soldiers in a car that lost its engine get out where it stands.
 */

// Puts soldiers aboard, the cars first and the engine last. The names are infantry types separated by commas, each with an
// optional number: E1*10,E2. Names of other types and soldiers without a seat are left out.
void Rail_Cargo_Board(std::vector<UnitClass *> const & train, std::string const & names);

bool Rail_Cargo_Is_Aboard(std::vector<UnitClass *> const & train);

// Lets one soldier out of each vehicle of the train. Returns how many found room beside the track.
int Rail_Cargo_Step_Out(std::vector<UnitClass *> const & train);

void Rail_Cargo_AI(UnitClass * unit);

void Rail_Cargo_Object_Destroyed(AbstractClass const * object);
void Rail_Cargo_Serialize(SaveStreamClass & stream);
void Rail_Cargo_Post_Load(void);
