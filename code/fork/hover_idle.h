/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

class AbstractClass;
class AircraftClass;
class CCINIClass;
class FootClass;
class Matrix3D;
class Point2D;
class SaveStreamClass;
class TechnoClass;
class TechnoTypeClass;


/*
 * Flight modes: an aircraft or jumpjet infantry type with Ext.HoverIdle=yes has an air mode and a ground mode, switched
 * with the deploy command or a click on the unit itself. In air mode the unit stays in the air where it stops and
 * sways gently; in ground mode it lands where it is, and jumpjet infantry walks. Ext.StartAirborne= picks the mode a
 * new unit starts in (aircraft default to air, infantry to ground). Ext.HoverSwayRoll= and Ext.HoverSwayPitch= set the
 * sway in degrees (defaults 5 and 2); 0 turns that sway off.
 * With Ext.IonStormLanding=yes in [General], every flying unit lands on the nearest clear cell once an ion storm is
 * announced, and units in air mode take off again after the storm.
 * The hover and sway come from the Crystallized Nexus mod for OpenRA by Astor.
 */

void Hover_Idle_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini);
void Hover_Idle_Read_General(CCINIClass const & ini);

bool Hover_Idle_Stays_Airborne(FootClass const * foot);
bool Hover_Idle_Enter_Idle_Mode(AircraftClass * aircraft);
bool Hover_Idle_Skips_Guard_Reset(AircraftClass const * aircraft);
bool Hover_Idle_JumpJet_Fly(FootClass const * foot, bool & fly);
void Hover_Idle_Draw(AircraftClass const * aircraft, Matrix3D & matrix, int & key, Point2D & offset);

bool Hover_Idle_Can_Toggle(TechnoClass const * techno);
bool Hover_Idle_Mode(TechnoClass const * techno, bool & grounded);
bool Hover_Idle_Click_Self(TechnoClass const * techno);
bool Hover_Idle_Toggle(TechnoClass * techno);
void Hover_Idle_AI(FootClass * foot);

void Hover_Idle_Object_Destroyed(AbstractClass const * object);
void Hover_Idle_Serialize(SaveStreamClass & stream);
void Hover_Idle_Post_Load(void);
