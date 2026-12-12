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
 * Trigger animations by name: the "play animation" trigger action takes an index into the animation list,
 * and the engine builds that list while it reads the rules (every reference to an unlisted animation adds
 * one), so a map maker cannot count it reliably. The parameter may instead be the animation's name, e.g.
 *     01000000=1,41,0,MNTKJAZD,0,0,0,0,A
 * The animation must be declared in an [Animations] list (rules or the map) so its art section is read.
 */

int Trigger_Anim_Read(char const * text, int value);
void Trigger_Anim_Played(int anim, int waypoint);
