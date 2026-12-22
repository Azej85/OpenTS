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
class BuildingClass;
class BuildingTypeClass;
class CellClass;
class CCINIClass;
class CRCEngine;
class FootClass;
class SaveStreamClass;
class UnitClass;


/*
 * Rail portals: a building whose type sets Ext.RailPortal=yes, put on the cliff over any tunnel with a track, sends
 * trains out of that tunnel and takes them back in, as if the track came from far away. Trains appear and vanish under
 * the cliff only, so InvisibleInGame=yes on the building leaves nothing to see but the tunnel.
 *   Ext.RailPortalTrain=     the engine type and the types of its rail cars, front to rear
 *   Ext.RailPortalInterval=  frames from the end of one train to the next one (default 900)
 *   Ext.RailPortalWait=      frames a train stands where the track ends before it goes back (default 225)
 * A map changes this for one portal in a section [Ext.RailPortal.X.Y], where X,Y is the cell of the building:
 *   Ext.Train= Ext.Interval= Ext.Wait=   as the keys above; Ext.Wait= then also holds at the stations of the train
 *   Ext.Backward=yes  the train comes out rear car first; its engine type needs Ext.Reverse=yes
 *   Ext.Side=         0 to 7, the facing in which trains come out of the tunnel (0 = north, clockwise); either end when
 *                     the key is missing
 *   Ext.Switch=       the number of a local variable of the map; trains set out only while it is on
 * One train of a portal is out at a time, and it belongs to the building's owner. It calls at each station it can reach
 * once (fork/rail_station.h), then leaves through another portal if there is one, else through its own. With no station
 * and no other portal in reach, as when a bridge is down, it runs to the end of the track, waits and goes back; the
 * portal then sends no more trains until a station or another portal can be reached again. A train goes back tail
 * first when its engine type sets Ext.Reverse=yes.
 */

void Rail_Portal_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini);
void Rail_Portal_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);

// Reads what a map sets for its portals, once its buildings are placed.
void Rail_Portal_Read_Map(CCINIClass const & ini);

// Sends the next train out of a portal when it is due.
void Rail_Portal_AI(BuildingClass * building);

// Whether the vehicle is the engine of a train that came out of a portal.
bool Rail_Portal_Is_Train(UnitClass const * unit);

// Whether a tunnel closed to trains lets this one in because the tunnel holds a portal.
bool Rail_Portal_Opens(CellClass const & mouth, FootClass const * foot);

// Whether a portal moves the train, so that the engine's own driving is held.
bool Rail_Portal_Moves(FootClass const * foot);

// Takes over a train that comes up to the tunnel of the portal it leaves through.
void Rail_Portal_Enter(UnitClass * unit);

// Moves a train in or out of a portal by one frame. Returns whether a portal moves the train.
bool Rail_Portal_Move(UnitClass * unit);

// Sends a train that has no more stations to call at on its way out. Returns the frames until it should be asked again.
int Rail_Portal_Send(UnitClass * engine);

// Frames a train waits where it stopped away from any station.
// Frames a train stops at a station: what the map sets for its portal, else the given time.
int Rail_Portal_Stop_Time(UnitClass const * engine, int standard);
int Rail_Portal_Wait(UnitClass const * engine, int normal);

void Rail_Portal_Object_Destroyed(AbstractClass const * object);
void Rail_Portal_Serialize(SaveStreamClass & stream);
void Rail_Portal_Post_Load(void);
