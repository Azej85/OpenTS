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
#include "face.h"
#include <vector>


/*
 * Rail coupling: the part of the trailer module for vehicles on track. A road trailer swings about the hitch of the
 * vehicle pulling it; a rail car runs on the rails, so it is put on the path the hitch in front of it took, at its
 * coupling distance behind the hitch. It keeps to the middle of the track, and to the height of the track on
 * bridges and slopes. A trailer type takes it with Ext.Coupling=Rail.
 */

/// <summary>
/// Records the hitch in the path of the vehicle in front and finds where the rail car stands on that path.
/// The path starts, when empty, as a straight line from the hitch back through the car's centre, so a car placed
/// on the map behind its vehicle couples where it stands. Points the car has passed are dropped.
/// </summary>
/// <param name="path">The hitch path of the vehicle in front, newest point last.</param>
/// <param name="hitch">Where that vehicle's hitch is now.</param>
/// <param name="car">Where the car's centre is now.</param>
/// <param name="distance">Leptons from the car's centre forward to the hitch along the path.</param>
/// <param name="spot">Receives the car's new centre.</param>
/// <param name="facing">Receives the car's facing: along the path at the car.</param>
/// <returns>Whether the car stands somewhere new.</returns>
bool Rail_Coupling_Place(std::vector<Coord> & path, Coord const & hitch, Coord const & car, int distance, Coord & spot, DirType & facing);
