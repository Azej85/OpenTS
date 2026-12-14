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
#include "facing.hh"
#include "move.hh"

#include <vector>

class AbstractClass;
class CCINIClass;
class CellClass;
class FootClass;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;


/*
 * Vehicles larger than one cell.
 * Ext.Footprint=width,length on a vehicle type makes a vehicle on the ground hold that many cells around
 * it, turned with its facing: along the map axes a width by length block, on the diagonals the cells the
 * body crosses. A vehicle with both sides even is drawn half a cell off its center at every facing, over
 * the block it holds, so it turns on one spot; one with a single even side moves half a cell along the
 * map axes. A trailer is drawn on its centre, where its hitch places it. Other ground units do not enter those cells. The vehicle itself still steers by its
 * center cell, and it only moves into a cell when the cells its body would hold there are free of
 * buildings, impassable ground, other units and other large vehicles.
 */

void Footprint_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);

MoveType Footprint_Can_Enter_Cell(FootClass const * object, CellClass const * cell, FacingType facing);
void Footprint_AI(UnitClass * unit);
Coord Footprint_Render_Offset(UnitClass const * unit);
bool Footprint_Shadow_Below(UnitClass const * unit);
bool Footprint_Holds_Cell(UnitClass const * unit, CellClass const * cell);

// A width by length area facing the given way around the cell, and its middle in cells from the cell's middle.
std::vector<Cell> Footprint_Area(Cell const & center, FacingType facing, int width, int length, double & middle_x, double & middle_y);
bool Footprint_Area_Is_Free(std::vector<Cell> const & cells, int speed);
void Footprint_Hold_Area(AbstractClass const * owner, std::vector<Cell> const & cells);
void Footprint_Release_Area(AbstractClass const * owner);
void Footprint_Object_Destroyed(AbstractClass const * object);
void Footprint_Serialize(SaveStreamClass & stream);
void Footprint_Post_Load(void);
