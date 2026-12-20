/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "matrix3d.h"
#include "vector3.h"
#include "voxlib.h"

struct VoxelFuncArgumentStruct;


/*
 * Voxel clip plane: while a plane is set, every voxel layer prepared for drawing leaves out the voxels on the
 * positive side of the plane, so a model can be cut where it passes behind solid scenery.
 */

// Most planes one draw can be cut by.
#define VOXEL_CLIP_PLANES_MAX 16

// Each plane is normal . p + offset, for p in the space that view maps into the voxel draw system's space.
// One plane: a voxel is cut where it is above zero. Three or more: a voxel is cut where the first is above zero, or
// where the second is above zero and so is any of the rest (behind a face, outside an opening).
void Voxel_Clip_Set(Matrix3D const & view, Vector3 const * normals, float const * offsets, int count);
void Voxel_Clip_Clear(void);

// Returns how many planes are set (0 for none) and fills planes with them in the layer's voxel index space.
int Voxel_Clip_Layer_Planes(Matrix3D const & transform, VoxelLibrary::LayerInfoStruct const & info, float planes[][4]);

// Points the drawer's span tables and voxel data at a copy of the layer without the voxels the planes cut.
// The copy stays valid until the next call.
void Voxel_Clip_Apply(float const planes[][4], int count, VoxelFuncArgumentStruct & arg);
