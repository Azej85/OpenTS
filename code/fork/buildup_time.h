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


/*
 * Ext.BuildupTime= in a building's art section sets how long its buildup animation plays, in minutes, as
 * BuildupTime= in [General] does for every building. A building whose buildup has more frames, such as a yard that
 * unfolds from a vehicle, can so play them all at the speed they were made for without slowing any other building.
 * A building without the key keeps the general time.
 */

void Buildup_Time_Read_Art(BuildingTypeClass const * type, CCINIClass const & art);
void Buildup_Time_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);
double Buildup_Time(BuildingTypeClass const * type, double general);

void Buildup_Time_Object_Destroyed(AbstractClass const * object);
void Buildup_Time_Serialize(SaveStreamClass & stream);
void Buildup_Time_Post_Load(void);
