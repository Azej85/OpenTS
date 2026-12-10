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
class InfantryClass;
class SaveStreamClass;
class UnitClass;


/*
 * Salvage by computer players: an idle vehicle that tows wrecks fetches wrecks lying near its house's
 * repair bay, and an idle soldier that may take over empty vehicles takes over one nearby.
 * [General] Ext.AISalvage=no turns both off.
 */

void Salvage_Read_General(CCINIClass const & ini);
void Salvage_AI(UnitClass * unit);
void Salvage_AI(InfantryClass * soldier);
void Salvage_Serialize(SaveStreamClass & stream);
