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
 * A production animation that replaces the first active animation. With Ext.ProductionHidesActive=yes in a
 * building's art section, the first active animation stops while the production animation plays and starts
 * again when it ends. Animations only draw over the building, so a part that the production animation moves
 * (a crane that drives away along its rails) cannot sit in the building image: it is drawn by the active
 * animation instead, and this keeps the two from showing the part twice.
 */

void Production_Anim_Read_Art(BuildingTypeClass const * type, CCINIClass const & art);
void Production_Anim_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc);
bool Production_Hides_Active(BuildingTypeClass const * type);

void Production_Anim_Object_Destroyed(AbstractClass const * object);
void Production_Anim_Serialize(SaveStreamClass & stream);
void Production_Anim_Post_Load(void);
