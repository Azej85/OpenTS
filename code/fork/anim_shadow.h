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
class AnimTypeClass;
class CCINIClass;
class CRCEngine;
class SaveStreamClass;


/*
 * Ext.Shadow=yes in an animation's art section makes the animation draw its own shadow: the second half of its
 * shape file holds one shadow frame for each image frame, as a unit's shape does. A building animation that moves
 * a part of the building, such as a crane, can so move the part's shadow on the ground with it.
 */

void Anim_Shadow_Read_INI(AnimTypeClass const * type, CCINIClass const & ini);
void Anim_Shadow_Compute_CRC(AnimTypeClass const * type, CRCEngine & crc);
bool Anim_Draws_Shadow(AnimTypeClass const * type);

void Anim_Shadow_Object_Destroyed(AbstractClass const * object);
void Anim_Shadow_Serialize(SaveStreamClass & stream);
void Anim_Shadow_Post_Load(void);
