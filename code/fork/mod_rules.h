/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once


/*
 * Mod rules: the file named by ModRules= in the [Files] section of OPENTS.INI is laid over the rules at the start of
 * every scenario, before the scenario's own overrides, so a mod can change a few keys without a full copy of the
 * rules. Without ModRules= nothing is read. The file named by ModArt= is laid over the art just before, so object
 * types the mod rules add can take their imagery from it.
 */

void Mod_Art_Apply(void);
void Mod_Rules_Apply(void);
