/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "face.h"

class AbstractClass;
class SaveStreamClass;
class BuildingTypeClass;
class CCINIClass;
class CRCEngine;


/*
 * The facing a vehicle turns to before it deploys into this building. Ext.DeployFacing= in the building's art
 * section takes a direction from 0 to 255 (0 north, 64 east, 128 south, 192 west), so the vehicle stands as the
 * first frame of the building's buildup shows it. A building without the key keeps the engine's facing.
 */

void Deploy_Facing_Read_Art(BuildingTypeClass const * type, CCINIClass const & art);
void Deploy_Facing_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);
bool Deploy_Facing_Override(BuildingTypeClass const * type, Dir256 & facing);

void Deploy_Facing_Object_Destroyed(AbstractClass const * object);
void Deploy_Facing_Serialize(SaveStreamClass & stream);
void Deploy_Facing_Post_Load(void);
