/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "rect.h"
#include "vector3.h"

class CCINIClass;
class FootClass;
#include "rect.h"


/*
 * Tunnel mouth cut: a voxel vehicle near a tunnel mouth is drawn without the voxels that lie past the mouth, so a
 * vehicle of any length disappears into the portal and comes out of it a slice at a time. While part of a vehicle
 * inside a tunnel still stands outside a mouth, that part is drawn.
 */

// Returns whether the vehicle is drawn cut at a tunnel mouth this frame, with the planes of the cut (see
// Voxel_Clip_Set) in the vehicle's voxel draw space, centred on the vehicle. normals and offsets hold
// VOXEL_CLIP_PLANES_MAX entries.
bool Tunnel_Mouth_Clip(FootClass const * object, Vector3 * normals, float * offsets, int & count);

bool Tunnel_Mouth_Cuts(FootClass const * object);

// Returns whether the vehicle's shadow may fall behind the face of a tunnel mouth that has an opening.
bool Tunnel_Mouth_Shades(FootClass const * object);

// Clears from the vehicle's rendered shadow, pitch bytes a row in buffer, the pixels that fall on the ground behind
// the tunnel's face and outside its opening. origin is the tactical pixel of the top left corner of bounds.
void Tunnel_Mouth_Cut_Shadow(FootClass const * object, unsigned char * buffer, int pitch, Rect const & bounds, Point2D const & origin);

// Reads from a tile set's own section, for each tile NN that is a tunnel mouth:
// Ext.TileNNMouthDepth= leptons deeper than the mouth cell's centre where a vehicle is cut away entirely;
// Ext.TileNNMouthFace= leptons along the tunnel (negative: outside the mouth cell's centre) of the tunnel's face;
// Ext.TileNNMouthOpening= x,y,x,y,... the convex opening in the face, in screen pixels from the mouth cell's
// centre on the ground. Behind the face a vehicle shows only through the opening.
void Tunnel_Mouth_Read_Set(CCINIClass const & ini, char const * set_name, int first_tile, int tile_count);
