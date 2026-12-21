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
class BuildingTypeClass;
class CCINIClass;
class CRCEngine;
class SaveStreamClass;
class UnitClass;
class UnitTypeClass;


/*
 * Rail stations: a building whose type sets Ext.RailStation=yes serves the nearest track a train can reach, at most
 * Ext.RailStationRange= cells (default 3) from its foundation. A train engine whose type sets Ext.RailShuttle=yes
 * drives by itself to the station it can reach and has not been at for the longest time, stops with the middle of the
 * train at the station and waits Ext.RailStopTime= frames (default 150). It backs up where the way ahead is longer or
 * missing if its type sets Ext.Reverse=yes (fork/rail_reverse.h). The engine of a human player and one in a team take
 * no such trips.
 * Each arrival brings the station's owner Ext.RailDeliveryMoney= credits and the soldiers and vehicles listed in
 * Ext.RailDeliveryUnits=. An owner with MultiplayPassive=yes, such as Neutral, gets nothing. A train of an owner that
 * is not passive delivers only to its allies. Capturable=yes on the station makes the delivery a prize to fight for.
 */

void Rail_Station_Read_INI(BuildingTypeClass const * type, CCINIClass const & ini);
void Rail_Station_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Rail_Station_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);
void Rail_Station_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc);

// Sends a shuttle train on to its next station and hands over its delivery when it arrives.
void Rail_Station_AI(UnitClass * unit);

void Rail_Station_Object_Destroyed(AbstractClass const * object);
void Rail_Station_Serialize(SaveStreamClass & stream);
void Rail_Station_Post_Load(void);
