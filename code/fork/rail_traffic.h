/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once

#include "crate.h"

#include <vector>

class AbstractClass;
class FootClass;
class SaveStreamClass;
class UnitClass;


/*
 * Rail traffic: a shuttle train (fork/rail_station.h) holds the track cells of its whole trip before it sets out and
 * gives them back as it passes them, and it keeps to those cells on the way. A train that drives by an order of its
 * owner holds the cells it stands on and those of its way to its destination.
 */

// A drive of a train to a cell its engine stops on.
struct RailTrip
{
	bool IsBackward = false;

	// Whether the track is long enough for the whole train to stand with its engine on the last cell.
	bool IsComplete = false;

	Cell Stop = CELL_NONE;

	// Every cell the train covers on the way, from its trailing end where it stands now to its leading end on arrival.
	std::vector<Cell> Cells;

	// The part of those cells the train stands on at the end.
	std::vector<Cell> Final;
};

// While one exists, no train route enters the given cells.
class RailClosure
{
	public:
		explicit RailClosure(std::vector<Cell> const & cells);
		~RailClosure(void);
		RailClosure(RailClosure const &) = delete;
		RailClosure & operator = (RailClosure const &) = delete;

	private:
		std::vector<Cell> const * Previous;
};

// Works out the drive to a cell. Returns false when the train cannot get there.
bool Rail_Trip(UnitClass * engine, Cell const & stop, RailTrip & trip);

// Whether two lists of cells share one.
bool Rail_Cells_Meet(std::vector<Cell> const & left, std::vector<Cell> const & right);

// Every engine or single car standing or driving on the map, in the order of the unit list.
std::vector<UnitClass *> Rail_Trains(void);

// The cells a train stands on and those left of its way.
std::vector<Cell> Rail_Held_Cells(UnitClass * engine);

// Holds the cells of a trip until the train arrives or gets another order.
void Rail_Traffic_Hold(UnitClass * engine, RailTrip const & trip);

// Takes a move order given to a vehicle: one to another cell than the end of the trip gives the cells back.
void Rail_Traffic_Order(UnitClass * unit, AbstractClass * target);

// Whether a route of the train may enter a cell.
bool Rail_Traffic_Allows_Cell(FootClass const * foot, Cell const & cell);

void Rail_Traffic_Object_Destroyed(AbstractClass const * object);
void Rail_Traffic_Serialize(SaveStreamClass & stream);
void Rail_Traffic_Post_Load(void);
