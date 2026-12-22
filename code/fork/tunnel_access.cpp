/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"
#include "fork/tunnel_access.h"
#include "fork/fork.h"
#include "fork/rail_portal.h"
#include "fork/sidetable.h"
#include "ccini.h"
#include "cell.h"
#include "foot.h"
#include "unittype.h"
#include "_map.h"
#include <cstring>
#include <set>
#include <utility>
#include <vector>


enum : unsigned char {
	ALLOW_INFANTRY = 1,
	ALLOW_LIGHT = 2,
	ALLOW_VEHICLES = 4,
	ALLOW_TRAINS = 8,
	ALLOW_ALL = ALLOW_INFANTRY | ALLOW_LIGHT | ALLOW_VEHICLES | ALLOW_TRAINS
};

struct TunnelAccessTypeData
{
	bool IsLight = false;
};

// Indexed by tile number; every set of the theater writes its own range on each theater load.
static std::vector<unsigned char> TileAllows;
static bool AnyLimits = false;


static SideTable<TunnelAccessTypeData> & Types(void)
{
	static SideTable<TunnelAccessTypeData> * table = new SideTable<TunnelAccessTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.TunnelAllows= of one tile set of the theater INI for the tiles first_tile onward.
/// </summary>
void Tunnel_Access_Read_Set(CCINIClass const & ini, char const * section, int first_tile, int tile_count)
{
	if (first_tile < 0 || tile_count <= 0) {
		return;
	}
	unsigned char allows = ALLOW_ALL;
	char buffer[128];
	if (ini.Get_String(section, FORK_INI_KEY("TunnelAllows"), "", buffer, sizeof(buffer)) > 0) {
		allows = 0;
		for (char * token = std::strtok(buffer, ", \t"); token != NULL; token = std::strtok(NULL, ", \t")) {
			if (_stricmp(token, "Infantry") == 0) {
				allows |= ALLOW_INFANTRY;
			} else if (_stricmp(token, "Light") == 0) {
				allows |= ALLOW_LIGHT;
			} else if (_stricmp(token, "Vehicles") == 0) {
				allows |= ALLOW_VEHICLES | ALLOW_LIGHT;
			} else if (_stricmp(token, "Trains") == 0) {
				allows |= ALLOW_TRAINS;
			}
		}
	}
	if (TileAllows.size() < (size_t)(first_tile + tile_count)) {
		TileAllows.resize(first_tile + tile_count, ALLOW_ALL);
	}
	std::fill(TileAllows.begin() + first_tile, TileAllows.begin() + first_tile + tile_count, allows);
	if (allows != ALLOW_ALL) {
		AnyLimits = true;
	}
}


/// <summary>
/// Reads Ext.TunnelLight= for a vehicle type. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Tunnel_Access_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("TunnelLight"))) {
		return;
	}
	Types().Fetch(type).IsLight = ini.Get_Bool(name, FORK_INI_KEY("TunnelLight"), false);
}


/// <summary>
/// May this object pass through the tunnel whose mouth is this cell? True for a null object and for a cell whose
/// tile set has no Ext.TunnelAllows=.
/// </summary>
bool Tunnel_Access_Allows(CellClass const & cell, FootClass const * foot)
{
	if (foot == NULL || cell.ITType < 0 || (size_t)cell.ITType >= TileAllows.size()) {
		return(true);
	}
	unsigned char allows = TileAllows[cell.ITType];
	if (allows == ALLOW_ALL) {
		return(true);
	}
	if (foot->RTTI == RTTI_INFANTRY) {
		return((allows & ALLOW_INFANTRY) != 0);
	}
	if (foot->TClass->IsTrain) {
		return((allows & ALLOW_TRAINS) != 0 || Rail_Portal_Opens(cell, foot));
	}
	if (allows & ALLOW_VEHICLES) {
		return(true);
	}
	TunnelAccessTypeData const * data = Types().Find(foot->TClass);
	return((allows & ALLOW_LIGHT) != 0 && data != NULL && data->IsLight);
}


/// <summary>
/// Passes to ban() every subzone link, at every subzone level, that only tunnels closed to this object make.
/// A link that a bridge or an open tunnel also makes is left alone.
/// </summary>
void Tunnel_Access_Ban_Closed_Links(FootClass const * foot, std::function<void(int, int, int)> const & ban)
{
	if (!AnyLimits || foot == NULL) {
		return;
	}
	for (int level = 0; level < SUBZONE_COUNT; level++) {
		std::set<std::pair<int, int>> open;
		std::set<std::pair<int, int>> closed;
		for (int i = 0; i < Map.ZoneConnections.Count(); i++) {
			ZoneConnectionClass const & connection = Map.ZoneConnections[i];
			if (!connection.IsPassable) {
				continue;
			}
			int a = Map.CellSubzones[Map.Get_Cell_Subzone_Index(connection.From)].SubzoneID[level];
			int b = Map.CellSubzones[Map.Get_Cell_Subzone_Index(connection.To)].SubzoneID[level];
			std::pair<int, int> link(std::min(a, b), std::max(a, b));
			bool is_closed = connection.Type == 1 && (!Tunnel_Access_Allows(Map[connection.From], foot) || !Tunnel_Access_Allows(Map[connection.To], foot));
			(is_closed ? closed : open).insert(link);
		}
		for (std::pair<int, int> const & link : closed) {
			if (!open.contains(link)) {
				ban(link.first, link.second, level);
			}
		}
	}
}


void Tunnel_Access_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Tunnel_Access_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, TunnelAccessTypeData & data) {
		s.Serialize(data.IsLight);
	});
}


void Tunnel_Access_Post_Load(void)
{
	Types().Reindex();
}
