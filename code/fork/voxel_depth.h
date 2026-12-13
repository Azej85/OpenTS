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
class CCINIClass;
class SaveStreamClass;
class TechnoClass;
class TechnoTypeClass;


/*
 * Ext.VoxelDepthSort=yes on a type draws the sections of its voxel sorted by depth, each lit by its own transform,
 * so a section behind another one is hidden by it. Without the key the sections are drawn in file order, the later
 * one on top.
 */

void Voxel_Depth_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini);
bool Voxel_Depth_Sorted(TechnoClass const * techno);

void Voxel_Depth_Object_Destroyed(AbstractClass const * object);
void Voxel_Depth_Serialize(SaveStreamClass & stream);
void Voxel_Depth_Post_Load(void);
