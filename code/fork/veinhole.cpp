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
#include "astar.h"
#include "ccini.h"
#include "_surface.h"
#include "data.h"
#include "detmath.h"
#include "dsurface.h"
#include "building.h"
#include "builtype.h"
#include "infantry.h"
#include "infatype.h"
#include "particle.h"
#include "partsys.h"
#include "ptype.h"
#include "_tactica.h"
#include "tactical.h"
#include "dbgprint.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "inline.h"
#include "mixfile.h"
#include "msglist.h"
#include "overlay.h"
#include "overtype.h"
#include "revent.h"
#include "scenario.h"
#include "session.h"
#include "tiberium.h"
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

	// Whether the monster eats Tiberium near its veins.
	bool EatsTiberium = false;

	// Credits worth of Tiberium eaten and minutes spent at this level before it rises to the next; 0 food never rises.
	int PromoteFood = 0;
	int PromoteMinutes = 0;
};


struct VeinholeGeneral
{
	VeinholeLevelRules Levels[LEVEL_COUNT];

	// Veins hurt only vehicles with heavy armor when set.
	bool VeinsHurtOnlyHeavy = false;

	// Frames between two bites of Tiberium.
	int FeedRate = 45;

	// Frames between two self repairs of one percent of full strength; 0 turns self repair off.
	int HealRate = 90;

	// Percent of a victim's full strength that the owner of the veins that killed it regains.
	int KillHeal = 25;

	// Tentacles of the last level: reach in cells from the center, frames between two grabs, and how many
	// soldiers one monster holds at once.
	int TentacleRange = 3;
	int TentacleRate = 30;
	int TentacleCount = 3;

	// Gas clouds released over the patch when a monster of the last level dies.
	int DeathGas = 24;

	// Veins of the second level and up entwine a building once they cover this percent of its foundation;
	// after the entwine time in seconds the building stops working.
	int EntwineShare = 25;
	int EntwineTime = 45;
};

static VeinholeGeneral General;


// A soldier caught by a tentacle: it is wrapped, laid down, dragged to the mouth and swallowed.
struct VeinholeGrab
{
	InfantryClass * Victim = nullptr;
	int Start = 0;

	// Where the soldier stood when it was wrapped, in leptons.
	int FeetX = 0;
	int FeetY = 0;
	int FeetZ = 0;

	// Whether the wrapped soldier was taken off the map.
	bool Hidden = false;
};

static int const MAX_GRABS = 3;

// Frames of a grab: the tentacle reaches, wraps, lays the cocoon down, drags it and swallows it.
static int const GRAB_REACH = 10;
static int const GRAB_WRAP = 30;
static int const GRAB_LAY = 40;
static int const GRAB_DRAG = 80;
static int const GRAB_END = 92;

struct VeinholeData
{
	int Level = 1;

	VeinholeGrab Grabs[MAX_GRABS];
	int NextGrab = 0;

	// Credits worth of Tiberium eaten since the monster reached its level, and the frame it did.
	int Food = 0;
	int LevelFrame = 0;

	int NextFeed = 0;
	int NextHeal = 0;

	// Whether the Tiberium next to the veins the monster had at the start of the game was looked for.
	bool Scanned = false;

	// Cells with Tiberium within reach of the monster's veins, in the order they were found.
	std::vector<int> FeedCells;
};


// How far veins have entwined a building, in frames; the building stops working at the full entwine time.
struct EntwineData
{
	int Progress = 0;
};


static SideTable<EntwineData> & Entwined(void)
{
	static SideTable<EntwineData> table;
	return(table);
}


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
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEatsTiberium"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeEatsTiberium")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].EatsTiberium = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePromoteFood"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePromoteFood")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PromoteFood = std::max(0, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePromoteMinutes"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePromoteMinutes")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PromoteMinutes = std::max(0, atoi(values[i].c_str()));
		}
	}
	General.FeedRate = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeFeedRate"), General.FeedRate));
	General.HealRate = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeHealRate"), General.HealRate));
	General.KillHeal = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeKillHeal"), General.KillHeal), 0, 100);
	General.TentacleRange = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacleRange"), General.TentacleRange), 0, 10);
	General.TentacleRate = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacleRate"), General.TentacleRate));
	General.TentacleCount = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacles"), General.TentacleCount), 0, MAX_GRABS);
	General.DeathGas = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeDeathGas"), General.DeathGas), 0, 200);
	General.EntwineShare = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeEntwineShare"), General.EntwineShare), 1, 100);
	General.EntwineTime = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeEntwineTime"), General.EntwineTime));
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
	VeinholeData & data = Monsters().Fetch(monster);
	data.Level = level;
	data.Food = 0;
	data.LevelFrame = Frame;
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


static int Pack(Cell const & cell)
{
	return((int)(unsigned short)cell.X | ((int)(unsigned short)cell.Y << 16));
}


static Cell Unpack(int packed)
{
	return(Cell((short)(packed & 0xFFFF), (short)((unsigned)packed >> 16)));
}


static void Note_Tiberium_Near(VeinholeData & data, Cell const & center)
{
	for (int y = -2; y <= 2; y++) {
		for (int x = -2; x <= 2; x++) {
			Cell const cell = center + Cell(x, y);
			if (!Map.In_Radar(cell) || Map[cell].Tiberium_Value() <= 0) {
				continue;
			}
			int const packed = Pack(cell);
			if (std::find(data.FeedCells.begin(), data.FeedCells.end(), packed) == data.FeedCells.end()) {
				data.FeedCells.push_back(packed);
			}
		}
	}
}


void Veinhole_Vein_Matured(VeinholeMonsterClass * monster, Cell const & cell)
{
	if (Rules_For(Veinhole_Level(monster)).EatsTiberium) {
		Note_Tiberium_Near(Monsters().Fetch(monster), cell);
	}
}


static void Scan_Start_Veins(VeinholeMonsterClass * monster, VeinholeData & data)
{
	data.Scanned = true;
	if (monster->GrowthState == nullptr) {
		return;
	}
	Map.Reset_Iterator();
	for (CellClass * cellptr = Map.Iterate(); cellptr != nullptr; cellptr = Map.Iterate()) {
		int const index = Map_Cell_Index(cellptr->CellID);
		if (index >= 0 && index < Map_Cell_Count() && monster->GrowthState[index] &&
			cellptr->Overlay == OVERLAY_VEINS && cellptr->OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
			Note_Tiberium_Near(data, cellptr->CellID);
		}
	}
}


// Eats one bail from the first cell on the list that still has Tiberium; a cell eaten bare opens to the veins.
static void Feed(VeinholeMonsterClass * monster, VeinholeData & data)
{
	while (!data.FeedCells.empty()) {
		Cell const cell = Unpack(data.FeedCells.front());
		CellClass & cellptr = Map[cell];
		TiberiumType const type = cellptr.Tiberium_Type_Here();
		if (type == TIBERIUM_NONE) {
			data.FeedCells.erase(data.FeedCells.begin());
			continue;
		}
		data.Food += Tiberiums[type]->CreditValue;
		cellptr.Reduce_Tiberium(1);
		if (cellptr.Tiberium_Type_Here() == TIBERIUM_NONE) {
			data.FeedCells.erase(data.FeedCells.begin());
			monster->Queue_Growth_At(cell);
			for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
				monster->Queue_Growth_At(::Adjacent_Cell(cell, (FacingType)facing));
			}
		}
		return;
	}
}


static void Promote(VeinholeMonsterClass * monster, VeinholeData & data)
{
	VeinholeLevelRules const & rules = Rules_For(data.Level);
	if (data.Level >= LEVEL_COUNT || rules.PromoteFood <= 0 || data.Food < rules.PromoteFood) {
		return;
	}
	if (Frame - data.LevelFrame < rules.PromoteMinutes * TICKS_PER_MINUTE) {
		return;
	}
	Veinhole_Set_Level(monster, data.Level + 1);
	DebugString("VEINHOLE %d,%d rose to level %d\n", monster->CellID.X, monster->CellID.Y, Veinhole_Level(monster));
	Session.Messages.Add_Message(NULL, 0, "Veinhole growth detected.", PlayerPtr != NULL ? PlayerPtr->Scheme : 0,
		TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), 1200);
	Submit_Radar_Event(RADAREVENT_ENEMY_SENSED, monster->CellID);
}


static ParticleTypeClass * Gas_Type(void)
{
	ParticleType const type = ParticleTypeClass::From_Name("GasCloudM1");
	return(type != PARTICLE_NONE ? ParticleTypes[type] : nullptr);
}


static void Spawn_Gas(Coord const & coord, int drift)
{
	ParticleTypeClass * type = Gas_Type();
	if (type == nullptr || GasSystem == nullptr) {
		return;
	}
	ParticleClass * particle = GasSystem->Spawn_Particle(type, coord);
	if (particle == nullptr) {
		return;
	}
	double const angle = (Scen->RandomNumber() % 360) * DEG_TO_RAD(1);
	particle->GasDrift.Z = 4;
	particle->GasDrift.X = DetMath::cos(angle) * drift;
	particle->GasDrift.Y = DetMath::sin(angle) * drift;
}


static bool Is_Ground_Target(TechnoClass const * techno)
{
	return(techno != nullptr && !techno->IsInLimbo && techno->Strength > 0 && techno->HeightAGL < 64
		&& (techno->RTTI == RTTI_UNIT || techno->RTTI == RTTI_INFANTRY));
}


// Calls the action for every ground unit and soldier standing on veins within two cells of the monster's center.
template<typename Action>
static void For_Each_On_Zone_Veins(VeinholeMonsterClass const * monster, Action action)
{
	for (int y = -2; y <= 2; y++) {
		for (int x = -2; x <= 2; x++) {
			Cell const cell = monster->CellID + Cell(x, y);
			if (!Map.In_Radar(cell) || Map[cell].Overlay != OVERLAY_VEINS) {
				continue;
			}
			for (ObjectClass * object = Map[cell].Cell_Occupier(); object != nullptr; object = object->Next) {
				if (object->Is_Techno() && Is_Ground_Target((TechnoClass const *)object)) {
					action((TechnoClass *)object);
				}
			}
		}
	}
}


bool Veinhole_Puff_Gas(VeinholeMonsterClass * monster)
{
	int const level = Veinhole_Level(monster);
	if (level >= 3) {
		return(true);
	}
	if (level == 2) {
		For_Each_On_Zone_Veins(monster, [](TechnoClass * techno) {
			Coord coord = techno->PositionCoord;
			coord.Z = Map.Get_Height_GL(coord) + 40;
			Spawn_Gas(coord, 2);
		});
		return(true);
	}
	return(false);
}


void Veinhole_Death_Gas(VeinholeMonsterClass * monster)
{
	if (Veinhole_Level(monster) < 3) {
		return;
	}
	for (int index = 0; index < General.DeathGas; index++) {
		Cell const cell = monster->CellID + Cell(Scen->RandomNumber() % 5 - 2, Scen->RandomNumber() % 5 - 2);
		if (!Map.In_Radar(cell)) {
			continue;
		}
		Coord coord(cell, 0);
		coord.X += Scen->RandomNumber() % 128 - 64;
		coord.Y += Scen->RandomNumber() % 128 - 64;
		coord.Z = Map.Get_Height_GL(coord) + 60;
		Spawn_Gas(coord, 3);
	}
}


static bool Is_Grabbed(InfantryClass const * soldier)
{
	bool grabbed = false;
	Monsters().For_Each([soldier, &grabbed](AbstractClass *, VeinholeData & data) {
		for (VeinholeGrab const & grab : data.Grabs) {
			grabbed = grabbed || grab.Victim == soldier;
		}
	});
	return(grabbed);
}


static bool Can_Grab(VeinholeMonsterClass const * monster, InfantryClass const * soldier)
{
	if (!Is_Ground_Target(soldier) || soldier->Class->IsTiberiumHeal) {
		return(false);
	}
	Cell const cell = soldier->Get_Cell();
	int const reach = General.TentacleRange;
	return(abs(cell.X - monster->CellID.X) <= reach && abs(cell.Y - monster->CellID.Y) <= reach && !Is_Grabbed(soldier));
}


static void Start_Grab(VeinholeMonsterClass * monster)
{
	VeinholeData & data = Monsters().Fetch(monster);
	if (Frame < data.NextGrab) {
		return;
	}
	VeinholeGrab * free_grab = nullptr;
	int busy = 0;
	for (VeinholeGrab & grab : data.Grabs) {
		if (grab.Victim != nullptr) {
			busy++;
		} else if (free_grab == nullptr) {
			free_grab = &grab;
		}
	}
	if (free_grab == nullptr || busy >= General.TentacleCount) {
		return;
	}
	InfantryClass * best = nullptr;
	int best_distance = 0;
	for (int index = 0; index < Infantry.Count(); index++) {
		InfantryClass * soldier = Infantry[index];
		if (!Can_Grab(monster, soldier)) {
			continue;
		}
		int const distance = monster->Distance(soldier);
		if (best == nullptr || distance < best_distance) {
			best = soldier;
			best_distance = distance;
		}
	}
	if (best == nullptr) {
		return;
	}
	// Stunning detaches the soldier from every holder, so it happens before the grab records it.
	best->Stun();
	free_grab = &Monsters().Fetch(monster).Grabs[free_grab - data.Grabs];
	*free_grab = VeinholeGrab();
	free_grab->Victim = best;
	free_grab->Start = Frame;
	free_grab->FeetX = best->PositionCoord.X;
	free_grab->FeetY = best->PositionCoord.Y;
	free_grab->FeetZ = best->PositionCoord.Z;
	Monsters().Fetch(monster).NextGrab = Frame + General.TentacleRate;
	DebugString("VEINHOLE %d,%d grabs %s\n", monster->CellID.X, monster->CellID.Y, (char const *)best->Class->IniName);
}


// Lets a soldier go when its monster dies; a wrapped soldier comes back at the place it was taken from.
static void Release(VeinholeGrab & grab)
{
	InfantryClass * soldier = grab.Victim;
	Coord const feet(grab.FeetX, grab.FeetY, grab.FeetZ);
	grab = VeinholeGrab();
	if (soldier == nullptr || !soldier->IsInLimbo) {
		return;
	}
	ScenarioInit++;
	bool const placed = soldier->Unlimbo(feet, DIR_S);
	ScenarioInit--;
	if (!placed) {
		delete soldier;
	}
}


static void Run_Grabs(VeinholeMonsterClass * monster)
{
	for (int index = 0; index < MAX_GRABS; index++) {
		VeinholeGrab & grab = Monsters().Fetch(monster).Grabs[index];
		InfantryClass * soldier = grab.Victim;
		if (soldier == nullptr) {
			continue;
		}
		int const age = Frame - grab.Start;
		if (!grab.Hidden) {
			if (soldier->IsInLimbo || soldier->Strength <= 0) {
				grab = VeinholeGrab();
				continue;
			}
			soldier->Assign_Target(nullptr);
			soldier->Assign_Destination(nullptr);
			soldier->Stop_Driver();
			if (age >= GRAB_WRAP) {
				grab.FeetX = soldier->PositionCoord.X;
				grab.FeetY = soldier->PositionCoord.Y;
				grab.FeetZ = soldier->PositionCoord.Z;
				grab.Hidden = true;
				soldier->Remove_From_Team();
				soldier->Limbo();
			}
		}
		if (age >= GRAB_DRAG - 6) {
			monster->LogicTimer = TICKS_PER_SECOND * 2;
		}
		if (age >= GRAB_END) {
			int const strength = soldier->Class->MaxStrength;
			grab = VeinholeGrab();
			delete soldier;
			int const full = Veinhole_Type(monster)->MaxStrength;
			monster->Strength = std::min(full, monster->Strength + strength * General.KillHeal / 100);
		}
	}
}


void Veinhole_AI(VeinholeMonsterClass * monster)
{
	if (Veinhole_Level(monster) >= 3) {
		Start_Grab(monster);
	} else if (Veinhole_Level(monster) == 2) {
		bool intruder = false;
		For_Each_On_Zone_Veins(monster, [&intruder](TechnoClass *) {
			intruder = true;
		});
		if (intruder) {
			monster->LogicTimer = TICKS_PER_SECOND * 2;
		}
	}
	Run_Grabs(monster);

	VeinholeData & data = Monsters().Fetch(monster);
	VeinholeLevelRules const & rules = Rules_For(data.Level);

	if (rules.EatsTiberium) {
		if (!data.Scanned) {
			Scan_Start_Veins(monster, data);
		}
		if (Frame >= data.NextFeed) {
			data.NextFeed = Frame + General.FeedRate;
			Feed(monster, data);
		}
	}
	Promote(monster, data);

	int const full = Veinhole_Type(monster)->MaxStrength;
	if (General.HealRate > 0 && monster->Strength > 0 && monster->Strength < full && Frame >= data.NextHeal) {
		data.NextHeal = Frame + General.HealRate;
		monster->Strength = std::min(full, monster->Strength + std::max(1, full / 100));
	}
}


void Veinhole_Killed_On_Veins(Cell const & cell, int victim_strength)
{
	VeinholeMonsterClass * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	if (owner == nullptr || owner->IsDead || owner->Strength <= 0) {
		return;
	}
	int const full = Veinhole_Type(owner)->MaxStrength;
	owner->Strength = std::min(full, owner->Strength + victim_strength * General.KillHeal / 100);
}


static int const ENTWINE_STEP = 15;


static int Entwine_Full(void)
{
	return(General.EntwineTime * TICKS_PER_SECOND);
}


static bool Is_Entwining_Vein(Cell const & cell)
{
	CellClass const & cellptr = Map[cell];
	if (cellptr.Overlay != OVERLAY_VEINS || cellptr.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN) {
		return(false);
	}
	VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	return(owner != nullptr && !owner->IsDead && Veinhole_Level(owner) >= 2);
}


void Veinhole_Update_Buildings(void)
{
	if (Frame % ENTWINE_STEP != 0) {
		return;
	}
	int const full = Entwine_Full();
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (building->IsInLimbo || building->Strength <= 0 || building->Class->IsWall || building->Class->IsInvisibleInGame) {
			continue;
		}
		int total = 0;
		int covered = 0;
		Cell const origin = building->Get_Cell();
		for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
			total++;
			covered += Is_Entwining_Vein(origin + *list);
		}
		bool const growing = total > 0 && covered * 100 >= total * General.EntwineShare;
		EntwineData * data = Entwined().Find(building);
		if (!growing && data == nullptr) {
			continue;
		}
		EntwineData & entwine = Entwined().Fetch(building);
		int const before = entwine.Progress;
		entwine.Progress = std::clamp(entwine.Progress + (growing ? ENTWINE_STEP : -2 * ENTWINE_STEP), 0, full);
		if (entwine.Progress >= full) {
			if (before < full) {
				building->Power_Off();
				DebugString("VEINHOLE building %s entwined\n", (char const *)building->Class->IniName);
			}
			// The stun is renewed while the veins stay; once they are cut it runs out and the building powers on.
			building->StunDuration = std::max(building->StunDuration, ENTWINE_STEP + 5);
		}
		if (entwine.Progress == 0) {
			Entwined().Remove(building);
		}
	}
}


int Veinhole_Entwine_Percent(BuildingClass const * building)
{
	EntwineData const * data = Entwined().Find(building);
	return(data == nullptr ? 0 : data->Progress * 100 / Entwine_Full());
}


int Veinhole_Building_Light(BuildingClass const * building)
{
	return(-Veinhole_Entwine_Percent(building) * 4);
}


void Veinhole_Object_Destroyed(AbstractClass const * object)
{
	Entwined().Remove(object);
	Monsters().For_Each([object](AbstractClass *, VeinholeData & data) {
		for (VeinholeGrab & grab : data.Grabs) {
			if (grab.Victim == object) {
				grab = VeinholeGrab();
			}
		}
	});
	VeinholeData * data = Monsters().Find(object);
	if (data != nullptr) {
		for (VeinholeGrab & grab : data->Grabs) {
			Release(grab);
		}
	}
	Monsters().Remove(object);
}


void Veinhole_Monster_Died(VeinholeMonsterClass * monster)
{
	VeinholeData * data = Monsters().Find(monster);
	if (data != nullptr) {
		for (VeinholeGrab & grab : data->Grabs) {
			Release(grab);
		}
	}
	Veinhole_Death_Gas(monster);
}


int Veinhole_Grab_Count(VeinholeMonsterClass const * monster)
{
	VeinholeData const * data = Monsters().Find(monster);
	int count = 0;
	for (int index = 0; data != nullptr && index < MAX_GRABS; index++) {
		count += data->Grabs[index].Victim != nullptr;
	}
	return(count);
}


void Veinhole_Detach_All(AbstractClass const * target, bool)
{
	Monsters().For_Each([target](AbstractClass *, VeinholeData & data) {
		for (VeinholeGrab & grab : data.Grabs) {
			// A wrapped soldier is held in limbo, so it is dropped only when it is deleted.
			if (grab.Victim == target && !grab.Hidden) {
				grab = VeinholeGrab();
			}
		}
	});
}


//---------------------------------------------------------------------------------------------
// Drawing of tentacles and cocoons, over everything else on the tactical view.

static int Tentacle_Color(int shade)
{
	static RGBClass const colors[5] = {RGBClass(230, 149, 48), RGBClass(165, 56, 0), RGBClass(137, 24, 0), RGBClass(125, 0, 0), RGBClass(52, 4, 0)};
	return(DSurface::Build_Hicolor_Pixel(colors[std::clamp(shade, 0, 4)]));
}


static double Smooth(double t)
{
	t = std::clamp(t, 0.0, 1.0);
	return(t * t * (3 - 2 * t));
}


static void Plot(Rect const & cliprect, int x, int y, int color)
{
	LogicalSurface->Draw_Line(cliprect, Point2D(x, y), Point2D(x, y), color);
}


// Draws a tentacle as a thick arched curve from the root to the tip.
static void Draw_Tentacle(Rect const & cliprect, double rx, double ry, double tx, double ty)
{
	double const cx = (rx + tx) / 2;
	double const cy = (ry + ty) / 2 - 10;
	int const steps = 16;
	double px = rx;
	double py = ry;
	for (int step = 1; step <= steps; step++) {
		double const t = double(step) / steps;
		double const x = (1 - t) * (1 - t) * rx + 2 * (1 - t) * t * cx + t * t * tx;
		double const y = (1 - t) * (1 - t) * ry + 2 * (1 - t) * t * cy + t * t * ty;
		int const width = step < steps - 3 ? 2 : 1;
		for (int offset = -width - 1; offset <= width; offset++) {
			int const shade = offset == -width - 1 || offset == width ? 4 : offset < 0 ? 1 : 2;
			LogicalSurface->Draw_Line(cliprect, Point2D(int(px), int(py) + offset), Point2D(int(x), int(y) + offset), Tentacle_Color(shade));
		}
		px = x;
		py = y;
	}
}


// Draws a cocoon as a coiled capsule standing on its base and tilted by the angle toward the ground direction.
static void Draw_Cocoon(Rect const & cliprect, double bx, double by, double length, double radius, double tilt, double gx, double gy, int phase)
{
	if (length < 1) {
		return;
	}
	double const ax = std::sin(tilt) * gx;
	double const ay = -std::cos(tilt) + std::sin(tilt) * gy;
	double const alen = std::max(0.01, std::hypot(ax, ay));
	double const nx = ax / alen;
	double const ny = ay / alen;
	double const L = length * alen;
	int const reach = int(L + radius + 3);
	for (int y = int(by) - reach; y <= int(by) + reach; y++) {
		for (int x = int(bx) - reach; x <= int(bx) + reach; x++) {
			double const rx = x + 0.5 - bx;
			double const ry = y + 0.5 - by;
			double const along = rx * nx + ry * ny;
			double const across = (rx * -ny + ry * nx) / radius;
			if (along < -radius * 0.5 || along > L) {
				continue;
			}
			double const cap0 = std::min(radius * 0.6, L / 2);
			double const cap1 = std::min(radius * 0.9, L / 2);
			double profile = 1.0;
			if (along < cap0) {
				double const q = (cap0 - along) / (cap0 + radius * 0.5);
				profile = std::sqrt(std::max(0.0, 1 - q * q));
			} else if (along > L - cap1) {
				double const q = (along - (L - cap1)) / std::max(0.01, cap1);
				profile = std::sqrt(std::max(0.0, 1 - q * q));
			}
			double const coil = (along + across * radius * 0.8 + phase) / 3.2;
			profile *= 0.9 + 0.1 * std::fabs(std::sin(3.14159265 * coil));
			if (std::fabs(across) > profile) {
				continue;
			}
			int shade;
			if (std::fabs(across) > profile - 0.2) {
				shade = 4;
			} else {
				shade = across < -0.35 ? 0 : across < 0.25 ? 1 : 2;
				double const gap = coil - std::floor(coil);
				if (gap < 0.22) {
					shade = std::min(4, shade + 2);
				} else if (gap < 0.4) {
					shade = std::min(3, shade + 1);
				}
			}
			Plot(cliprect, x, y, Tentacle_Color(shade));
		}
	}
}


static unsigned Hash(unsigned value)
{
	value ^= value >> 16;
	value *= 0x7feb352d;
	value ^= value >> 15;
	value *= 0x846ca68b;
	value ^= value >> 16;
	return(value);
}


static int Vein_Color(int shade)
{
	static RGBClass const colors[3] = {RGBClass(255, 190, 70), RGBClass(214, 104, 20), RGBClass(60, 12, 2)};
	return(DSurface::Build_Hicolor_Pixel(colors[std::clamp(shade, 0, 2)]));
}


// Draws veins climbing a building from its foundation, up to three quarters of its height when fully entwined.
static void Draw_Entwine(Rect const & cliprect, BuildingClass const * building, int percent)
{
	Cell const origin = building->Get_Cell();
	int const size = building->Class->Width() + building->Class->Height();
	double const height = (24 + 12 * size) * 0.75 * percent / 100.0;
	int const per_cell = 3 + percent / 12;
	for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
		Cell const cell = origin + *list;
		Point2D base;
		if (!TacticalMap->Coord_To_Pixel(Coord(cell, Map.Get_Height_GL(Coord(cell, 0))), base)) {
			continue;
		}
		for (int vein = 0; vein < per_cell; vein++) {
			unsigned seed = Hash((unsigned)(cell.X * 73856093) ^ (unsigned)(cell.Y * 19349663) ^ (unsigned)(vein * 83492791));
			double x = base.X + int(seed % 40) - 20;
			double y = base.Y + int((seed >> 8) % 16) - 8;
			double const top = y - height * (0.4 + 0.6 * ((seed >> 16) % 100) / 100.0);
			for (int step = 0; step < 7 && y > top; step++) {
				seed = Hash(seed);
				double const nx = x + int(seed % 13) - 6;
				double const ny = std::max(top, y - 2 - int((seed >> 8) % 6));
				LogicalSurface->Draw_Line(cliprect, Point2D(int(x), int(y) + 1), Point2D(int(nx), int(ny) + 1), Vein_Color(2));
				LogicalSurface->Draw_Line(cliprect, Point2D(int(x), int(y)), Point2D(int(nx), int(ny)), Vein_Color((seed >> 16) % 3 == 0 ? 0 : 1));
				if ((seed >> 20) % 3 == 0) {
					int const side = (seed >> 24) % 2 == 0 ? -1 : 1;
					LogicalSurface->Draw_Line(cliprect, Point2D(int(nx), int(ny)), Point2D(int(nx) + side * 5, int(ny) + 2), Vein_Color(1));
				}
				x = nx;
				y = ny;
			}
		}
	}
}


void Veinhole_Draw_Tentacles(Rect const & cliprect)
{
	if (TacticalMap == nullptr || LogicalSurface == nullptr) {
		return;
	}
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass const * building = Buildings[index];
		int const percent = Veinhole_Entwine_Percent(building);
		if (percent > 0 && !building->IsInLimbo && !Map.Is_Fogged(building->Center_Coord())) {
			Draw_Entwine(cliprect, building, percent);
		}
	}
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[index];
		VeinholeData const * data = Monsters().Find(monster);
		if (data == nullptr || monster->IsDead || Map.Is_Fogged(monster->Center_Coord())) {
			continue;
		}
		Point2D center;
		if (!TacticalMap->Coord_To_Pixel(monster->Center_Coord(), center)) {
			continue;
		}
		for (VeinholeGrab const & grab : data->Grabs) {
			if (grab.Victim == nullptr) {
				continue;
			}
			Point2D feet;
			if (!TacticalMap->Coord_To_Pixel(Coord(grab.FeetX, grab.FeetY, grab.FeetZ), feet)) {
				continue;
			}
			double const fx = feet.X;
			double const fy = feet.Y;
			double dx = fx - center.X;
			double dy = (fy - center.Y) * 2;
			double const d = std::max(1.0, std::hypot(dx, dy));
			dx /= d;
			dy /= d;
			double const rootx = center.X + dx * 26;
			double const rooty = center.Y + dy * 13;
			double const lipx = center.X + dx * 14;
			double const lipy = center.Y + dy * 7;
			double const gx = dx;
			double const gy = dy / 2;

			int const age = Frame - grab.Start;
			double const height = 26;
			double const radius = 7;
			if (age < GRAB_REACH) {
				double const t = Smooth(double(age) / GRAB_REACH);
				Draw_Tentacle(cliprect, rootx, rooty, rootx + (fx - rootx) * t, rooty + (fy - rooty) * t);
			} else if (age < GRAB_WRAP) {
				Draw_Tentacle(cliprect, rootx, rooty, fx, fy);
				double const t = double(age - GRAB_REACH) / (GRAB_WRAP - GRAB_REACH);
				Draw_Cocoon(cliprect, fx, fy, (height + 3) * t, radius, 0, gx, gy, age);
			} else {
				double tilt = 0;
				double bx = fx;
				double by = fy;
				double length = height + 3;
				if (age < GRAB_LAY) {
					tilt = Smooth(double(age - GRAB_WRAP) / (GRAB_LAY - GRAB_WRAP)) * 1.5708;
				} else {
					tilt = 1.5708;
					double const t = Smooth(double(age - GRAB_LAY) / (GRAB_DRAG - GRAB_LAY));
					bx = fx + (lipx - fx) * t;
					by = fy + (lipy - fy) * t;
					if (age >= GRAB_DRAG) {
						length *= 1 - std::clamp(double(age - GRAB_DRAG) / (GRAB_END - GRAB_DRAG), 0.0, 1.0);
					}
				}
				Draw_Tentacle(cliprect, rootx, rooty, bx, by);
				// The cocoon lies with its feet toward the mouth and its head away from it.
				Draw_Cocoon(cliprect, bx, by, length, radius, tilt, gx, gy, age);
			}
		}
	}
}


void Veinhole_Serialize(SaveStreamClass & stream)
{
	Entwined().Serialize(stream, [](SaveStreamClass & s, EntwineData & data) {
		s.Serialize(data.Progress);
	});
	Monsters().Serialize(stream, [](SaveStreamClass & s, VeinholeData & data) {
		s.Serialize(data.Level);
		for (VeinholeGrab & grab : data.Grabs) {
			s.Serialize(grab.Victim);
			s.Serialize(grab.Start);
			s.Serialize(grab.FeetX);
			s.Serialize(grab.FeetY);
			s.Serialize(grab.FeetZ);
			s.Serialize(grab.Hidden);
		}
		s.Serialize(data.NextGrab);
		s.Serialize(data.Food);
		s.Serialize(data.LevelFrame);
		s.Serialize(data.NextFeed);
		s.Serialize(data.NextHeal);
		s.Serialize(data.Scanned);
		int count = (int)data.FeedCells.size();
		s.Serialize(count);
		if (s.Is_Loading()) {
			if (!s.Fits(count, 4)) {
				return;
			}
			data.FeedCells.assign(count, 0);
		}
		for (int & index : data.FeedCells) {
			s.Serialize(index);
		}
	});
}


void Veinhole_Post_Load(void)
{
	Entwined().Reindex();
	Monsters().Reindex();
	for (VeinholeLevelRules & level : General.Levels) {
		TerrainType const type = level.TypeName.empty() ? TERRAIN_NONE : TerrainTypeClass::From_Name(level.TypeName.c_str());
		level.Type = type != TERRAIN_NONE ? TerrainTypes[type] : nullptr;
	}
}
