/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/tunnel_mouth.h"
#include "_map.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "foot.h"
#include "globals.h"
#include "inline.h"
#include "tactical.h"
#include "_tactica.h"
#include "fork/voxel_clip.h"
#include "tube.h"
#include "tube.hh"
#include "unit.h"
#include "unittype.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>


// A vehicle whose centre is further than this from a mouth has no part behind the mouth or the tunnel's face.
static int const MOUTH_REACH = CELL_LEPTON_W * 3;

// Most corners an opening can have, so that it and the two cuts fit the clip planes.
static int const OPENING_CORNERS_MAX = VOXEL_CLIP_PLANES_MAX - 2;

// What a tile set says about one tile as a tunnel mouth.
struct MouthTileStruct
{
	int Depth = 0;
	int Face = 0;
	std::vector<double> Opening;	// x, y pairs, screen pixels from the mouth cell's centre on the ground.
};

static std::vector<MouthTileStruct> MouthTiles;


static MouthTileStruct const * Mouth_Tile(Cell const & cell)
{
	int const tile = Map[cell].ITType;
	if (tile < 0 || (size_t)tile >= MouthTiles.size()) {
		return(nullptr);
	}
	return(&MouthTiles[tile]);
}


void Tunnel_Mouth_Read_Set(CCINIClass const & ini, char const * set_name, int first_tile, int tile_count)
{
	if (first_tile < 0 || tile_count <= 0 || !ini.Is_Present(set_name)) {
		return;
	}
	for (int index = 0; index < tile_count; index++) {
		MouthTileStruct tile;
		char entry[64];
		std::sprintf(entry, FORK_INI_KEY("Tile%02dMouthDepth"), index + 1);
		tile.Depth = ini.Get_Int(set_name, entry, 0);
		std::sprintf(entry, FORK_INI_KEY("Tile%02dMouthFace"), index + 1);
		tile.Face = ini.Get_Int(set_name, entry, 0);
		std::sprintf(entry, FORK_INI_KEY("Tile%02dMouthOpening"), index + 1);
		char buffer[512];
		if (ini.Get_String(set_name, entry, "", buffer, sizeof(buffer)) > 0) {
			for (char * token = std::strtok(buffer, ", \t"); token != NULL; token = std::strtok(NULL, ", \t")) {
				tile.Opening.push_back(std::atof(token));
			}
			if (tile.Opening.size() % 2 != 0 || tile.Opening.size() < 6 || tile.Opening.size() > OPENING_CORNERS_MAX * 2) {
				tile.Opening.clear();
			}
		}
		if (tile.Depth == 0 && tile.Opening.empty()) {
			// The tile numbers belong to the theater being read, so what another theater left here goes.
			if ((size_t)(first_tile + index) < MouthTiles.size()) {
				MouthTiles[first_tile + index] = MouthTileStruct();
			}
			continue;
		}
		if (MouthTiles.size() <= (size_t)(first_tile + index)) {
			MouthTiles.resize(first_tile + index + 1);
		}
		MouthTiles[first_tile + index] = tile;
	}
}


/// <summary>
/// Returns whether the vehicle is near a tunnel mouth, together with the inward direction of the nearest mouth and
/// how far the vehicle's centre has gone past it, in leptons.
/// </summary>
static bool Nearest_Mouth(FootClass const * object, double & dir_x, double & dir_y, double & past, Cell & mouth_cell, int reach)
{
	if (object == nullptr || object->RTTI != RTTI_UNIT || object->IsOnBridge || object->IsInLimbo) {
		return(false);
	}
	if (!((UnitClass const *)object)->Class->IsVoxel) {
		return(false);
	}

	Coord const here = object->Render_Coord();
	bool found = false;
	double nearest = reach;
	for (int index = 0; index < Tubes.Count(); index++) {
		if (object->CurrentTube != TUBE_NONE && index != object->CurrentTube) {
			continue;
		}
		TubeClass const * tube = Tubes[index];
		for (int end = 0; end < 2; end++) {
			Cell cell = tube->Enter;
			FacingType inward = tube->EnterDir;
			if (end == 1) {
				if (tube->Dirs.empty()) {
					continue;
				}
				cell = tube->Exit;
				inward = FacingType((tube->Dirs.back() + FACING_COUNT / 2) % FACING_COUNT);
			}

			Cell const next = Adjacent_Cell(cell, inward);
			double ux = next.X - cell.X;
			double uy = next.Y - cell.Y;
			double const length = std::sqrt(ux * ux + uy * uy);
			if (length == 0.0) {
				continue;
			}
			ux /= length;
			uy /= length;

			Coord const mouth = Map[cell].Cell_Coord();
			double const rx = here.X - mouth.X;
			double const ry = here.Y - mouth.Y;
			double const along = rx * ux + ry * uy;
			double const across = std::fabs(rx * uy - ry * ux);
			if (across > CELL_LEPTON_W / 2 || std::fabs(along) >= nearest) {
				continue;
			}
			if (here.Z > Map.Get_Height_GL(mouth) + LEVEL_LEPTON_H * 2) {
				continue;
			}
			found = true;
			nearest = std::fabs(along);
			dir_x = ux;
			dir_y = uy;
			past = along;
			mouth_cell = cell;
		}
	}
	return(found);
}


bool Tunnel_Mouth_Clip(FootClass const * object, Vector3 * normals, float * offsets, int & count)
{
	double dir_x = 0.0;
	double dir_y = 0.0;
	double past = 0.0;
	Cell mouth_cell;
	if (!Nearest_Mouth(object, dir_x, dir_y, past, mouth_cell, MOUTH_REACH)) {
		return(false);
	}
	MouthTileStruct const * tile = Mouth_Tile(mouth_cell);
	int const depth = tile != nullptr ? tile->Depth : 0;

	// Leptons to voxel units, with the voxel Y axis pointing the other way to the map's.
	double const scale = ISO_TILE_PIXEL_W / std::sqrt(2.0) / CELL_LEPTON_W;
	Vector3 const normal = Vector3(float(dir_x / scale), float(-dir_y / scale), 0.0f);
	normals[0] = normal;
	offsets[0] = float(past - depth);
	count = 1;

	if (tile != nullptr && !tile->Opening.empty() && TacticalMap != nullptr) {
		normals[1] = normal;
		offsets[1] = float(past - tile->Face);
		count = 2;

		// Screen pixels per lepton along each world axis, and a voxel's world offset from the vehicle per voxel unit.
		double const reach = CELL_LEPTON_W * 100.0;
		Point2D const origin = TacticalMap->Coord_To_Pixel_Absolute(Coord(0, 0, 0));
		Point2D const along_x = TacticalMap->Coord_To_Pixel_Absolute(Coord(int(reach), 0, 0));
		Point2D const along_y = TacticalMap->Coord_To_Pixel_Absolute(Coord(0, int(reach), 0));
		Point2D const along_z = TacticalMap->Coord_To_Pixel_Absolute(Coord(0, 0, int(reach)));
		double const pixel[2][3] = {
			{ (along_x.X - origin.X) / reach, (along_y.X - origin.X) / reach, (along_z.X - origin.X) / reach },
			{ (along_x.Y - origin.Y) / reach, (along_y.Y - origin.Y) / reach, (along_z.Y - origin.Y) / reach },
		};
		double const voxel_world[3] = { 1.0 / scale, -1.0 / scale, 1.0 / scale };

		// Screen offset of the vehicle's centre from the mouth cell's centre on the ground.
		Coord const here = object->Render_Coord();
		Coord const mouth = Map[mouth_cell].Cell_Coord();
		double const world[3] = { double(here.X - mouth.X), double(here.Y - mouth.Y), double(here.Z - Map.Get_Height_GL(mouth)) };
		double centre[2];
		double per_voxel[2][3];
		for (int row = 0; row < 2; row++) {
			centre[row] = pixel[row][0] * world[0] + pixel[row][1] * world[1] + pixel[row][2] * world[2];
			for (int axis = 0; axis < 3; axis++) {
				per_voxel[row][axis] = pixel[row][axis] * voxel_world[axis];
			}
		}

		std::vector<double> const & corner = tile->Opening;
		int const corners = int(corner.size() / 2);
		double mid_x = 0.0;
		double mid_y = 0.0;
		for (int index = 0; index < corners; index++) {
			mid_x += corner[index * 2] / corners;
			mid_y += corner[index * 2 + 1] / corners;
		}
		for (int index = 0; index < corners; index++) {
			double const ax = corner[index * 2];
			double const ay = corner[index * 2 + 1];
			double const ex = corner[((index + 1) % corners) * 2] - ax;
			double const ey = corner[((index + 1) % corners) * 2 + 1] - ay;
			// Outside the edge is where ex * (y - ay) - ey * (x - ax) has the other sign to the opening's middle.
			double const side = (ex * (mid_y - ay) - ey * (mid_x - ax)) > 0.0 ? -1.0 : 1.0;
			normals[count] = Vector3(
				float(side * (ex * per_voxel[1][0] - ey * per_voxel[0][0])),
				float(side * (ex * per_voxel[1][1] - ey * per_voxel[0][1])),
				float(side * (ex * per_voxel[1][2] - ey * per_voxel[0][2])));
			offsets[count] = float(side * (ex * (centre[1] - ay) - ey * (centre[0] - ax)));
			count++;
		}
	}
	return(true);
}


bool Tunnel_Mouth_Shades(FootClass const * object)
{
	double dir_x = 0.0;
	double dir_y = 0.0;
	double past = 0.0;
	Cell mouth_cell;
	if (TacticalMap == nullptr || !Nearest_Mouth(object, dir_x, dir_y, past, mouth_cell, MOUTH_REACH)) {
		return(false);
	}
	MouthTileStruct const * tile = Mouth_Tile(mouth_cell);
	return(tile != nullptr && !tile->Opening.empty());
}


void Tunnel_Mouth_Cut_Shadow(FootClass const * object, unsigned char * buffer, int pitch, Rect const & bounds, Point2D const & origin)
{
	double dir_x = 0.0;
	double dir_y = 0.0;
	double past = 0.0;
	Cell mouth_cell;
	if (buffer == nullptr || TacticalMap == nullptr || !Nearest_Mouth(object, dir_x, dir_y, past, mouth_cell, MOUTH_REACH)) {
		return;
	}
	MouthTileStruct const * tile = Mouth_Tile(mouth_cell);
	if (tile == nullptr || tile->Opening.empty()) {
		return;
	}

	// Screen pixels per lepton along the map's X and Y on the ground, and the inverse of that.
	double const reach = CELL_LEPTON_W * 100.0;
	Point2D const zero = TacticalMap->Coord_To_Pixel_Absolute(Coord(0, 0, 0));
	Point2D const along_x = TacticalMap->Coord_To_Pixel_Absolute(Coord(int(reach), 0, 0));
	Point2D const along_y = TacticalMap->Coord_To_Pixel_Absolute(Coord(0, int(reach), 0));
	double const xx = (along_x.X - zero.X) / reach;
	double const xy = (along_y.X - zero.X) / reach;
	double const yx = (along_x.Y - zero.Y) / reach;
	double const yy = (along_y.Y - zero.Y) / reach;
	double const det = xx * yy - xy * yx;
	if (det == 0.0) {
		return;
	}

	Coord const mouth = Map[mouth_cell].Cell_Coord();
	Point2D mouth_pixel(0, 0);
	TacticalMap->Coord_To_Pixel(Coord(mouth.X, mouth.Y, Map.Get_Height_GL(mouth)), mouth_pixel);

	std::vector<double> const & corner = tile->Opening;
	int const corners = int(corner.size() / 2);
	double mid_x = 0.0;
	double mid_y = 0.0;
	for (int index = 0; index < corners; index++) {
		mid_x += corner[index * 2] / corners;
		mid_y += corner[index * 2 + 1] / corners;
	}

	for (int row = 0; row < bounds.Height; row++) {
		unsigned char * pixel = buffer + (bounds.Y + row) * pitch + bounds.X;
		for (int column = 0; column < bounds.Width; column++, pixel++) {
			if (*pixel == 0) {
				continue;
			}
			double const dx = origin.X + column - mouth_pixel.X;
			double const dy = origin.Y + row - mouth_pixel.Y;
			double const world_x = (dx * yy - dy * xy) / det;
			double const world_y = (dy * xx - dx * yx) / det;
			if (world_x * dir_x + world_y * dir_y <= tile->Face) {
				continue;
			}
			for (int index = 0; index < corners; index++) {
				double const ax = corner[index * 2];
				double const ay = corner[index * 2 + 1];
				double const ex = corner[((index + 1) % corners) * 2] - ax;
				double const ey = corner[((index + 1) % corners) * 2 + 1] - ay;
				double const inside = ex * (mid_y - ay) - ey * (mid_x - ax);
				double const here = ex * (dy - ay) - ey * (dx - ax);
				if ((inside > 0.0) != (here > 0.0)) {
					*pixel = 0;
					break;
				}
			}
		}
	}
}


bool Tunnel_Mouth_Cuts(FootClass const * object)
{
	double dir_x = 0.0;
	double dir_y = 0.0;
	double past = 0.0;
	Cell mouth_cell;
	return(Nearest_Mouth(object, dir_x, dir_y, past, mouth_cell, MOUTH_REACH));
}
