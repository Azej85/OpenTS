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
#include "fork/sidetable.h"
#include "inline.h"
#include "overtype.h"
#include "techtype.h"

#include <cstdlib>
#include <cstring>
#include <vector>


// Farther than this from every line, a step keeps the engine's position (a track drawn without lines).
static constexpr int SNAP_DISTANCE = CELL_LEPTON_W * 3 / 8;


struct TrackLineData
{
	// Per frame: for each line its point count, then x, y of each point.
	std::vector<std::vector<int>> Frames;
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
		}
		return;
	}
	TrackLineData & data = Types().Fetch(type);
	data.Frames.clear();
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
	}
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
			TrackLineData const * data = Types().Find(OverlayTypes[cell.Overlay]);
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
	});
}


void Rail_Path_Post_Load(void)
{
	Types().Reindex();
}
