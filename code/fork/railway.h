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


/*
 * The main switch of the railway modules: track lines, light bridges, rail couplers, reversing trains, stations and
 * veins on tracks. Ext.Railway=no in [General] of the rules or of a map makes them ignore every key they read.
 */

bool Railway_Enabled(void);

void Railway_Read_General(CCINIClass const & ini);
void Railway_Serialize(SaveStreamClass & stream);
