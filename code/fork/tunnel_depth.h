/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

class CCINIClass;
class FootClass;
class UnitTypeClass;


/*
 * Tunnel mouth depth: a voxel vehicle is drawn as one flat image at the depth of its centre, so the front of a vehicle
 * longer than a cell that already reaches into a tunnel is drawn over the portal and the rock. Ext.TunnelMouthDepth=N
 * in a vehicle type's section draws that vehicle N depth units further back while it stands on a tunnel entrance
 * cell, or on the cell in front of one heading in, so the portal covers the part inside. Set it only for long
 * vehicles: a vehicle shorter than a cell drawn that far back disappears before it reaches the opening.
 * 0, the default, keeps the original drawing.
 */

void Tunnel_Depth_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);

// Returns the extra depth for the object this frame, or 0 when it is not at a tunnel mouth.
int Tunnel_Mouth_Z_Adjust(FootClass const * object);
