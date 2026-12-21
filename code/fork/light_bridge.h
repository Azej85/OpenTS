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
class CellClass;
class FootClass;
class ObjectClass;
class TechnoTypeClass;
class Coord;
struct ZoneConnectionClass;
template<class T> class DynamicVectorClass;


// Reads the map's [Ext.LightBridges] and lays each light rail bridge's walkable deck over its cells.
void Light_Bridge_Read_Scenario(CCINIClass const & ini);

// Adds one bridge zone connection for each light bridge deck found on the map.
void Light_Bridge_Add_Zone_Connections(DynamicVectorClass<ZoneConnectionClass> & connections);

// Is this zone connection one that Light_Bridge_Add_Zone_Connections added?
bool Light_Bridge_Is_Connection(ZoneConnectionClass const & connection);

// Percent of its normal speed a unit moves at on a light bridge deck (100 for now).
int Light_Bridge_Speed_Percent(FootClass const * foot);

// The point infantry heads to in a cell: on a light bridge deck it is moved onto the track line (cell middle).
Coord Light_Bridge_Deck_Coord(FootClass const * foot, Coord const & coord, bool bridge);

// Pixels an object is drawn higher than its position; above 0 for infantry on a light bridge deck.
int Light_Bridge_Draw_Lift(ObjectClass const * object);

// Is this cell a light bridge deck taken at deck height? The deck carries a rail track, so it counts as railroad.
bool Light_Bridge_Is_Rail_Deck(CellClass const & cell, int cell_height);

// Is a unit this high above the ground of the cell up on a light bridge deck? It is then lit as on a bridge,
// not by the water and cliff shadow below, and a trailer pulled there stays at its hitch's height.
bool Light_Bridge_Up_On_Deck(CellClass const & cell, int height_agl);

// Screen pixels down from a unit at this position to its shadow: the ground under a light bridge deck, 0 elsewhere.
int Light_Bridge_Shadow_Drop(Coord const & position);

// Is a vehicle at this height kept off a light bridge deck cell? Trains are not.
bool Light_Bridge_Blocks_Vehicle(TechnoTypeClass const & type, CellClass const & cell, int cell_height);
