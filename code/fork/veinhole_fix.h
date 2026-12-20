/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "ramp.hh"

class CCINIClass;
class CellClass;
class SaveStreamClass;
class ShapeSet;


/*
 * Veinhole Fix: vein growth the original game leaves out, each part off unless its [General] key turns it on.
 * Veins on slopes: with Ext.VeinSlopes= set and the Ext.VeinSlopeImage= artwork found (VEINSLOP.SHP by default),
 * veins also grow on slope corners, and a vein on any slope keeps the flat frame numbers, draws from the slope
 * image and attacks units as on flat ground. Ramp_Limit is the steepest ramp veins take.
 */

void Veinhole_Fix_Read_General(CCINIClass const & ini);
void Veinhole_Fix_Serialize(SaveStreamClass & stream);
bool Veinhole_Vein_Slopes(void);
RampType Veinhole_Vein_Ramp_Limit(void);
ShapeSet const * Veinhole_Vein_Slope_Shape(CellClass const & cell, int & frame);
