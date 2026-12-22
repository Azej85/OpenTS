/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "facing.hh"
#include "mouse.hh"

#include <vector>

class AbstractClass;
class FootClass;
class ObjectClass;
class CCINIClass;
class Coord;
class CRCEngine;
class Matrix3D;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;


/*
 * Trailers: vehicles that a leading vehicle pulls on its hitch instead of driving themselves.
 * The UnitClass trailer members are defined in fork/trailer.cpp; these functions hold the data.
 */

/*
 * The ways a trailer couples to the vehicle pulling it. As in road haulage, a semitrailer has no
 * front axle and rests its kingpin on a fifth wheel over the tractor's rear axle, while a full
 * trailer stands on its own front axle and hangs its drawbar eye on a tow hook at the rear. A rail
 * car couples to a rail coupler and runs on the track behind the vehicle in front (fork/rail_coupling.h).
 * A vehicle's set of hitches is a mask of these values.
 */
enum CouplingType : int {
	COUPLING_NONE = 0,
	COUPLING_KINGPIN = 1,
	COUPLING_DRAWBAR = 2,
	COUPLING_RAIL = 4,
};

void Trailer_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Trailer_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc);

bool Is_Trailer_Type(UnitTypeClass const * type);
bool Is_Trailer(UnitClass const * unit);
bool Is_Trailer_In_Tunnel(UnitClass const * unit);
void Rail_Cars_Leave_Map(FootClass * foot);
int Hitch_Couplings(UnitTypeClass const * type);
MouseType Hitch_Mouse(ObjectClass const * trailer);
MouseType No_Hitch_Mouse(ObjectClass const * trailer);
MouseType Unhitch_Mouse(ObjectClass const * object);

bool Is_Trailer_Of(UnitClass const * unit, UnitClass const * leader);
bool Is_Parked_Trailer_For(ObjectClass const * object, UnitClass const * mover);
int Coupled_Length(UnitClass const * leader);
FacingType Trailer_Arc_Facing(FootClass * object, FacingType wanted, Coord const & destination);

// Turns a trailer's draw matrix from its 32-step drawn facing to its exact facing; other units are left as they are.
void Trailer_Exact_Facing(UnitClass const * unit, Matrix3D & matrix);

void Clear_Trailer_Gap(UnitClass const * unit);

// Rail car coupling for a train that backs up (fork/rail_reverse.cpp).
bool Is_Rail_Car(UnitClass const * unit);
int Rail_Car_Gap(UnitClass const * car);
int Hitch_Offset(UnitClass const * unit);

// Couples a trailer that appears right behind a vehicle.
void Couple_Trailer(UnitClass * lead, UnitClass * trailer);

void Set_Rail_Trail(UnitClass const * lead, std::vector<Coord> const & points);
void Trailer_Leave_Line(UnitClass * unit);
UnitClass * Hitch_Target(UnitClass const * unit);
void Set_Hitch_Target(UnitClass const * unit, UnitClass * trailer);
bool Take_Unhitch_Order(UnitClass * unit, AbstractClass * destination);

void Trailer_Object_Destroyed(AbstractClass const * object);
void Trailer_Detach_All(AbstractClass const * target);
void Trailer_Serialize(SaveStreamClass & stream);
void Trailer_Post_Load(void);
