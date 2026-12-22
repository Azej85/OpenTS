/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/rail_path.h"

#include "_map.h"
#include "ccini.h"
#include "cell.h"
#include "foot.h"
#include "fork/fork.h"
#include "fork/railway.h"
#include "fork/light_bridge.h"
#include "fork/sidetable.h"
#include "fork/trailer.h"
#include "inline.h"
#include "overtype.h"
#include "ramp.hh"
#include "techtype.h"
#include "unit.h"
#include "voxel.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>


// Farther than this from every line, a step keeps the engine's position (a track drawn without lines).
static constexpr int SNAP_DISTANCE = CELL_LEPTON_W * 3 / 8;


// A step between two cells follows a line passing its midpoint within this distance, at an angle of at most 22 degrees
// (the square of its cosine). On the track set the steps along a line are within 5 degrees, the others beyond 43.
static constexpr double STEP_DISTANCE = CELL_LEPTON_W * 0.45;
static constexpr double STEP_COS2 = 0.86;

// How far from the middle of the steps before and after a turn the line that makes the turn may pass, in leptons.
// Measured over every element of the track set: at most 26 on curves and switches, at least 90 on a crossing.
static constexpr double TURN_DISTANCE = 60;


// How many heights a track off the ground gives from one edge of its cell to the other.
static constexpr int SLOPE_POINTS = 9;

// How far before and behind its centre a train on a slope rests on the track, in leptons.
static constexpr int AXLE_DISTANCE = 96;


struct TrackLineData
{
	// Per frame: for each line its point count, then x, y of each point.
	std::vector<std::vector<int>> Frames;

	// Per frame: nothing for a track on the ground, else the axis and SLOPE_POINTS heights.
	std::vector<std::vector<int>> Slopes;
};


static SideTable<TrackLineData> & Types(void)
{
	static SideTable<TrackLineData> * table = new SideTable<TrackLineData>;
	return(*table);
}


static std::vector<int> Parse_Lines(char const * text)
{
	std::vector<int> out;
	char buffer[512];
	std::strncpy(buffer, text, sizeof(buffer) - 1);
	buffer[sizeof(buffer) - 1] = '\0';
	char * line_context = nullptr;
	for (char * line = strtok_s(buffer, "|", &line_context); line != nullptr; line = strtok_s(nullptr, "|", &line_context)) {
		std::vector<int> values;
		char * value_context = nullptr;
		for (char * value = strtok_s(line, ",", &value_context); value != nullptr; value = strtok_s(nullptr, ",", &value_context)) {
			values.push_back(std::atoi(value));
		}
		int const points = (int)values.size() / 2;
		if (points >= 2) {
			out.push_back(points);
			out.insert(out.end(), values.begin(), values.begin() + points * 2);
		}
	}
	return(out);
}


static TrackLineData const * Lines_Of(CellClass const & cell)
{
	return(!Railway_Enabled() || cell.Overlay == OVERLAY_NONE ? nullptr : Types().Find(OverlayTypes[cell.Overlay]));
}


/// <summary>
/// Reads Ext.TrackLines= for an overlay type and the frame lines of the section it names. A key the INI omits keeps
/// the lines an earlier INI gave the type; an empty value removes them.
/// </summary>
void Rail_Path_Read_INI(OverlayTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("TrackLines"))) {
		return;
	}
	char section[64];
	ini.Get_String(name, FORK_INI_KEY("TrackLines"), "", section, sizeof(section));
	if (section[0] == '\0') {
		if (TrackLineData * lines = Types().Find(type)) {
			lines->Frames.clear();
			lines->Slopes.clear();
		}
		return;
	}
	TrackLineData & data = Types().Fetch(type);
	data.Frames.clear();
	data.Slopes.clear();
	for (int frame = 0; frame < 256; frame++) {
		char key[8];
		char value[512];
		std::snprintf(key, sizeof(key), "%d", frame);
		ini.Get_String(section, key, "", value, sizeof(value));
		std::vector<int> lines = Parse_Lines(value);
		if (!lines.empty()) {
			data.Frames.resize(frame + 1);
			data.Frames[frame] = std::move(lines);
		}

		std::snprintf(key, sizeof(key), "S%d", frame);
		ini.Get_String(section, key, "", value, sizeof(value));
		std::vector<int> slope;
		char * context = nullptr;
		for (char * number = strtok_s(value, ",", &context); number != nullptr; number = strtok_s(nullptr, ",", &context)) {
			slope.push_back(std::atoi(number));
		}
		if ((int)slope.size() == 1 + SLOPE_POINTS) {
			data.Slopes.resize(frame + 1);
			data.Slopes[frame] = std::move(slope);
		}
	}
}


bool Rail_Is_Track(CellClass const & cell)
{
	return(cell.Land_Type() == LAND_RAILROAD || Light_Bridge_Is_Rail_Deck(cell, -1));
}


// The lines of the overlay a cell shows, or null when it has none.
static std::vector<int> const * Cell_Lines(Cell const & at)
{
	if (!Map.In_Radar(at)) {
		return(nullptr);
	}
	CellClass const & cell = Map[at];
	if (cell.Overlay == OVERLAY_NONE) {
		return(nullptr);
	}
	TrackLineData const * data = Lines_Of(cell);
	if (data == nullptr || cell.OverlayData >= data->Frames.size() || data->Frames[cell.OverlayData].empty()) {
		return(nullptr);
	}
	return(&data->Frames[cell.OverlayData]);
}


bool Rail_Path_Has_Lines(CellClass const & cell)
{
	return(Lines_Of(cell) != nullptr);
}


bool Rail_Path_Is_On_Slope(CellClass const & cell)
{
	if (Lines_Of(cell) == nullptr) {
		return(false);
	}
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			Cell const at(cell.CellID.X + dx, cell.CellID.Y + dy);
			if (Map.In_Radar(at) && Map[at].Ramp != RAMP_NONE) {
				return(true);
			}
		}
	}
	return(false);
}


// The height of the track at a spot: that of the overlay when it gives one, else that of the ground.
static double Track_Height(double x, double y)
{
	Coord const spot((int)x, (int)y, 0);
	Cell const at = spot.As_Cell();
	if (!Map.In_Radar(at)) {
		return(0);
	}
	CellClass const & cell = Map[at];
	if (cell.Overlay != OVERLAY_NONE) {
		TrackLineData const * data = Lines_Of(cell);
		if (data != nullptr && cell.OverlayData < data->Slopes.size() && !data->Slopes[cell.OverlayData].empty()) {
			std::vector<int> const & slope = data->Slopes[cell.OverlayData];
			double const along = slope[0] == 0 ? x - at.X * (double)CELL_LEPTON_W : y - at.Y * (double)CELL_LEPTON_H;
			double const place = std::clamp(along / CELL_LEPTON_W, 0.0, 1.0) * (SLOPE_POINTS - 1);
			int const index = std::min((int)place, SLOPE_POINTS - 2);
			double const part = place - index;
			return(cell.Height * (double)LEVEL_LEPTON_H + slope[1 + index] * (1 - part) + slope[2 + index] * part);
		}
	}
	return(Map.Get_Height_GL(spot));
}


bool Rail_Path_Slope_Matrix(UnitClass const * unit, Matrix3D & matrix)
{
	if (unit == nullptr || (!unit->TClass->IsTrain && !Is_Rail_Car(unit)) || !Rail_Path_Is_On_Slope(Map[unit->PositionCoord])) {
		return(false);
	}
	Coord const & center = unit->PositionCoord;
	float const angle = (float)unit->PrimaryFacing.Current().As_Radian();

	// The voxel's Y axis runs against the map's.
	double const step_x = DetMath::cos(angle) * AXLE_DISTANCE;
	double const step_y = -DetMath::sin(angle) * AXLE_DISTANCE;
	double const front = Track_Height(center.X + step_x, center.Y + step_y);
	double const back = Track_Height(center.X - step_x, center.Y - step_y);
	double const lift = (front + back) / 2 - center.Z;
	if (std::fabs(lift) > LEVEL_LEPTON_H) {
		return(false);
	}

	// Leptons to voxel units: a cell's diagonal spans ISO_TILE_PIXEL_W voxels on screen.
	double const scale = ISO_TILE_PIXEL_W / std::sqrt(2.0) / CELL_LEPTON_W;
	matrix.Make_Identity();
	matrix.Translate_Z((float)(lift * scale));
	matrix.Rotate_Z(angle);
	matrix.Rotate_Y(-(float)std::atan2(front - back, 2.0 * AXLE_DISTANCE));
	return(true);
}


// Whether one line of a cell runs from the step that enters it to the step that leaves it. Two straight tracks that
// cross have no such line, so a train goes straight over a crossing; a curve or a switch branch has one.
static bool Line_Makes_Turn(std::vector<int> const & lines, int last_x, int last_y, int step_x, int step_y)
{
	double const ends[2][2] = {
		{(1 - last_x) * (CELL_LEPTON_W / 2.0), (1 - last_y) * (CELL_LEPTON_H / 2.0)},
		{(1 + step_x) * (CELL_LEPTON_W / 2.0), (1 + step_y) * (CELL_LEPTON_H / 2.0)}
	};
	for (std::size_t i = 0; i < lines.size(); i += 1 + lines[i] * 2) {
		bool near_end[2] = {false, false};
		for (int p = 0; p + 1 < lines[i]; p++) {
			double const ax = lines[i + 1 + p * 2];
			double const ay = lines[i + 2 + p * 2];
			double const sx = lines[i + 3 + p * 2] - ax;
			double const sy = lines[i + 4 + p * 2] - ay;
			double const length2 = sx * sx + sy * sy;
			if (length2 <= 0) {
				continue;
			}
			for (int end = 0; end < 2; end++) {
				double const t = std::clamp(((ends[end][0] - ax) * sx + (ends[end][1] - ay) * sy) / length2, 0.0, 1.0);
				double const dx = ax + sx * t - ends[end][0];
				double const dy = ay + sy * t - ends[end][1];
				if (dx * dx + dy * dy <= TURN_DISTANCE * TURN_DISTANCE) {
					near_end[end] = true;
				}
			}
		}
		if (near_end[0] && near_end[1]) {
			return(true);
		}
	}
	return(false);
}


/// <summary>
/// Returns whether a line leads a train from a cell to the one beside it, and whether that step turns by at most 45
/// degrees from the step before, along one line of the cell. A step to or from a cell without lines is always allowed.
/// </summary>
bool Rail_Path_Allows_Step(Cell const * before, Cell const & from, Cell const & to)
{
	if (Cell_Lines(from) == nullptr || Cell_Lines(to) == nullptr) {
		return(true);
	}
	int const step_x = to.X - from.X;
	int const step_y = to.Y - from.Y;
	if (before != nullptr) {
		int const last_x = from.X - before->X;
		int const last_y = from.Y - before->Y;

		// Of two neighbouring steps, those at most 45 degrees apart have a positive product.
		if (std::abs(last_x) <= 1 && std::abs(last_y) <= 1) {
			if (last_x * step_x + last_y * step_y <= 0) {
				return(false);
			}
			if ((last_x != step_x || last_y != step_y) && !Line_Makes_Turn(*Cell_Lines(from), last_x, last_y, step_x, step_y)) {
				return(false);
			}
		}
	}

	double const middle_x = (from.X + to.X + 1) * (CELL_LEPTON_W / 2.0);
	double const middle_y = (from.Y + to.Y + 1) * (CELL_LEPTON_H / 2.0);
	double const step2 = step_x * step_x + step_y * step_y;
	for (int y = std::min(from.Y, to.Y) - 1; y <= std::max(from.Y, to.Y) + 1; y++) {
		for (int x = std::min(from.X, to.X) - 1; x <= std::max(from.X, to.X) + 1; x++) {
			std::vector<int> const * lines = Cell_Lines(Cell((short)x, (short)y));
			if (lines == nullptr) {
				continue;
			}
			for (std::size_t i = 0; i < lines->size(); i += 1 + (*lines)[i] * 2) {
				for (int p = 0; p + 1 < (*lines)[i]; p++) {
					double const ax = x * (double)CELL_LEPTON_W + (*lines)[i + 1 + p * 2];
					double const ay = y * (double)CELL_LEPTON_H + (*lines)[i + 2 + p * 2];
					double const sx = x * (double)CELL_LEPTON_W + (*lines)[i + 3 + p * 2] - ax;
					double const sy = y * (double)CELL_LEPTON_H + (*lines)[i + 4 + p * 2] - ay;
					double const length2 = sx * sx + sy * sy;
					double const along = sx * step_x + sy * step_y;
					if (length2 <= 0 || along * along < STEP_COS2 * length2 * step2) {
						continue;
					}
					double const t = std::clamp(((middle_x - ax) * sx + (middle_y - ay) * sy) / length2, 0.0, 1.0);
					double const dx = ax + sx * t - middle_x;
					double const dy = ay + sy * t - middle_y;
					if (dx * dx + dy * dy <= STEP_DISTANCE * STEP_DISTANCE) {
						return(true);
					}
				}
			}
		}
	}
	return(false);
}


/// <summary>
/// Moves a train's next drive step onto the nearest track line of the cells around it, and turns its facing along
/// that line (the direction closer to the one the drive track gives). Other units, and a step with no line within
/// 3/8 of a cell, are left as they are.
/// </summary>
void Rail_Path_Snap(FootClass const * foot, Coord & coord, Dir256 & dir)
{
	if (foot == nullptr || !foot->TClass->IsTrain) {
		return;
	}
	Cell const center = coord.As_Cell();
	long long best = (long long)SNAP_DISTANCE * SNAP_DISTANCE + 1;
	double best_x = 0;
	double best_y = 0;
	double tangent_x = 0;
	double tangent_y = 0;
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			Cell const at(center.X + dx, center.Y + dy);
			if (!Map.In_Radar(at)) {
				continue;
			}
			CellClass const & cell = Map[at];
			if (cell.Overlay == OVERLAY_NONE) {
				continue;
			}
			TrackLineData const * data = Lines_Of(cell);
			if (data == nullptr || cell.OverlayData >= data->Frames.size()) {
				continue;
			}
			std::vector<int> const & lines = data->Frames[cell.OverlayData];
			double const base_x = (double)at.X * CELL_LEPTON_W;
			double const base_y = (double)at.Y * CELL_LEPTON_H;
			for (std::size_t i = 0; i < lines.size(); i += 1 + lines[i] * 2) {
				int const points = lines[i];
				for (int p = 0; p + 1 < points; p++) {
					double const ax = base_x + lines[i + 1 + p * 2];
					double const ay = base_y + lines[i + 2 + p * 2];
					double const bx = base_x + lines[i + 3 + p * 2];
					double const by = base_y + lines[i + 4 + p * 2];
					double const sx = bx - ax;
					double const sy = by - ay;
					double const length2 = sx * sx + sy * sy;
					if (length2 <= 0) {
						continue;
					}
					double t = ((coord.X - ax) * sx + (coord.Y - ay) * sy) / length2;
					t = t < 0 ? 0 : (t > 1 ? 1 : t);
					double const px = ax + sx * t;
					double const py = ay + sy * t;
					long long const d2 = (long long)((px - coord.X) * (px - coord.X) + (py - coord.Y) * (py - coord.Y));
					if (d2 < best) {
						best = d2;
						best_x = px;
						best_y = py;
						tangent_x = sx;
						tangent_y = sy;
					}
				}
			}
		}
	}
	if (best > (long long)SNAP_DISTANCE * SNAP_DISTANCE) {
		return;
	}
	coord.X = (int)(best_x + 0.5);
	coord.Y = (int)(best_y + 0.5);
	Coord const from(0, 0, 0);
	Coord const to((int)(tangent_x * 16), (int)(tangent_y * 16), 0);
	Dir256 along = Direction(from, to).As_Dir256();
	int const turn = ((int)along - (int)dir) & 0xFF;
	if (turn > 64 && turn < 192) {
		along = (Dir256)(((int)along + 128) & 0xFF);
	}
	dir = along;
}


void Rail_Path_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Rail_Path_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, TrackLineData & data) {
		int frames = (int)data.Frames.size();
		s.Serialize(frames);
		data.Frames.resize(frames);
		for (std::vector<int> & lines : data.Frames) {
			int count = (int)lines.size();
			s.Serialize(count);
			lines.resize(count);
			for (int & value : lines) {
				s.Serialize(value);
			}
		}
		int slopes = (int)data.Slopes.size();
		s.Serialize(slopes);
		data.Slopes.resize(slopes);
		for (std::vector<int> & slope : data.Slopes) {
			int count = (int)slope.size();
			s.Serialize(count);
			slope.resize(count);
			for (int & value : slope) {
				s.Serialize(value);
			}
		}
	});
}


void Rail_Path_Post_Load(void)
{
	Types().Reindex();
}
