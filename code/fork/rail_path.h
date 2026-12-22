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
class Matrix3D;
class OverlayTypeClass;
class SaveStreamClass;
class UnitClass;


/*
 * Rail paths: a train drives along the centre line drawn on the track overlay instead of along the cell-to-cell
 * drive tracks, so it follows a wide curve, a switch branch or a diagonal as the picture shows them.
 * An overlay type names a section with Ext.TrackLines=; in that section each key is a frame number of the overlay
 * and its value lists the centre lines crossing a cell showing that frame: points "x,y" in leptons from the cell's
 * corner, separated by commas, and lines separated by "|". The pathfinding, the cells a train reserves and its
 * speed stay those of the engine; each step is moved to the nearest point of a line within 3/8 of a cell, and the
 * train faces along the line. A key "S<frame>" gives the height of a track that does not lie on the ground, as an
 * embankment before a slope: the axis it runs along (0 = X, 1 = Y) and nine heights in leptons above the cell's level,
 * from one edge of the cell to the other. A train on a slope is drawn with both its ends on the track. A route goes from one track cell to the next only along a line and never turns by more
 * than 45 degrees at a cell, so a train does not change over to a track that only lies beside its own. It turns only
 * where one line makes the turn (a curve or a switch), so it goes straight over a crossing. Cars coupled with Ext.Coupling=Rail follow the engine's trail and so take the line too.
 */

void Rail_Path_Read_INI(OverlayTypeClass const * type, CCINIClass const & ini);

// Whether a train can run over a cell: a railroad on the ground or the deck of a light bridge.
bool Rail_Is_Track(CellClass const & cell);

// Whether a cell shows a track with centre lines on a ramp or right beside one. Such a track is drawn at the depth of the
// ramp's raised corners and writes no depth, or the ground of the next cell cuts it at every cell edge.
bool Rail_Path_Is_On_Slope(CellClass const & cell);

// The matrix that draws a train on a slope with its front and its back on the track. Returns false, and leaves the
// matrix alone, for every other unit and away from slopes. Only for drawing.
bool Rail_Path_Slope_Matrix(UnitClass const * unit, Matrix3D & matrix);

// Whether the cell shows an overlay with Ext.TrackLines=. Such a track stays open to trains right behind a cliff.
bool Rail_Path_Has_Lines(CellClass const & cell);

// Whether a train may go from one cell to the next one beside it, coming from the cell before (null at the start).
bool Rail_Path_Allows_Step(Cell const * before, Cell const & from, Cell const & to);

void Rail_Path_Snap(FootClass const * foot, Coord & coord, Dir256 & dir);

void Rail_Path_Object_Destroyed(AbstractClass const * object);
void Rail_Path_Serialize(SaveStreamClass & stream);
void Rail_Path_Post_Load(void);
