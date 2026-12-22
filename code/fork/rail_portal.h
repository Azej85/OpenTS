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
 * One train of a portal is out at a time, and it belongs to the building's owner. It calls at each station it can reach
 * once (fork/rail_station.h), then leaves through another portal if there is one, else through its own. With no station
 * and no other portal in reach, as when a bridge is down, it runs to the end of the track, waits and goes back; the
 * portal then sends no more trains until a station or another portal can be reached again. A train goes back tail
 * first when its engine type sets Ext.Reverse=yes.
 */

void Rail_Portal_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini);
void Rail_Portal_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);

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
int Rail_Portal_Wait(UnitClass const * engine, int normal);

void Rail_Portal_Object_Destroyed(AbstractClass const * object);
void Rail_Portal_Serialize(SaveStreamClass & stream);
void Rail_Portal_Post_Load(void);
