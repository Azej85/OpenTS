/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "face.h"

class AbstractClass;
class CCINIClass;
class Cell;
class CellClass;
class Coord;
class FootClass;
class OverlayTypeClass;
class SaveStreamClass;


/*
 * Rail paths: a train drives along the centre line drawn on the track overlay instead of along the cell-to-cell
 * drive tracks, so it follows a wide curve, a switch branch or a diagonal as the picture shows them.
 * An overlay type names a section with Ext.TrackLines=; in that section each key is a frame number of the overlay
 * and its value lists the centre lines crossing a cell showing that frame: points "x,y" in leptons from the cell's
 * corner, separated by commas, and lines separated by "|". The pathfinding, the cells a train reserves and its
 * speed stay those of the engine; each step is moved to the nearest point of a line within 3/8 of a cell, and the
 * train faces along the line. A route goes from one track cell to the next only along a line and never turns by more
 * than 45 degrees at a cell, so a train does not change over to a track that only lies beside its own. Cars coupled with Ext.Coupling=Rail follow the engine's trail and so take the line too.
 */

void Rail_Path_Read_INI(OverlayTypeClass const * type, CCINIClass const & ini);

// Whether a train can run over a cell: a railroad on the ground or the deck of a light bridge.
bool Rail_Is_Track(CellClass const & cell);

// Whether a train may go from one cell to the next one beside it, coming from the cell before (null at the start).
bool Rail_Path_Allows_Step(Cell const * before, Cell const & from, Cell const & to);

void Rail_Path_Snap(FootClass const * foot, Coord & coord, Dir256 & dir);

void Rail_Path_Object_Destroyed(AbstractClass const * object);
void Rail_Path_Serialize(SaveStreamClass & stream);
void Rail_Path_Post_Load(void);
