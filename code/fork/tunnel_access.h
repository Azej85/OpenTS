/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include <functional>

class AbstractClass;
class SaveStreamClass;
class CCINIClass;
class CellClass;
class FootClass;
class UnitTypeClass;


/*
 * Tunnel access: which objects may use a tunnel. A tile set of the theater INI lists them in Ext.TunnelAllows=,
 * any of Infantry, Light, Vehicles and Trains; Vehicles includes Light. A set without the key lets every object
 * through, as the original game does. A vehicle type counts as Light with Ext.TunnelLight=yes. Route finding
 * leaves out a tunnel the object may not use, and the move cursor over its mouth shows the no-entry cursor.
 */

void Tunnel_Access_Read_Set(CCINIClass const & ini, char const * section, int first_tile, int tile_count);
void Tunnel_Access_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
bool Tunnel_Access_Allows(CellClass const & cell, FootClass const * foot);
void Tunnel_Access_Ban_Closed_Links(FootClass const * foot, std::function<void(int, int, int)> const & ban);

void Tunnel_Access_Object_Destroyed(AbstractClass const * object);
void Tunnel_Access_Serialize(SaveStreamClass & stream);
void Tunnel_Access_Post_Load(void);
