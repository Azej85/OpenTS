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
class SaveStreamClass;
class CellClass;


/*
 * Tunnel width: tunnels narrower than the original three cells. Route finding links a tunnel mouth to its exit
 * only through the middle cell of a three cell mouth, so units refuse a one or two cell tunnel. With [General]
 * Ext.TunnelAnyWidth=yes every cell of a narrower mouth is linked to the exit its own [Tubes] entry names.
 * Three cell mouths keep the original link.
 */

void Tunnel_Width_Read_General(CCINIClass const & ini);
bool Tunnel_Width_Is_Link_Cell(CellClass const & cell);
void Tunnel_Width_Serialize(SaveStreamClass & stream);
