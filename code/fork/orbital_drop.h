/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

class AbstractClass;
class AircraftClass;
class CCINIClass;
class Cell;
class SaveStreamClass;
class SuperClass;
class SuperWeaponTypeClass;
class TechnoClass;
class Point2D;


/*
 * Orbital drop.
 * A Type=DropPod super weapon with Ext.DropUnit=<vehicle> no longer drops soldiers: an aircraft
 * (Ext.DropCarrier=, DSHP by default) with the vehicle slung beneath it comes down from orbit out of the north,
 * the top-right of the screen, starting Ext.DropApproach= leptons from the chosen cell (2560 by default, closer
 * when that point is off the map) and Ext.DropHeight= leptons up. It brakes hard with its nose up while its
 * engines turn down, sinks straight down once it has stopped until the vehicle stands on the ground, sets it
 * down facing south, rises a little, hovers for a moment and climbs away with its nose raised until it is
 * back at its starting height or off the map. The carrier turns smoothly rather than in 32 steps, and when its voxel has an HVA with more than
 * one frame, the frame follows the tilt of the engines: the first frame level flight, the last one engines
 * pointing down. Ext.DropHang= is how far below the carrier the vehicle hangs, in leptons. Ext.DropMarker=
 * is an animation played on the landing cell, from its loop so it shows at full strength, from the moment the
 * drop is called until the vehicle is set down, Ext.DropDust= one thrown up on the ground under each engine
 * (each moving voxel section, where it sits in the last frame) while the carrier is low, Ext.DropSound= plays when the
 * drop is called, Ext.DropLandSound= when the carrier starts down and Ext.DropLeaveSound= when it leaves. Once
 * rid of the vehicle the carrier jumps up a little, and it leaves in a long climbing turn over the south-west
 * and west back toward the north, the way it came. While the owner has as many of the vehicle as its
 * BuildLimit= allows, counting one still on its way down, the super weapon cannot be fired.
 */

class Matrix3D;
template<class T> class TRect;
typedef TRect<int> Rect;

void Orbital_Drop_Read_INI(SuperWeaponTypeClass const * type, CCINIClass const & ini);
bool Orbital_Drop_Allowed(SuperClass const * super);
bool Orbital_Drop_Place(SuperClass const * super, Cell const & cell);
bool Orbital_Drop_AI(AircraftClass * aircraft);
bool Orbital_Drop_Cargo_Point(AircraftClass const * aircraft, Point2D & point);
bool Orbital_Drop_Sorts_Layers(TechnoClass const * techno);
void Orbital_Drop_Cargo_Drawn(void);
bool Orbital_Drop_Cargo_Tilt(TechnoClass const * techno, Matrix3D & tilt);
bool Orbital_Drop_Draw_Matrix(AircraftClass const * aircraft, Matrix3D & matrix, int & key, int & frame);
void Orbital_Drop_Draw_Lights(AircraftClass const * aircraft, Point2D const & point, Matrix3D const & matrix, int frame, Rect const & cliprect);
bool Orbital_Drop_Targetable(AbstractClass const * object);

void Orbital_Drop_Object_Destroyed(AbstractClass const * object);
void Orbital_Drop_Serialize(SaveStreamClass & stream);
void Orbital_Drop_Post_Load(void);
