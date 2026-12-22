/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include <vector>

class Cell;
class AbstractClass;
class CCINIClass;
class FootClass;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;
class DirType;


/*
 * Train reversing: a train engine whose type sets Ext.Reverse=yes backs up along the track when the cell it is sent
 * to can be reached only behind it, or by a shorter way behind it than ahead. The rear car leads: the route is found
 * from it, and the engine and its rail cars (Ext.Coupling=Rail) are pushed along the rear car's trail, each facing
 * the way it faced before, on the track's centre lines (fork/rail_path.h). The train stops when the engine reaches
 * the cell, or where the track ends or is blocked past it. A new order or a stop ends the reversing.
 */

void Rail_Reverse_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);

// Takes a move order given to a vehicle, starting or ending its reversing, and returns the order unchanged.
AbstractClass * Rail_Reverse_Order(UnitClass * unit, AbstractClass * target);

// Moves a reversing train by one frame. Returns whether the train is reversing, so its trailers are left in place.
bool Rail_Reverse_AI(UnitClass * unit);

// Whether trains with this engine type back up at all.
bool Rail_Reverse_Is_Allowed(UnitClass const * engine);

// Gives a reversing train its full speed at once. Returns whether the train is reversing.
bool Rail_Reverse_Roll(UnitClass * engine);

// Whether the vehicle's own driving is held while it backs up.
bool Rail_Reverse_Holds_Drive(FootClass const * foot);
bool Rail_Reverse_Allows_Tunnel(FootClass const * foot, Cell const * before, Cell const & mouth);

// The cells to a destination, on the way the train would take when ordered there: from the engine, or from the rear
// car when backward is set. Empty when the train cannot get there.
std::vector<Cell> Rail_Route(UnitClass * engine, Cell const & destination, bool & backward);

// Whether the train finds a way to a cell when one of its ends stands on another cell, facing away from the train.
bool Rail_Reaches(UnitClass * engine, bool rear, Cell const & from, DirType const & facing, Cell const & to);

// The cells the train stands on, from the engine to the rear car.
std::vector<Cell> Rail_Train_Cells(UnitClass * engine);

// Leptons between the centres of the engine and the rear car.
int Rail_Train_Length(UnitClass * engine);

void Rail_Reverse_Object_Destroyed(AbstractClass const * object);
void Rail_Reverse_Serialize(SaveStreamClass & stream);
void Rail_Reverse_Post_Load(void);
