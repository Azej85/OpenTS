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
class Surface;


/*
 * Tunnel lines: with [General] Ext.ShowTunnelLinks=yes the map shows every [Tubes] entry as a dashed line from the
 * cell it is entered at to its exit cell, the dashes moving toward the exit. A cyan line has an entry back the other
 * way; a yellow one leads one way only. A red square marks a tunnel mouth cell that no [Tubes] entry starts from.
 * It is meant for building and checking maps and is off by default.
 */

void Tunnel_Lines_Read_General(CCINIClass const & ini);
void Tunnel_Lines_Draw(Surface & surface);
