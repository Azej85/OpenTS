/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "fork/rail_coupling.h"
#include "face.h"
#include "inline.h"
#include <cmath>


// Leptons along the path between the points that set a rail car's facing: about one car's wheelbase.
static constexpr int WHEELBASE = 128;


static int Flat_Distance(Coord const & from, Coord const & to)
{
	return(Coord(to.X - from.X, to.Y - from.Y, 0).Length());
}


// Finds the point the given distance back along the path from its newest point. Returns the index of the
// oldest point still needed; a path shorter than the distance yields its oldest point.
static size_t Path_Point(std::vector<Coord> const & path, int distance, Coord & point)
{
	int remaining = std::max(distance, 0);
	for (size_t index = path.size() - 1; index > 0; index--) {
		Coord const & front = path[index];
		Coord const & back = path[index - 1];
		int const length = Flat_Distance(back, front);
		if (length >= remaining && length > 0) {
			point = Coord(
				front.X + (back.X - front.X) * remaining / length,
				front.Y + (back.Y - front.Y) * remaining / length,
				front.Z + (back.Z - front.Z) * remaining / length);
			return(index - 1);
		}
		remaining -= length;
	}
	point = path.front();
	return(0);
}


/// <summary>
/// Records the hitch in the path of the vehicle in front and finds where the rail car stands on that path.
/// The path starts, when empty, as a straight line from the hitch back through the car's centre, so a car placed
/// on the map behind its vehicle couples where it stands. Points the car has passed are dropped.
/// </summary>
bool Rail_Coupling_Place(std::vector<Coord> & path, Coord const & hitch, Coord const & car, int distance, Coord & spot, DirType & facing)
{
	if (path.empty()) {
		int const reach = Flat_Distance(car, hitch);
		if (reach > 0) {
			int const back = distance + WHEELBASE;
			path.push_back(Coord(
				hitch.X + (car.X - hitch.X) * back / reach,
				hitch.Y + (car.Y - hitch.Y) * back / reach,
				car.Z));
		}
		path.push_back(hitch);
	} else if (path.back() != hitch) {
		path.push_back(hitch);
	}

	Coord front;
	Coord rear;
	Path_Point(path, distance, spot);
	Path_Point(path, std::max(distance - WHEELBASE / 2, 0), front);
	size_t const oldest = Path_Point(path, distance + WHEELBASE / 2, rear);
	if (oldest > 0) {
		path.erase(path.begin(), path.begin() + oldest);
	}
	if (Flat_Distance(rear, front) > 0) {
		facing = ::Direction(rear, front);
	}
	return(spot != car);
}
