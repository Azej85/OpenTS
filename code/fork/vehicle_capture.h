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
class ObjectClass;
class TechnoTypeClass;
class AbstractClass;
class SaveStreamClass;


// Returns whether this soldier may take over the given vehicle: a vehicle of a passive (civilian or neutral) house
// that stands free on the map, entered by a soldier allowed to take vehicles over.
bool Can_Capture_Empty_Vehicle(InfantryClass const * soldier, ObjectClass const * object);

// Returns whether a soldier who enters the vehicle may take it over; a wreck cannot be taken over.
bool Can_Take_Over_Vehicle(ObjectClass const * object);

// Reads Ext.Capturable= for vehicles and Ext.CapturesVehicles= for infantry.
void Vehicle_Capture_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini);

void Vehicle_Capture_Object_Destroyed(AbstractClass const * object);
void Vehicle_Capture_Serialize(SaveStreamClass & stream);
void Vehicle_Capture_Post_Load(void);
