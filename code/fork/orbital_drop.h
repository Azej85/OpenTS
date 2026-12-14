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
class AircraftTypeClass;
class CCINIClass;
class HouseClass;
class Cell;
class SaveStreamClass;
class SuperClass;
class SuperWeaponTypeClass;
class TechnoClass;
class UnitClass;
class UnitTypeClass;
class Point2D;


/*
 * Orbital drop.
 * A Type=DropPod super weapon with Ext.DropUnit=<vehicle> no longer drops soldiers: an aircraft (Ext.DropCarrier=,
 * DSHP by default) brings Ext.DropCount= of the vehicle (1 by default, at most 8). Ext.DropFrom= sets where it comes
 * from and leaves to: Orbit (the default) dives in out of the north, the top right of the screen; Left flies in from
 * the left edge of the screen; Right swings in from the top right in a turn onto a heading toward the left of the
 * screen. It starts Ext.DropApproach= leptons from the chosen cell (2560 by default, closer when that point is off
 * the map) and Ext.DropHeight= leptons up, dives nose down, brakes with its nose up while its engines turn down,
 * levels out and holds still, then sinks until the vehicle stands on the ground. It sets every vehicle down facing
 * the way it landed, the first on the chosen cell and the rest on the nearest free cells, then rises, higher when it
 * came from the left or the right, and leaves the way it came: out of orbit or from the right it flies a short way
 * ahead, then banks, slips and turns about while climbing, to its right out of orbit and to its left from the right;
 * from the left it turns about on the spot first and flies off straight. Gusts push and tilt it near the ground, but
 * not while it stands on it. Ext.DropHang= is how far below the carrier the vehicle hangs, in leptons; with
 * Ext.DropInside=yes the vehicles ride inside the carrier and are not drawn, and only as many come as fit in the
 * carrier's Passengers= by their Size=, but at least one. The carrier turns smoothly rather than in 32 steps, and
 * when its voxel has an HVA with more than one frame, the frame follows the tilt of the engines: the first frame
 * level flight, the last one engines pointing down. Ext.DropMarker= is an animation played on the landing cell, from
 * its loop so it shows at full strength, from the moment the drop is called until the vehicles are set down,
 * Ext.DropDust= one thrown up on the ground under each engine (each moving voxel section, where it sits in the last
 * frame) while the carrier is low, Ext.DropSound= plays when the drop is called, Ext.DropLandSound= when the carrier
 * starts down and Ext.DropLeaveSound= when it leaves. While the owner has as many of the vehicle as its BuildLimit=
 * allows, counting one still on its way down, the super weapon cannot be fired. Every orbital drop needs four free
 * cells, two by two, from the chosen cell toward the bottom of the screen: the targeting cursor marks them with the
 * building placement cursor, valid where a cell is on the map, seen, free of buildings and passable to the vehicle,
 * and blocked otherwise, and the player cannot fire while any of the four is blocked. Units in the cells do not
 * block them; they drive out of the way.
 *
 * With Ext.DropFootprint=<width>,<length> the carrier lands only where that many cells of ground are free for the
 * vehicle, on the nearest such area within 8 cells of the chosen cell; when there is none, it lands on the chosen
 * cell if the four cells the drop needs there are free, and otherwise the super weapon is spent and nothing comes. Units on the area drive out sideways before the carrier touches down, and other units cannot
 * enter it until the carrier rises again. With Ext.DropInside=yes the vehicles drive out of the carrier's left and
 * right sides in turn, starting on the right, to cells clear of its body. Ext.DropStay=<vehicle> names a vehicle
 * type with Ext.DropFlyAs=; the carrier becomes that vehicle when it lands, with its cargo still aboard.
 *
 * A vehicle with Ext.DropFlyAs=<aircraft> is a landed carrier. It takes passengers as any transport does. Deploying
 * it sends them out of both sides; a move order at least 4 cells away makes it take off as the aircraft with its
 * passengers aboard, fly to the destination and land on the nearest area its Ext.Footprint= fits, where it becomes
 * the vehicle again. Ext.DropMissions=yes on an aircraft type makes a team's aircraft that carries passengers, and
 * whose script moves to a waypoint and then unloads, fly in the same way from the left or the right edge of the
 * screen, whichever side its starting point lies on, and land by that waypoint; Ext.DropFootprint=, Ext.DropHeight=,
 * Ext.DropApproach= and Ext.DropStay= on the aircraft type apply as above. Such an aircraft leaves its team.
 */

class Matrix3D;
template<class T> class TRect;
typedef TRect<int> Rect;

void Orbital_Drop_Read_INI(SuperWeaponTypeClass const * type, CCINIClass const & ini);
bool Orbital_Drop_Allowed(SuperClass const * super);
bool Orbital_Drop_Place(SuperClass const * super, Cell const & cell);
bool Orbital_Drop_Target_Cells(SuperWeaponTypeClass const * type, Cell const & cell, Cell (&cells)[4]);
bool Orbital_Drop_Target_Cell_Free(SuperWeaponTypeClass const * type, Cell const & cell, HouseClass const * house);
void Orbital_Drop_Test_Aim(Cell const & cell);
Cell Orbital_Drop_Test_Aim_Cell(void);
bool Orbital_Drop_Target_Free(SuperWeaponTypeClass const * type, Cell const & cell, HouseClass const * house);
bool Orbital_Drop_AI(AircraftClass * aircraft);
bool Orbital_Drop_Cargo_Point(AircraftClass const * aircraft, Point2D & point);
bool Orbital_Drop_Sorts_Layers(TechnoClass const * techno);
void Orbital_Drop_Cargo_Drawn(void);
bool Orbital_Drop_Cargo_Tilt(TechnoClass const * techno, Matrix3D & tilt);
bool Orbital_Drop_Draw_Matrix(AircraftClass const * aircraft, Matrix3D & matrix, int & key, int & frame);
void Orbital_Drop_Draw_Lights(AircraftClass const * aircraft, Point2D const & point, Matrix3D const & matrix, int frame, Rect const & cliprect);
bool Orbital_Drop_Targetable(AbstractClass const * object);
bool Orbital_Drop_Is_Leaving(AbstractClass const * object);
void Orbital_Drop_Read_Unit_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Orbital_Drop_Read_Aircraft_INI(AircraftTypeClass const * type, CCINIClass const & ini);
bool Orbital_Drop_Unit_AI(UnitClass * unit);
bool Orbital_Drop_Can_Deploy(TechnoClass const * techno);
bool Orbital_Drop_Deploy(TechnoClass * techno);

void Orbital_Drop_Object_Destroyed(AbstractClass const * object);
void Orbital_Drop_Serialize(SaveStreamClass & stream);
void Orbital_Drop_Post_Load(void);
