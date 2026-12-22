/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "cell.h"
#include "coord.h"

#include <vector>

class DirType;
class TubeClass;
class UnitClass;


/*
 * What the modules that move a whole train along a line share. They are defined in fork/rail_reverse.cpp.
 */

// Half the length, in leptons, over which a unit of a train takes its facing from the track.
static constexpr int RAIL_HALF_WHEELBASE = 64;

// The engine and its rail cars, front to rear. Empty when anything but rail cars is coupled.
std::vector<UnitClass *> Rail_Train_Of(UnitClass * engine);

// Leptons along the train from the rear car's centre to each unit's centre, in train order (the rear car's is 0).
std::vector<int> Rail_Train_Offsets(std::vector<UnitClass *> const & train);

// The line the train stands on, from just ahead of the engine to the rear car's centre.
std::vector<Coord> Rail_Train_Line(UnitClass * engine, std::vector<UnitClass *> const & train);

// Leaves the cars on a line for the engine to pull; it runs from ahead of the engine to one cell behind the rear car.
void Rail_Set_Trails(std::vector<UnitClass *> const & train, std::vector<Coord> const & line);

// Ground more than one level above a train is the cliff over its tunnel.
bool Rail_Under_Cliff(Coord const & at);

// The height of a point on the track: a train on a bridge deck stays on it, and so does one in a tunnel.
int Rail_Track_Height(Coord const & at, int previous);

int Rail_Flat_Distance(Coord const & from, Coord const & to);

void Rail_Place_Unit(UnitClass * unit, Coord const & spot, DirType const & facing);

// The cells of a tunnel from its entrance to its exit, and the height of the track in one of them.
std::vector<Cell> Rail_Tube_Cells(TubeClass const & tube);
int Rail_Tube_Height(TubeClass const & tube, int step);
