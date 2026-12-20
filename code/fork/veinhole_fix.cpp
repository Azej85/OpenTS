/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/veinhole_fix.h"
#include "fork/fork.h"
#include "ccfile.h"
#include "data.h"
#include "ccini.h"
#include "cell.h"
#include "mixfile.h"
#include "overlay.hh"
#include "_rules.h"
#include "savestream.h"
#include <string>


static bool VeinSlopes = false;
static std::string VeinSlopeImage = "VEINSLOP.SHP";

// The slope image holds VEIN_SLOPE_FRAMES frames for each ramp from RAMP_WEST to RAMP_MID_SW, in the order of the flat vein frames.
static int const VEIN_SLOPE_FRAMES = OVERLAYDATA_FIRST_SOLID_VEIN + 3;


/// <summary>
/// Reads the Veinhole Fix keys of [General]. A key the INI omits keeps the value an earlier INI gave. Reading the
/// rules file starts from the defaults, so a scenario's values do not carry over to the next scenario.
/// </summary>
void Veinhole_Fix_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		VeinSlopes = false;
		VeinSlopeImage = "VEINSLOP.SHP";
	}
	VeinSlopes = ini.Get_Bool("General", FORK_INI_KEY("VeinSlopes"), VeinSlopes);
	VeinSlopeImage = ini.Get_String("General", FORK_INI_KEY("VeinSlopeImage"), VeinSlopeImage.c_str());
}


// The slope image may be a loose file or packed in a mix file; once found it stays loaded for the rest of the session.
static void const * Slope_Image(void)
{
	static std::string loaded;
	static void const * shape = nullptr;
	if (loaded != VeinSlopeImage) {
		loaded = VeinSlopeImage;
		shape = MixFileClass::Retrieve(loaded.c_str());
		if (shape == nullptr) {
			CCFileClass file(loaded.c_str());
			if (file.Is_Available()) {
				shape = Load_Alloc_Data(file);
			}
		}
	}
	return(shape);
}


bool Veinhole_Vein_Slopes(void)
{
	return(VeinSlopes && Slope_Image() != nullptr);
}


RampType Veinhole_Vein_Ramp_Limit(void)
{
	return(Veinhole_Vein_Slopes() ? RAMP_MID_SW : RAMP_SOUTH);
}


ShapeSet const * Veinhole_Vein_Slope_Shape(CellClass const & cell, int & frame)
{
	if (cell.Ramp == RAMP_NONE || cell.Ramp > RAMP_MID_SW || !Veinhole_Vein_Slopes()) {
		return(nullptr);
	}
	int data = cell.OverlayData;
	if (data >= VEIN_SLOPE_FRAMES) {
		data = OVERLAYDATA_FIRST_SOLID_VEIN + (data - OVERLAYDATA_FIRST_RAMP_VEIN) % 2;
	}
	frame = (cell.Ramp - 1) * VEIN_SLOPE_FRAMES + data;
	return((ShapeSet const *)Slope_Image());
}


void Veinhole_Fix_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(VeinSlopes);
	stream.Serialize(VeinSlopeImage);
}
