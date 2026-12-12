/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "point.h"
#include "rect.h"

class AbstractClass;
class CCINIClass;
class SaveStreamClass;
class TechnoClass;
class TechnoTypeClass;
class UnitTypeClass;


/*
 * Larger selection boxes for vehicles.
 * Ext.SelectionCells=N on a core defender vehicle type draws its building-style selection brackets and
 * pip bar over N by N cells. The unit's hit volume keeps its normal size.
 * Ext.SelectionStyle=Frame on a vehicle type that is not a core defender draws white corner brackets
 * and a health bar around the area its shapes cover at all its facings, so the frame keeps one size as the
 * vehicle turns. A voxel vehicle gets the area its model's sections cover at all 32 facings on flat ground.
 * Ext.SelectionFrameSize=width,height
 * in pixels replaces that area with a fixed one, centered on the ground point moved by
 * Ext.SelectionFrameOffset=x,y pixels (negative y is up).
 * Ext.SelectionClass= on any unit, infantry or aircraft type colours its selection brackets by role:
 * Harvester, Support, Air, Hero, Mission, Detector, Engineer, Spy or Stealth; Epic is another name for Hero.
 * Without the key a harvester or vein harvester vehicle is a Harvester, an engineer an Engineer, a disguised
 * infantry a Spy, and infantry or a vehicle whose weapon heals or repairs is Support. Hero brackets are drawn
 * twice, two pixels apart. The colours come from Ext.SelectionColor<Class>=R,G,B in [General]. A unit with a
 * limpet drone attached keeps the yellow brackets, and a buried unit the black ones.
 *
 * Role icons. Support, Harvester, Detector, Engineer, Spy and Stealth objects show a small icon in their class
 * colour just right of the health bar: medic cross or wrench, tiberium crown (orange vein tentacles for a
 * vein harvester), radar screen, flag, mask, half shaded circle. Ext.RoleIcon= on a type picks another
 * (None, Medic, Repair, Tiberium, Human, Radar, Flag, Mask, Stealth, Veins). The engine's own medic cross is not drawn for an object with a role icon.
 *
 * Ext.DisguiseBlink=yes in [General] shows a disguised infantry to its own player as its disguise and its
 * real look in turn, every half second.
 */

void Selection_Box_Read_INI(UnitTypeClass const * type, CCINIClass const & ini);
void Selection_Box_Read_Class(TechnoTypeClass const * type, CCINIClass const & ini);
void Selection_Box_Read_General(CCINIClass const & ini);
int Selection_Box_Bracket_Color(TechnoClass const * techno, int color);
bool Selection_Box_Draw_Select_Shape(TechnoClass const * techno, int shape, Point2D const & point, Rect const & cliprect);
Point3D Selection_Box_Dimensions(TechnoClass const * techno);
bool Selection_Box_Draw_Frame(TechnoClass const * techno, Point2D const & point, Rect const & cliprect);
bool Selection_Box_Has_Role_Icon(TechnoClass const * techno);
void Selection_Box_Draw_Role_Icon(TechnoClass const * techno, int bar_right, int bar_y, Rect const & cliprect);
bool Selection_Box_Show_Disguise_To_Owner(void);

void Selection_Box_Object_Destroyed(AbstractClass const * object);
void Selection_Box_Serialize(SaveStreamClass & stream);
void Selection_Box_Post_Load(void);
