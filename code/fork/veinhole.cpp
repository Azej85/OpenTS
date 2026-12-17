/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/veinhole.h"

#include "_map.h"
#include "_rules.h"
#include "_theater.h"
#include "ccfile.h"
#include "ccini.h"
#include "data.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "inline.h"
#include "mixfile.h"
#include "overtype.h"
#include "rules.h"
#include "savestream.h"
#include "techno.h"
#include "techtype.h"
#include "terrtype.h"
#include "vein.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>


static constexpr int LEVEL_COUNT = 3;


struct VeinholeLevelRules
{
	// The type is looked up by name, because loading a saved game replaces the type objects.
	std::string TypeName;
	TerrainTypeClass const * Type = nullptr;
	std::string Image;
	void const * Shape = nullptr;

	// Vein cells the monster may own; 0 keeps the original MaxVeinholeGrowth limit.
	int MaxGrowth = 0;

	// Damage per strike of its veins; -1 keeps the original VeinDamage.
	int VeinDamage = -1;
};


struct VeinholeGeneral
{
	VeinholeLevelRules Levels[LEVEL_COUNT];

	// Veins hurt only vehicles with heavy armor when set.
	bool VeinsHurtOnlyHeavy = false;
};

static VeinholeGeneral General;


struct VeinholeData
{
	int Level = 1;
};


static SideTable<VeinholeData> & Monsters(void)
{
	static SideTable<VeinholeData> * table = new SideTable<VeinholeData>;
	return(*table);
}


static std::vector<std::string> Split_List(std::string const & text)
{
	std::vector<std::string> items;
	std::size_t start = 0;
	while (start <= text.size()) {
		std::size_t end = text.find(',', start);
		if (end == std::string::npos) {
			end = text.size();
		}
		std::string item = text.substr(start, end - start);
		item.erase(0, item.find_first_not_of(" \t"));
		item.erase(item.find_last_not_of(" \t") + 1);
		items.push_back(item);
		start = end + 1;
	}
	return(items);
}


static VeinholeLevelRules const & Rules_For(int level)
{
	return(General.Levels[std::clamp(level, 1, LEVEL_COUNT) - 1]);
}


/// <summary>
/// Reads the Ext.Veinhole keys of [General]. A key the INI omits keeps the value an earlier INI gave.
/// </summary>
void Veinhole_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		General = VeinholeGeneral{};
	}

	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeTypes"))) {
		std::vector<std::string> const names = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeTypes")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)names.size(); i++) {
			General.Levels[i].TypeName = names[i];
			General.Levels[i].Type = names[i].empty() ? nullptr : TerrainTypeClass::Find_Or_Make(names[i].c_str());
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeImages"))) {
		std::vector<std::string> const names = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeImages")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)names.size(); i++) {
			General.Levels[i].Image = names[i];
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeMaxGrowth"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeMaxGrowth")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].MaxGrowth = std::max(0, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeVeinDamage"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeVeinDamage")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].VeinDamage = values[i].empty() ? -1 : std::max(0, atoi(values[i].c_str()));
		}
	}
	General.VeinsHurtOnlyHeavy = ini.Get_Bool("General", FORK_INI_KEY("VeinsHurtOnlyHeavy"), General.VeinsHurtOnlyHeavy);
}


// Artwork may be a loose file or packed in a mix file; a loaded file stays cached for the rest of the session.
static void const * Load_Shape(char const * name)
{
	static std::unordered_map<std::string, void const *> cache;
	auto const found = cache.find(name);
	if (found != cache.end()) {
		return(found->second);
	}
	void const * shape = MixFileClass::Retrieve(name);
	if (shape == nullptr) {
		CCFileClass file(name);
		if (file.Is_Available()) {
			shape = Load_Alloc_Data(file);
		}
	}
	cache[name] = shape;
	return(shape);
}


/// <summary>
/// Loads the artwork of every level for the theater; a level whose file is missing draws the original veinhole.
/// </summary>
void Veinhole_Init_Theater(TheaterType theater)
{
	for (VeinholeLevelRules & level : General.Levels) {
		level.Shape = nullptr;
		if (!level.Image.empty()) {
			char buffer[64];
			std::snprintf(buffer, sizeof(buffer), "%s.%s", level.Image.c_str(), TheaterClass::As_Reference(theater).Suffix.c_str());
			level.Shape = Load_Shape(buffer);
		}
	}
}


static void Place_Monster(Cell const & cell)
{
	CellClass * cellptr = &Map[cell];
	for (int face = 0; face < FACING_COUNT; face++) {
		CellClass * adjacent = &cellptr->Adjacent_Cell(FacingType(face));
		adjacent->Overlay = OVERLAY_VEINHOLE_DUMMY;
		adjacent->OverlayData = 0;
	}
	cellptr->Overlay = OVERLAY_VEINHOLE;
	cellptr->OverlayData = 0;
	new VeinholeMonsterClass(cell);
}


/// <summary>
/// Reads [Ext.Veinholes] of a map: sets the level of the monster at each listed cell, placing a monster first
/// where none sits. Call it after the overlays are placed and before the vein growth system starts.
/// </summary>
void Veinhole_Read_Scenario(CCINIClass const & ini)
{
	static char const * const SECTION = "Ext.Veinholes";
	int const count = ini.Entry_Count(SECTION);
	for (int index = 0; index < count; index++) {
		std::vector<std::string> const values = Split_List(ini.Get_String(SECTION, ini.Get_Entry(SECTION, index)));
		if (values.size() < 2) {
			continue;
		}
		Cell const cell((short)atoi(values[0].c_str()), (short)atoi(values[1].c_str()));
		if (!Map.In_Radar(cell)) {
			continue;
		}
		VeinholeMonsterClass * monster = VeinholeMonsterClass::Get_Monster_At(cell);
		if (monster == nullptr) {
			Place_Monster(cell);
			monster = VeinholeMonsterClass::Get_Monster_At(cell);
		}
		if (monster != nullptr) {
			Veinhole_Set_Level(monster, values.size() > 2 ? atoi(values[2].c_str()) : 1);
			monster->Strength = Veinhole_Type(monster)->MaxStrength;
		}
	}
}


int Veinhole_Level(VeinholeMonsterClass const * monster)
{
	VeinholeData const * data = Monsters().Find(monster);
	return(data != nullptr ? data->Level : 1);
}


void Veinhole_Set_Level(VeinholeMonsterClass * monster, int level)
{
	level = std::clamp(level, 1, LEVEL_COUNT);
	int const old_max = Veinhole_Type(monster)->MaxStrength;
	Monsters().Fetch(monster).Level = level;
	int const new_max = Veinhole_Type(monster)->MaxStrength;
	if (old_max > 0 && new_max != old_max && monster->Strength > 0) {
		monster->Strength = std::max(1, (int)((long long)monster->Strength * new_max / old_max));
	}
}


ObjectTypeClass const * Veinhole_Type(VeinholeMonsterClass const * monster)
{
	TerrainTypeClass const * type = Rules_For(Veinhole_Level(monster)).Type;
	return(type != nullptr ? type : Rule->VeinholeTypeClass);
}


void const * Veinhole_Shape(VeinholeMonsterClass const * monster, void const * original)
{
	void const * shape = Rules_For(Veinhole_Level(monster)).Shape;
	return(shape != nullptr ? shape : original);
}


bool Veinhole_May_Grow(VeinholeMonsterClass const * monster)
{
	int const limit = Rules_For(Veinhole_Level(monster)).MaxGrowth;
	if (limit <= 0) {
		return(monster->GrowthCount <= Rule->MaxVeinholeGrowth - 40 && monster->VeinCount <= Rule->MaxVeinholeGrowth - 100);
	}
	return(monster->VeinCount < limit);
}


int Veinhole_Queue_Limit(VeinholeMonsterClass const * monster)
{
	int const limit = Rules_For(Veinhole_Level(monster)).MaxGrowth;
	// The queue also holds cells that never mature, so it needs room beyond the vein limit itself.
	return(limit <= 0 ? Rule->MaxVeinholeGrowth : std::min(limit * 2, Rule->MaxVeinholeGrowth));
}


int Veinhole_Vein_Damage(Cell const & cell, TechnoClass const * victim, int original)
{
	if (General.VeinsHurtOnlyHeavy && victim != nullptr) {
		if (victim->RTTI != RTTI_UNIT || victim->TClass->Armor != ARMOR_STEEL) {
			return(0);
		}
	}
	VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	int const damage = Rules_For(owner != nullptr ? Veinhole_Level(owner) : 1).VeinDamage;
	return(damage >= 0 ? damage : original);
}


void Veinhole_Object_Destroyed(AbstractClass const * object)
{
	Monsters().Remove(object);
}


void Veinhole_Serialize(SaveStreamClass & stream)
{
	Monsters().Serialize(stream, [](SaveStreamClass & s, VeinholeData & data) {
		s.Serialize(data.Level);
	});
}


void Veinhole_Post_Load(void)
{
	Monsters().Reindex();
	for (VeinholeLevelRules & level : General.Levels) {
		TerrainType const type = level.TypeName.empty() ? TERRAIN_NONE : TerrainTypeClass::From_Name(level.TypeName.c_str());
		level.Type = type != TERRAIN_NONE ? TerrainTypes[type] : nullptr;
	}
}
