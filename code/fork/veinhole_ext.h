/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "ramp.hh"
#include "theater.hh"
#include "tiberium.hh"

class AbstractClass;
class BulletClass;
class AnimClass;
class BuildingClass;
class CellClass;
class FootClass;
class UnitClass;
class ColorScheme;
class HouseClass;
class TechnoTypeClass;
#include "_rect.h"
#include "point.h"
#include "rect.h"
#include <vector>

class ShapeSet;
class CCINIClass;
class Cell;
class Coord;
class ObjectTypeClass;
class SaveStreamClass;
class TechnoClass;
class ObjectClass;
class WarheadTypeClass;
class VeinholeMonsterClass;


/*
 * Veinhole levels: every veinhole monster has a level from 1 to 3. [General] Ext.VeinholeTypes=,
 * Ext.VeinholeImages=, Ext.VeinholeMaxGrowth= and Ext.VeinholeVeinDamage= give one comma separated
 * value per level; a level without a value uses the original rules. A map sets the level of a
 * monster in [Ext.Veinholes] with entries "n=X,Y,level"; an entry at a cell without a monster
 * places one there.
 */

void Veinhole_Read_General(CCINIClass const & ini);
// [General] Ext.VeinholeExtension=yes turns the whole extension on; while it is off, every entry point below
// leaves the original game unchanged. Default: off.
bool Veinhole_Extension(void);
void Veinhole_Read_Scenario(CCINIClass const & ini);
void Veinhole_Init_Theater(TheaterType theater);

int Veinhole_Level(VeinholeMonsterClass const * monster);

// Raises or lowers the level; a monster that changes level keeps its fraction of full strength.
void Veinhole_Set_Level(VeinholeMonsterClass * monster, int level);

ObjectTypeClass const * Veinhole_Type(VeinholeMonsterClass const * monster);
void const * Veinhole_Shape(VeinholeMonsterClass const * monster, void const * original);
int Veinhole_Body_Frame(VeinholeMonsterClass const * monster, int frame);
// Is the last swell and burst of a dying monster over, so its body can go?
bool Veinhole_Death_Finished(VeinholeMonsterClass const * monster);

// Whether the monster may spread further, and how many cells its growth queue may hold.
bool Veinhole_May_Grow(VeinholeMonsterClass const * monster);
int Veinhole_Queue_Limit(VeinholeMonsterClass const * monster);

// Damage the veins at a cell deal to an object standing on them each time they strike; 0 spares it.
int Veinhole_Vein_Damage(Cell const & cell, TechnoClass const * victim, int original);

// Feeding and promotion: per frame logic of a living monster, a vein cell of its patch that just matured,
// and an object its veins killed (which heals the owner).
void Veinhole_AI(VeinholeMonsterClass * monster);
void Veinhole_Vein_Matured(VeinholeMonsterClass * monster, Cell const & cell);
void Veinhole_Killed_On_Veins(Cell const & cell, int victim_strength, int victim_cost = 0);
// Veins of the first two levels drain units made of Tiberium; what they drain feeds the monster.
void Veinhole_Drained(Cell const & cell, TechnoClass const * victim, int damage);
// Units made of Tiberium are immune to veins in the original rules; a monster that absorbs them overrides that.
bool Veinhole_Absorbs(Cell const & cell, TechnoClass const * victim);
// A passive monster's veins hurt without provoking: the units they bite do not fire back on their own.
bool Veinhole_Provokes_At(Cell const & cell);
// Veins cling to units made of Tiberium: they walk slower, and in the zone around the body they are held still for a while.
int Veinhole_Speed_Percent(FootClass const * foot);
// A building set down on veins that entwine starts out held by them, with no grace to cut them first.
void Veinhole_Building_Placed(BuildingClass * building);
// Sonic weapons hit anything made of Tiberium harder; an open mouth takes more; one ion storm bolt never fells a monster;
// one super weapon strike kills a monster of any level.
int Veinhole_Damage_Bonus(ObjectClass const * target, int damage, WarheadTypeClass const * warhead, TechnoClass const * source);
// Marks a missile fired by a super weapon, so its blast alone counts as a super weapon strike on a monster.
void Veinhole_Mark_Super_Bullet(BulletClass const * bullet);
// Wraps the ground blast of a bullet; between the two calls a marked missile's blast is a super weapon strike.
void Veinhole_Begin_Blast(BulletClass const * bullet);
void Veinhole_End_Blast(void);
// Returns the living monster whose 3x3 body covers the cell when a super weapon strikes it, otherwise nullptr.
VeinholeMonsterClass * Veinhole_Super_Weapon_Target(Cell const & cell, WarheadTypeClass const * warhead, TechnoClass const * source);

// Gas: returns true when the level replaces the original cloud from the mouth; the second level releases gas
// under the units on its veins, the last level none. A dying monster of the last level fills its patch with gas.
bool Veinhole_Puff_Gas(VeinholeMonsterClass * monster);
void Veinhole_Death_Gas(VeinholeMonsterClass * monster);

// Releases the soldiers a dying monster holds and lets out its death gas.
void Veinhole_Monster_Died(VeinholeMonsterClass * monster);

// Leaves the load of a destroyed harvester on the ground as Tiberium, for a monster to eat.
void Veinhole_Harvester_Spill(UnitClass const * unit);

// Draws the tentacles of the last level and the soldiers they hold, after every object on the tactical view.
void Veinhole_Draw_Tentacles(Rect const & cliprect);

// Number of soldiers the monster holds in its tentacles.
int Veinhole_Grab_Count(VeinholeMonsterClass const * monster);

// Buildings: veins of every level entwine a building standing on them and in time switch it off.
void Veinhole_Update_Buildings(void);
int Veinhole_Entwine_Percent(BuildingClass const * building);

// A fully entwined building is held by the veins: it cannot be sold or repaired until they are gone from under it.
bool Veinhole_Building_Held(BuildingClass const * building);
// A held building is switched off and does not produce, unless an engineer has bypassed the veins for a while.
bool Veinhole_Building_Disabled(BuildingClass const * building);
// Production of this type waits while every factory of the house that could make it is switched off.
bool Veinhole_Factory_Held(HouseClass const * house, TechnoTypeClass const * type);
// An engineer entering a switched-off building of its own side reconnects it inside: it works for a while, the
// veins stay on it.
bool Veinhole_Engineer_Bypass(BuildingClass * building);
// Ticks left of an engineer's bypass of the veins on this building, 0 when there is none.
int Veinhole_Bypass_Left(BuildingClass const * building);

// Change of the light a building is drawn with; an entwined building darkens.
int Veinhole_Building_Light(BuildingClass const * building);

// Cutting: a sonic wave or a firestorm wall clears the veins at a cell; they grow back while the monster lives.
void Veinhole_Cut_Veins(Cell const & cell);
bool Veinhole_May_Grow_At(VeinholeMonsterClass const * monster, Cell const & cell);
void Veinhole_Release_Cell(Cell const & cell);
void Veinhole_Vein_Reduced(Cell const & cell);
void Veinhole_Sonic_Clear(Cell const & cell);
// A sonic wave from start to end cuts a straight scar: the veins and crystals of every cell in it are shattered.
void Veinhole_Sonic_Scar(void const * wave, Coord const & start, Coord const & end);
// Around drawing an overlay: keeps the pixels inside a scar and puts them back, so the overlay is cut along the scar.
bool Veinhole_Scar_Cut_Begin(CellClass const & cell, Rect const & cliprect);
void Veinhole_Scar_Cut_End(void);
// Is any cell still showing the grit and dust of a sonic wave?
bool Veinhole_Any_Crushed(void);
// Draws the crushed veins of a cell on the ground, or with top its dust and shattering crystals over the overlays.
void Veinhole_Draw_Crushed(CellClass const & cell, Point2D const & xpoint, Rect const & cliprect, bool top);

// Veins on cliffs: with Ext.VeinCliffs= set, veins below a cliff climb half its wall and veins above hang a
// quarter down; the two never meet. The vines are drawn over the rock pixels already on screen. Drawing only.
// Vein_Cliffs also lets veins grow right up to rock, which the original keeps one cell away.
bool Veinhole_Vein_Cliffs(void);
// Lets the monsters grow onto the slope left by a collapsed destroyable cliff around the cell.
void Veinhole_Cliff_Collapsed(Cell const & cell);
void Veinhole_Draw_Cliff_Veins(CellClass const & cell, Point2D const & xpoint, Rect const & cliprect);
bool Veinhole_Tree_Infested(Cell const & cell);
// Test hook: sets the entwining of every building to the percent given.
void Veinhole_Test_Entwine(int percent);
// Test hook: logs the level, food and vein count of every monster.
void Veinhole_Test_Report(void);
// Test hook: adds food to the monster at the cell and sets its strength to the percent given, if not negative.
bool Veinhole_Test_Feed(Cell const & cell, int food, int percent);
// Whether the cell lies in the pit of a dead monster or on its rim, whose veins stay for good.
bool Veinhole_Dead_Pit_Vein(Cell const & cell);
// Test hook: percent of the building's foundation cells under veins that entwine.
int Veinhole_Test_Cover(BuildingClass const * building);
// Test hook: grows veins ring by ring round the monster at the cell until that many cells carry them.
int Veinhole_Test_Fill(Cell const & center, int count);
// Winds veins over a building: its concrete is overgrown and strands climb its walls from the ground on every side.
void Veinhole_Building_Entwine(BuildingClass const * building, ShapeSet const * body, int bodyframe, ShapeSet const * bib, int bibframe, Point2D const & drawpoint, Rect const & cliprect, bool attached = false);
// The entwined building an attached animation belongs to, or null when no veins hold its building.
BuildingClass const * Veinhole_Anim_Building(AnimClass const * anim);
Rect Veinhole_Tree_Begin(Point2D const & drawpoint, int width, int height, Rect const & cliprect, std::vector<unsigned short> & before);
void Veinhole_Tree_End(Rect const & area, std::vector<unsigned short> const & before, Cell const & cell, bool infested);
void Veinhole_Vein_Grew(Cell const & cell);

// Whether Ext.VeinsTouchTiberium= lets veins grow on cells next to Tiberium.
bool Veinhole_Veins_Touch_Tiberium(void);

// Veins under Tiberium: with Ext.VeinsTouchTiberium= set, a monster's veins grow on under the crystals of a
// Tiberium cell, which keeps its overlay. Grow_Under claims the cell for the monster and returns true while
// the monster owns veins there.
bool Veinhole_May_Grow_Under(Cell const & cell);
bool Veinhole_Grow_Under(VeinholeMonsterClass * monster, Cell const & cell);
bool Veinhole_Vein_Under(CellClass const & cell);

// Railroad tracks named in Ext.VeinTracks= do not stop veins: they grow up to the track and under it, and their edges
// lie over it. A train that stands on such a cell for Ext.VeinTrainSeconds= is caught and loses Ext.VeinTrainDamage=
// strength each second, whatever its armor; a moving train is never harmed. Without the first key tracks block veins.
bool Veinhole_Is_Vein_Track(CellClass const & cell);
void Veinhole_Draw_Track_Veins(CellClass const & cell, Point2D const & xpoint, Rect const & cliprect);
// True when the unit fires a sonic wave and the cell holds veins it would cut.
bool Veinhole_Can_Cut_Veins(TechnoClass const * techno, Cell const & cell);
// True when a selected unit would cut the veins in the cell on a force-fire, so the cut-veins cursor is shown.
bool Veinhole_Cut_Cursor(Cell const & cell);

// Recolors the veins just drawn in a cell: under a field a monster sucks from they take the Tiberium's color,
// and the veins of a monster of the last level show red pieces.
void Veinhole_Tint_Vein(CellClass const & cell, Rect const & cliprect);

// Soot left on the ground by firestorm walls, drawn under the objects.
void Veinhole_Draw_Soot(Rect const & cliprect);

// Color scheme for the crystals of a cell that is turning red under veins of the last level.
ColorScheme * Veinhole_Tiberium_Scheme(CellClass const & cell, ColorScheme * original);
void Veinhole_Tint_Turning(CellClass const & cell, Rect const & cliprect);


// Selling: a refinery takes the load of a vein harvester and pays Ext.VeinPrice= per load unit.
bool Veinhole_Refinery_Buys_Veins(BuildingClass const * building, TechnoClass const * from);
bool Veinhole_Sell_Veins(BuildingClass const * building, HouseClass * house, int amount);

// A Tiberium tree next to veins of the last level spreads red Tiberium; returns true when it did instead of its own.
bool Veinhole_Tree_Spreads_Red(Cell const & cell);
// New Tiberium may grow over a full vein of the last level; it sinks the vein and grows red.
bool Veinhole_Takes_Tiberium(CellClass const & cell);
TiberiumType Veinhole_Tiberium_Onto_Vein(CellClass & cell, TiberiumType type);
// Red Tiberium poisons every infantry, Tiberium-proof ones too, and harvesters do not seek it out.
bool Veinhole_Poisons_All(TiberiumType type);
bool Veinhole_Shuns_Tiberium(CellClass const & cell);
// Extra path cost for a soldier stepping onto red Tiberium or next to it.
float Veinhole_Path_Penalty(CellClass const & cell, FootClass const * foot);
// Red Tiberium between a soldier and its goal: the path search may leave its corridor to walk around it.
bool Veinhole_Red_Between(Cell const & from, Cell const & to, FootClass const * foot);
// A shortcut a finished path takes may not lead a soldier over red Tiberium.
bool Veinhole_Path_Blocks_Shortcut(CellClass const & cell, FootClass const * foot);

// An electromagnetic pulse closes the monster for the time its level sets.
void Veinhole_EMP(VeinholeMonsterClass * monster, int duration);

// Money in the crate a killed monster left at the cell; the crate's record is dropped when it is read.
int Veinhole_Crate_Money(Cell const & cell);

void Veinhole_Detach_All(AbstractClass const * target, bool all);
void Veinhole_Object_Destroyed(AbstractClass const * object);
void Veinhole_Serialize(SaveStreamClass & stream);
void Veinhole_Post_Load(void);
void Veinhole_Clear_Scenario(void);
