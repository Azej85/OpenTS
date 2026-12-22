/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/veinhole_ext.h"
#include "fork/veinhole_fix.h"
#include "fork/wreck.h"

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
#include "anim.h"
#include "animtype.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "overlay.h"
#include "unit.h"
#include "terrain.h"
#include "terrtype.h"
#include "unittype.h"
#include "warhead.h"
#include "infatype.h"
#include "particle.h"
#include "partsys.h"
#include "ptype.h"
#include "_tactica.h"
#include "tactical.h"
#include "dbgprint.h"
#include "draw.h"
#include "lightcon.h"
#include "cell.h"
#include "isotype.h"
#include "fork/fork.h"
#include "fork/railway.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "dialog.h"
#include "scheme.h"
#include "inline.h"
#include "mixfile.h"
#include "msglist.h"
#include "overlay.h"
#include "overtype.h"
#include "revent.h"
#include "weapon.h"
#include "fork/trailer.h"
#include "shapeset.h"
#include "scenario.h"
#include "session.h"
#include "scheme.h"
#include "overlay.hh"
#include "convert.h"
#include "ramp.hh"
#include "tiberium.h"
#include "rules.h"
#include "savestream.h"
#include "techno.h"
#include "techtype.h"
#include "terrtype.h"
#include "vein.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>


static constexpr int LEVEL_COUNT = 4;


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
	// Whether it eats only the red Tiberium it makes itself.
	bool EatsOnlyRed = false;
	// Whether it eats only while its veins are under the limit of its level, which food never raises.
	bool EatsToLimit = false;
	// Seconds a crystal over its veins takes to turn red; 0 takes the common time.
	int RedTime = 0;
	// Frames between two bites of Tiberium; 0 takes the common rate.
	int FeedRate = 0;
	// Soldiers the tentacles hold at once and their reach in cells from the center; -1 takes the common value.
	int TentacleCount = -1;
	int TentacleRange = -1;

	// Damage per strike its veins drain from units made of Tiberium; 0 leaves them alone.
	int AbsorbDamage = 0;

	// Only every this many vein strikes drains, and never below this percent of the unit's full strength.
	int AbsorbEvery = 1;
	int AbsorbFloor = 0;

	// Whether units its veins hurt fire back at it; a passive monster provokes no one.
	bool Provokes = true;

	// Whether its mouth thrusts out tentacles when it attacks, instead of raising the gas spout.
	bool MouthTentacles = false;

	// How many tentacles its mouth thrusts out, whether its grabbing tentacle comes from the middle of the mouth
	// rather than its rim, and how much thicker than the usual its tentacles are.
	int MouthTentacleCount = 3;
	// Red tentacles that rise from the ground at the edge of the 5x5 field round the head and pierce what they reach.
	int RedTentacles = 0;
	int RedTentacleRange = 8;
	bool TentacleCenter = false;
	double TentacleScale = 1.0;

	// Whether its veins turn the Tiberium they touch red.
	bool MakesRed = false;

	// Whether it lays eggs on red Tiberium over its veins.
	bool LaysEggs = false;

	// Whether its veins, vines and zone look red; otherwise they keep the orange of the lower levels.
	bool RedLook = false;

	// Cells from the center the red strands of a red-looking level reach; 0 means as far as its zone.
	double RedReach = 0;

	// Cells from the center within which every vein of a red-looking level is red, fading over the last half cell.
	double RedVeinReach = 0;

	// Damage per strike in the zone around its body, with no floor: there units made of Tiberium are killed and eaten.
	int ZoneDamage = 0;

	// Percent of their speed units made of Tiberium keep on its veins; in the zone the veins hold them, then let go.
	int VeinSpeed = 100;
	int HoldSeconds = 0;
	int FreeSeconds = 0;

	// Seconds between pulls: units made of Tiberium standing idle on its veins slide a cell toward the mouth.
	int PullSeconds = 0;

	// Cells from the center the zone around the body reaches, and the vein damage per strike to light vehicles in it.
	int ZoneRadius = 2;
	int ZoneVehicleDamage = 0;

	// Percent of their speed light vehicles keep in the zone around its body.
	int ZoneVehicleSpeed = 100;

	// Whether it answers an attack with gas from the ground under the units in its zone.
	bool PoreGas = false;

	// Gas clouds it releases when it dies, and how many cells round its body they reach.
	int DeathGas = 0;
	int DeathGasRadius = 0;

	// Credits worth of Tiberium eaten and minutes spent at this level before it rises to the next; 0 food never rises.
	int PromoteFood = 0;
	int PromoteMinutes = 0;

	// Vein cells the monster must hold, and for how many seconds on end, and the share of its strength it must keep, to rise.
	int PromoteVeins = 0;
	int PromoteVeinsSeconds = 0;
	int PromoteHealth = 0;

	// Seconds an electromagnetic pulse keeps the monster closed, and the money in the crate it leaves when killed.
	int EMPTime = 0;
	int CrateMoney = 0;
};


struct VeinholeGeneral
{
	VeinholeLevelRules Levels[LEVEL_COUNT];

	// Veins hurt only vehicles with heavy armor when set.
	bool VeinsHurtOnlyHeavy = false;

	// Veins may grow on cells next to Tiberium when set; the original keeps one bare cell between them.
	bool Extension = false;
	bool VeinsTouchTiberium = false;

	// Track overlays veins grow under, seconds a train may stand there before it is caught, and its loss per second.
	std::vector<std::string> VeinTracks;
	int VeinTrainSeconds = 5;
	int VeinTrainDamage = 2;

	// Veins grow on outer and inner slope corners and draw every slope from this image when set.

	// Veins climb the lower half of a cliff from below and hang over its edge from above when set.
	bool VeinCliffs = false;

	// A destroyed harvester spills its load as a patch of Tiberium when set.
	bool HarvesterSpill = false;

	// Frames between two bites of Tiberium.
	int FeedRate = 45;

	// Credits of Tiberium eaten that let the veins grow one cell past the limit of the level; 0 keeps the limit fixed.
	int FoodPerVein = 25;

	// Bails a monster sucks from the store of an entwined silo or refinery at every bite.
	int SiloBite = 4;

	// Credits a monster sucks from an entwined building with Ext.VeinholeFuel= (a spent fuel pool) at every bite.
	int FuelBite = 100;

	// Percent of the land of the map one monster's veins may cover at most, however much it eats; 0 sets no share.
	int MaxShare = 25;

	// Does a sonic wave shatter the Tiberium on its way as well as the veins?
	bool SonicCrushTiberium = false;

	// Percent of the damage a monster takes while its mouth is open, and the most of its full strength one ion storm bolt takes.
	int OpenMouthDamage = 200;
	int StormBoltShare = 25;

	// Does one super weapon strike kill a monster of any level, and the extra warheads counted as super weapons.
	bool SuperWeaponKills = true;
	std::vector<std::string> SuperWarheads;

	// Percent of the damage sonic weapons deal to anything made of Tiberium.
	int SonicTiberiumDamage = 150;

	// Frames between two self repairs of one percent of full strength; 0 turns self repair off.
	int HealRate = 90;

	// Percent of a victim's full strength that the owner of the veins that killed it regains.
	int KillHeal = 25;

	// Tentacles of the last level: reach in cells from the center, frames between two grabs, and how many
	// soldiers one monster holds at once.
	int TentacleRange = 3;
	int TentacleRate = 30;
	int TentacleCount = 3;

	// Damage per second a tentacle crushes a light vehicle with.
	int CrushDamage = 40;

	// Veins of every level entwine a building once they cover this percent of its foundation;
	// after the entwine time in seconds the building stops working.
	int EntwineShare = 25;
	int EntwineTime = 45;
	// Seconds an entwined building works after an engineer of its side bypassed the veins inside it.
	int BypassTime = 60;
	// Word over the bar that counts down the bypass, and the bar's color: blue as the EMP bar, or green.
	std::string BypassLabel = "POWER";
	bool BypassGreen = true;

	// Credits a refinery pays for one load unit of veins; 0 refuses vein harvesters.
	int VeinPrice = 50;

	// Tiberium that the veins of the last level turn fields into, and the seconds a cell takes next to such a
	// vein and next to red Tiberium.
	std::string RedTiberiumName;
	// What a red cell adds to an infantry path, in cells; a cell next to red costs a sixth of it.
	float RedPathCost = 30;
	TiberiumType RedTiberium = TIBERIUM_NONE;
	int RedTime = 60;
	int RedSpreadTime = 20;

	// Eggs: the building that stands for one, the minutes of the laying level after which it may hold one, two
	// and three eggs (-1 never), the cells kept free round other monsters and eggs, the most monsters and eggs on
	// the map, the seconds a red field must last, the pause after an egg is lost, and the hatching clock: seconds
	// in all, less for every red cell eaten, never under the least, and the seconds between two bites.
	// Highest level a monster grows to outside campaign missions; a placed monster keeps its level.
	int SkirmishTopLevel = 3;

	std::string EggTypeName = "VEINEGG";
	int EggMinutes[3] = {0, 10, 20};
	int EggSpacing = 7;
	int EggMonsterLimit = 8;
	int EggFieldSeconds = 60;
	int EggPauseSeconds = 180;
	int EggHatchSeconds = 600;
	int EggCellSeconds = 20;
	int EggLeastSeconds = 300;
	int EggBiteSeconds = 3;
	int EggReach = 3;
	int EggCrateMoney = 500;
	// Cells from the egg the red tentacles reach when they guard it, and seconds they stay after the last hit.
	int EggGuardRange = 5;
	int EggGuardSeconds = 20;
	// The building at the root of a red tentacle that can be shot, and the seconds a shot tentacle takes to grow back.
	std::string StabBodyName = "VEINTENT";
	int StabRegrowSeconds = 60;

	// Seconds a cut vein cell stays bare before its monster may grow it again, so a cut holds long enough for the
	// veins beyond it to wither.
	int CutScarTime = 30;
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

// A light vehicle a tentacle holds and crushes where it stands; it is too big to drag into the mouth.
struct VeinholeCrush
{
	UnitClass * Victim = nullptr;
	int Start = 0;
};

// A target a red tentacle has pierced and holds until it dies.
struct VeinholeStab
{
	TechnoClass * Victim = nullptr;
	int Start = 0;
	// The cell of the egg the tentacle rose to guard, or -1 when it rose by the head.
	int Egg = -1;
	// The building at the root that takes the shots; when it is destroyed the tentacle is cut off.
	BuildingClass * Body = nullptr;
};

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
	VeinholeCrush Crushes[MAX_GRABS];
	VeinholeStab Stabs[MAX_GRABS];
	// Frame each red tentacle that was shot off grows back.
	int StabRegrow[MAX_GRABS] = {};
	int NextGrab = 0;
	int NextStab = 0;

	// Credits worth of Tiberium eaten since the monster reached its level, and the frame it did.
	int Food = 0;
	int LevelFrame = 0;

	// Frame since which the monster has held enough vein cells to rise, or -1 while it holds too few.
	int VeinsFrame = -1;

	// Credits worth of Tiberium eaten in all; every bit of it lets the veins grow past the limit of the level.
	int Grown = 0;

	int NextFeed = 0;
	int NextHeal = 0;

	// Frame until which an electromagnetic pulse keeps the monster closed, and for how many frames it was closed.
	int ClosedUntil = 0;
	int ClosedFrames = 0;

	// The cell the monster last ate from, the Tiberium it ate and the frame its colored veins fade out.
	int FeedFrom = 0;
	int FeedType = -1;
	int FeedUntil = 0;

	// Whether the Tiberium next to the veins the monster had at the start of the game was looked for.
	bool Scanned = false;

	// Cells with Tiberium within reach of the monster's veins, in the order they were found.
	std::vector<int> FeedCells;

	// Fields the monster sucks from through the veins under them: the middle of each, in cells times 16, and
	// its Tiberium. Worked out again every few frames and not saved.
	std::vector<std::array<int, 3>> Fields;

	// Entwined silos and refineries the monster sucks from, the same way; not saved.
	std::vector<std::array<int, 3>> Silos;

	// Frame the monster began to die and whether its death gas is out.
	int DyingSince = -1;
	bool DeathGasOut = false;

	// Frame before which the monster lays no new egg after one was lost, and the cell of the lost one.
	int EggPause = 0;
	int LastEgg = -1;
	// Middles of full 3x3 red fields over its veins and the frame each was first seen.
	std::unordered_map<int, int> EggFields;
};


// An egg on red Tiberium: the building that takes the hits, its cell, the monster that laid it (none once that
// one dies), and its hatching clock.
struct VeinholeEgg
{
	BuildingClass * Object = nullptr;
	int Center = 0;
	VeinholeMonsterClass * Mother = nullptr;
	int Born = 0;
	int Left = 0;
	int NextBite = 0;
	int Eaten = 0;
	// Strength at the last look and the frame it was last hit, which calls the red tentacles of its monster.
	int Strength = -1;
	int Alarm = -100000;
	// Frame the egg began to hatch, or -1.
	int Hatch = -1;
};


// Frames the hatching takes, from the first crack to the new monster.
static int const HATCH_FRAMES = 45;


static std::vector<VeinholeEgg> & Eggs(void)
{
	static std::vector<VeinholeEgg> eggs;
	return(eggs);
}


// Set by the test hook at full entwining: every building is held as if veins stood under it.
static bool TestHold = false;


// Frame the player was last told a monster drains his Tiberium stores.
static int & Store_Warned(void)
{
	static int frame = -100000;
	return(frame);
}


// How far veins have entwined a building, in frames; the building stops working at the full entwine time.
struct EntwineData
{
	int Progress = 0;
	// Ticks the building still works after an engineer reconnected it inside, the veins holding it all along.
	int Bypass = 0;
};


static SideTable<EntwineData> & Entwined(void)
{
	// Kept for the whole run: objects destroyed while the program exits still remove themselves from it.
	static SideTable<EntwineData> * table = new SideTable<EntwineData>;
	return(*table);
}


static SideTable<VeinholeData> & Monsters(void);


static bool Is_Entwining_Vein(Cell const & cell);
static int Entwine_Full(void);
static void Update_Crate_Drops(void);


// The egg and the roots of the red tentacles stand for the monster itself; its veins never entwine them.
static bool Is_Monster_Part(BuildingClass const * building)
{
	char const * name = building->Class->IniName;
	return(stricmp(name, General.EggTypeName.c_str()) == 0 || stricmp(name, General.StabBodyName.c_str()) == 0);
}


void Veinhole_Building_Placed(BuildingClass * building)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (ScenarioInit || building == nullptr || building->Class->IsWall || building->Class->IsFirestormWall || building->Class->IsInvisibleInGame || Is_Monster_Part(building)) {
		return;
	}
	int total = 0;
	int covered = 0;
	Cell const origin = building->Get_Cell();
	for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
		total++;
		covered += Is_Entwining_Vein(origin + *list);
	}
	if (total > 0 && covered * 100 >= total * General.EntwineShare) {
		// One step short of full, so the next pass turns it off and says so.
		Entwined().Fetch(building).Progress = Entwine_Full() - 1;
		DebugString("VEINHOLE %s placed on veins\n", (char const *)building->Class->IniName);
	}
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
// Building types that hold food other than Tiberium, by name: Ext.VeinholeFuel= gives the credits stored. A monster
// whose veins entwine such a building sucks it like a silo; its corridor shows the radiation ramp.
static std::map<std::string, int> & Fuel_Types(void)
{
	static std::map<std::string, int> table;
	return(table);
}


// Credits left in one fuel building; -1 until the monster first bites it. Saved with the game.
struct FuelData
{
	int Left = -1;
};


// Where a train car was last seen and since when it stands there.
struct TrainStandData
{
	int X = 0;
	int Y = 0;
	int Since = 0;
};

static SideTable<TrainStandData> & Train_Stands(void)
{
	static SideTable<TrainStandData> * table = new SideTable<TrainStandData>;
	return(*table);
}


static SideTable<FuelData> & Fuel_Left(void)
{
	// Kept for the whole run: objects destroyed while the program exits still remove themselves from it.
	static SideTable<FuelData> * table = new SideTable<FuelData>;
	return(*table);
}


// The Silos entry of a fuel building carries this in place of a Tiberium type.
static int const FUEL_FOOD = 1000;


static void Read_Fuel_Types(CCINIClass const & ini)
{
	int const count = ini.Entry_Count("BuildingTypes");
	for (int index = 0; index < count; index++) {
		std::string const name = ini.Get_String("BuildingTypes", ini.Get_Entry("BuildingTypes", index));
		if (!name.empty() && ini.Is_Present(name.c_str(), FORK_INI_KEY("VeinholeFuel"))) {
			Fuel_Types()[name] = std::max(0, ini.Get_Int(name.c_str(), FORK_INI_KEY("VeinholeFuel"), 0));
		}
	}
}


void Veinhole_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		Fuel_Types().clear();
	}
	Read_Fuel_Types(ini);
	if (&ini == RuleINI) {
		General = VeinholeGeneral{};
		General.Levels[LEVEL_COUNT - 1].MakesRed = true;
		General.Levels[LEVEL_COUNT - 1].RedLook = true;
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
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeAbsorbDamage"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeAbsorbDamage")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].AbsorbDamage = std::max(0, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeAbsorbEvery"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeAbsorbEvery")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].AbsorbEvery = std::max(1, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeAbsorbFloor"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeAbsorbFloor")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].AbsorbFloor = std::clamp(atoi(values[i].c_str()), 0, 99);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeZoneDamage"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeZoneDamage")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].ZoneDamage = std::clamp(atoi(values[i].c_str()), 0, 1000);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeVeinSpeed"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeVeinSpeed")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].VeinSpeed = std::clamp(atoi(values[i].c_str()), 0, 100);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeHoldSeconds"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeHoldSeconds")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].HoldSeconds = std::clamp(atoi(values[i].c_str()), 0, 60);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeFreeSeconds"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeFreeSeconds")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].FreeSeconds = std::clamp(atoi(values[i].c_str()), 0, 60);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeZoneRadius"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeZoneRadius")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].ZoneRadius = std::clamp(atoi(values[i].c_str()), 1, 10);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeMouthTentacleCount"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeMouthTentacleCount")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			if (!values[i].empty()) {
				General.Levels[i].MouthTentacleCount = std::clamp(atoi(values[i].c_str()), 0, 3);
			}
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeRedTentacles"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeRedTentacles")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].RedTentacles = std::clamp(atoi(values[i].c_str()), 0, 3);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeRedTentacleRange"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeRedTentacleRange")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			if (!values[i].empty()) {
				General.Levels[i].RedTentacleRange = std::clamp(atoi(values[i].c_str()), 0, 12);
			}
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeTentacleCenter"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeTentacleCenter")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].TentacleCenter = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeTentacleScale"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeTentacleScale")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			if (!values[i].empty()) {
				General.Levels[i].TentacleScale = std::clamp(atof(values[i].c_str()), 0.5, 3.0);
			}
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeRedReach"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeRedReach")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].RedReach = values[i].empty() ? 0 : std::clamp(atof(values[i].c_str()), 0.0, 10.0);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeRedVeinReach"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeRedVeinReach")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].RedVeinReach = values[i].empty() ? 0 : std::clamp(atof(values[i].c_str()), 0.0, 10.0);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeZoneVehicleDamage"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeZoneVehicleDamage")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].ZoneVehicleDamage = std::clamp(atoi(values[i].c_str()), 0, 1000);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeZoneVehicleSpeed"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeZoneVehicleSpeed")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].ZoneVehicleSpeed = std::clamp(atoi(values[i].c_str()), 0, 100);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePoreGas"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePoreGas")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PoreGas = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePullSeconds"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePullSeconds")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PullSeconds = std::clamp(atoi(values[i].c_str()), 0, 600);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeProvokes"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeProvokes")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].Provokes = values[i].empty() || strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeMouthTentacles"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeMouthTentacles")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].MouthTentacles = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeLaysEggs"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeLaysEggs")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].LaysEggs = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEggMinutes"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeEggMinutes")));
		for (int i = 0; i < 3; i++) {
			General.EggMinutes[i] = i < (int)values.size() && !values[i].empty() ? std::max(0, atoi(values[i].c_str())) : -1;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeMakesRed"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeMakesRed")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].MakesRed = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeRedLook"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeRedLook")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].RedLook = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEatsTiberium"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeEatsTiberium")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].EatsTiberium = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEatsToLimit"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeEatsToLimit")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].EatsToLimit = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeLevelRedTime"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeLevelRedTime")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			if (!values[i].empty()) {
				General.Levels[i].RedTime = std::clamp(atoi(values[i].c_str()), 0, 3600);
			}
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEatsOnlyRed"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeEatsOnlyRed")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].EatsOnlyRed = !values[i].empty() && strchr("yYtT1", values[i][0]) != nullptr;
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeLevelTentacles"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeLevelTentacles")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].TentacleCount = values[i].empty() ? -1 : std::clamp(atoi(values[i].c_str()), 0, MAX_GRABS);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeLevelTentacleRange"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeLevelTentacleRange")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].TentacleRange = values[i].empty() ? -1 : std::clamp(atoi(values[i].c_str()), 0, 10);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeLevelFeedRate"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeLevelFeedRate")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].FeedRate = std::max(0, atoi(values[i].c_str()));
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
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePromoteVeins"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePromoteVeins")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PromoteVeins = std::max(0, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePromoteVeinsSeconds"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePromoteVeinsSeconds")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PromoteVeinsSeconds = std::max(0, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholePromoteHealth"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholePromoteHealth")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].PromoteHealth = std::clamp(atoi(values[i].c_str()), 0, 100);
		}
	}
	General.FeedRate = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeFeedRate"), General.FeedRate));
	General.FoodPerVein = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeFoodPerVein"), General.FoodPerVein));
	General.SiloBite = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeSiloBite"), General.SiloBite));
	General.FuelBite = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeFuelBite"), General.FuelBite));
	General.MaxShare = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeMaxShare"), General.MaxShare), 0, 100);
	General.SonicCrushTiberium = ini.Get_Bool("General", FORK_INI_KEY("SonicCrushTiberium"), General.SonicCrushTiberium);
	General.OpenMouthDamage = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeOpenMouthDamage"), General.OpenMouthDamage), 0, 1000);
	General.StormBoltShare = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeStormBoltShare"), General.StormBoltShare), 0, 100);
	General.SuperWeaponKills = ini.Get_Bool("General", FORK_INI_KEY("VeinholeSuperWeaponKills"), General.SuperWeaponKills);
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeSuperWarheads"))) {
		General.SuperWarheads = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeSuperWarheads")));
	}
	General.SonicTiberiumDamage = std::clamp(ini.Get_Int("General", FORK_INI_KEY("SonicTiberiumDamage"), General.SonicTiberiumDamage), 0, 1000);
	General.HealRate = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeHealRate"), General.HealRate));
	General.KillHeal = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeKillHeal"), General.KillHeal), 0, 100);
	General.TentacleRange = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacleRange"), General.TentacleRange), 0, 10);
	General.TentacleRate = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacleRate"), General.TentacleRate));
	General.TentacleCount = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacles"), General.TentacleCount), 0, MAX_GRABS);
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeDeathGas"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeDeathGas")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].DeathGas = std::clamp(atoi(values[i].c_str()), 0, 200);
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeDeathGasRadius"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeDeathGasRadius")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].DeathGasRadius = std::clamp(atoi(values[i].c_str()), 0, 3);
		}
	}
	General.CrushDamage = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeCrushDamage"), General.CrushDamage), 0, 10000);
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEMPTime"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeEMPTime")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].EMPTime = std::max(0, atoi(values[i].c_str()));
		}
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeCrateMoney"))) {
		std::vector<std::string> const values = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinholeCrateMoney")));
		for (int i = 0; i < LEVEL_COUNT && i < (int)values.size(); i++) {
			General.Levels[i].CrateMoney = std::max(0, atoi(values[i].c_str()));
		}
	}
	General.VeinPrice = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinPrice"), General.VeinPrice));
	General.RedPathCost = ini.Get_Float("General", FORK_INI_KEY("VeinholeRedPathCost"), General.RedPathCost);
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeRedTiberium"))) {
		General.RedTiberiumName = ini.Get_String("General", FORK_INI_KEY("VeinholeRedTiberium"));
		General.RedTiberium = TIBERIUM_NONE;
	}
	General.RedTime = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeRedTime"), General.RedTime));
	General.RedSpreadTime = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeRedSpreadTime"), General.RedSpreadTime));
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeEggType"))) {
		General.EggTypeName = ini.Get_String("General", FORK_INI_KEY("VeinholeEggType"));
	}
	General.SkirmishTopLevel = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeSkirmishTopLevel"), General.SkirmishTopLevel), 1, LEVEL_COUNT);
	General.EggSpacing = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeEggSpacing"), General.EggSpacing), 0, 50);
	General.EggMonsterLimit = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeEggMonsterLimit"), General.EggMonsterLimit), 0, 64);
	General.EggFieldSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggFieldSeconds"), General.EggFieldSeconds));
	General.EggPauseSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggPauseSeconds"), General.EggPauseSeconds));
	General.EggHatchSeconds = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggHatchSeconds"), General.EggHatchSeconds));
	General.EggCellSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggCellSeconds"), General.EggCellSeconds));
	General.EggLeastSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggLeastSeconds"), General.EggLeastSeconds));
	General.EggBiteSeconds = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggBiteSeconds"), General.EggBiteSeconds));
	General.EggReach = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeEggReach"), General.EggReach), 1, 6);
	General.EggCrateMoney = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggCrateMoney"), General.EggCrateMoney));
	General.EggGuardRange = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeEggGuardRange"), General.EggGuardRange), 0, 12);
	General.EggGuardSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeEggGuardSeconds"), General.EggGuardSeconds));
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeTentacleBody"))) {
		General.StabBodyName = ini.Get_String("General", FORK_INI_KEY("VeinholeTentacleBody"));
	}
	General.StabRegrowSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeTentacleRegrowSeconds"), General.StabRegrowSeconds));
	General.CutScarTime = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinholeCutScarTime"), General.CutScarTime));
	General.EntwineShare = std::clamp(ini.Get_Int("General", FORK_INI_KEY("VeinholeEntwineShare"), General.EntwineShare), 1, 100);
	General.EntwineTime = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeEntwineTime"), General.EntwineTime));
	General.BypassTime = std::max(1, ini.Get_Int("General", FORK_INI_KEY("VeinholeBypassTime"), General.BypassTime));
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeBypassLabel"))) {
		General.BypassLabel = ini.Get_String("General", FORK_INI_KEY("VeinholeBypassLabel"));
	}
	if (ini.Is_Present("General", FORK_INI_KEY("VeinholeBypassColor"))) {
		General.BypassGreen = stricmp(ini.Get_String("General", FORK_INI_KEY("VeinholeBypassColor")).c_str(), "blue") != 0;
	}
	General.Extension = ini.Get_Bool("General", FORK_INI_KEY("VeinholeExtension"), General.Extension);
	General.VeinsTouchTiberium = ini.Get_Bool("General", FORK_INI_KEY("VeinsTouchTiberium"), General.VeinsTouchTiberium);
	if (ini.Is_Present("General", FORK_INI_KEY("VeinTracks"))) {
		General.VeinTracks = Split_List(ini.Get_String("General", FORK_INI_KEY("VeinTracks")));
	}
	General.VeinTrainSeconds = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinTrainSeconds"), General.VeinTrainSeconds));
	General.VeinTrainDamage = std::max(0, ini.Get_Int("General", FORK_INI_KEY("VeinTrainDamage"), General.VeinTrainDamage));
	General.HarvesterSpill = ini.Get_Bool("General", FORK_INI_KEY("HarvesterSpill"), General.HarvesterSpill);
	General.VeinsHurtOnlyHeavy = ini.Get_Bool("General", FORK_INI_KEY("VeinsHurtOnlyHeavy"), General.VeinsHurtOnlyHeavy);
	General.VeinCliffs = ini.Get_Bool("General", FORK_INI_KEY("VeinCliffs"), General.VeinCliffs);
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
// Artwork of a sonic wave: crushed veins (4 stages x 3 kinds), shattering crystals and dust (dirt, then crystal).
static void const * CrushShape = nullptr;
static void const * ShatterShape = nullptr;
static void const * DustShape = nullptr;


void Veinhole_Init_Theater(TheaterType theater)
{
	if (!Veinhole_Extension()) {
		return;
	}
	char const * suffix = TheaterClass::As_Reference(theater).Suffix.c_str();
	char name[64];
	std::snprintf(name, sizeof(name), "VEINCRSH.%s", suffix);
	CrushShape = Load_Shape(name);
	std::snprintf(name, sizeof(name), "TIBSHTR.%s", suffix);
	ShatterShape = Load_Shape(name);
	std::snprintf(name, sizeof(name), "VEINDUST.%s", suffix);
	DustShape = Load_Shape(name);
	for (VeinholeLevelRules & level : General.Levels) {
		level.Shape = nullptr;
		if (!level.Image.empty()) {
			char buffer[64];
			std::snprintf(buffer, sizeof(buffer), "%s.%s", level.Image.c_str(), TheaterClass::As_Reference(theater).Suffix.c_str());
			level.Shape = Load_Shape(buffer);
		}
	}
}


// Lowers the 3x3 cells of the body by one level into the ramped pit a monster digs when it appears during play.
static void Dig_Pit(Cell const & cell)
{
	static RampType const ramps[3][3] = {
		{ RAMP_MID_SE, RAMP_SOUTH, RAMP_MID_SW },
		{ RAMP_EAST,   RAMP_NONE,  RAMP_WEST   },
		{ RAMP_MID_NE, RAMP_NORTH, RAMP_MID_NW },
	};
	if (Map[cell].Ramp != RAMP_NONE || Map[cell].Height <= 0) {
		return;
	}
	int const height = Map[cell].Height;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			CellClass const & around = Map[cell + Cell(x, y)];
			if (around.Height != height || around.Ramp != RAMP_NONE) {
				return;
			}
		}
	}
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			CellClass & pit = Map[cell + Cell(x, y)];
			pit.Ramp = ramps[y + 1][x + 1];
			pit.ITType = pit.Ramp > RAMP_NONE ? IsometricTileType(pit.Ramp + IsometricTileTypeClass::RampStart - 1) : ISOTILE_CLEAR;
			pit.SubTile = 0;
			pit.Height--;
			pit.Recalc_Attributes();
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
	if (!Veinhole_Extension()) {
		return;
	}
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
			// A map monster sits in a pit the map already has; one placed on level ground digs the same pit, as in play.
			Dig_Pit(cell);
			Place_Monster(cell);
			monster = VeinholeMonsterClass::Get_Monster_At(cell);
			// A monster placed on bare ground gets the ring of veins a map monster has, or its veins never start.
			for (int dy = -2; monster != nullptr && dy <= 2; dy++) {
				for (int dx = -2; dx <= 2; dx++) {
					Cell const ring(short(cell.X + dx), short(cell.Y + dy));
					if (std::max(abs(dx), abs(dy)) != 2 || !Map.In_Radar(ring)) {
						continue;
					}
					CellClass & ringcell = Map[ring];
					if (ringcell.Overlay == OVERLAY_NONE && ringcell.Cell_Building() == nullptr && ringcell.Cell_Terrain() == nullptr && ringcell.Can_Place_Veins()) {
						ringcell.Place_Veins();
					}
				}
			}
		}
		if (monster != nullptr) {
			Veinhole_Set_Level(monster, values.size() > 2 ? atoi(values[2].c_str()) : 1);
			monster->Strength = Veinhole_Type(monster)->MaxStrength;
		}
	}
}


bool Veinhole_Extension(void)
{
	return(General.Extension);
}


int Veinhole_Level(VeinholeMonsterClass const * monster)
{
	if (!Veinhole_Extension()) {
		return(1);
	}
	VeinholeData const * data = Monsters().Find(monster);
	return(data != nullptr ? data->Level : 1);
}


void Veinhole_Set_Level(VeinholeMonsterClass * monster, int level)
{
	if (!Veinhole_Extension()) {
		return;
	}
	level = std::clamp(level, 1, LEVEL_COUNT);
	int const old_max = Veinhole_Type(monster)->MaxStrength;
	VeinholeData & data = Monsters().Fetch(monster);
	data.Level = level;
	data.Food = 0;
	data.LevelFrame = Frame;
	data.VeinsFrame = -1;
	int const new_max = Veinhole_Type(monster)->MaxStrength;
	if (old_max > 0 && new_max != old_max && monster->Strength > 0) {
		monster->Strength = std::max(1, (int)((long long)monster->Strength * new_max / old_max));
	}
}


ObjectTypeClass const * Veinhole_Type(VeinholeMonsterClass const * monster)
{
	if (!Veinhole_Extension()) {
		return(Rule->VeinholeTypeClass);
	}
	TerrainTypeClass const * type = Rules_For(Veinhole_Level(monster)).Type;
	return(type != nullptr ? type : Rule->VeinholeTypeClass);
}


void const * Veinhole_Shape(VeinholeMonsterClass const * monster, void const * original)
{
	if (!Veinhole_Extension()) {
		return(original);
	}
	void const * shape = Rules_For(Veinhole_Level(monster)).Shape;
	return(shape != nullptr ? shape : original);
}


// Frames of the art where the gas spout rises, from the first to the highest.
static int const SPOUT_FIRST = 7;
static int const SPOUT_LAST = 10;


// Every level dies the same way: it swells a last time without the spout, holds it, then bursts open and lets out
// its gas, and only then is the body gone.
static int const DEATH_SWELL = 12;
static int const DEATH_BURST = 30;
static int const DEATH_END = 50;


static int Dying_Ticks(VeinholeMonsterClass const * monster)
{
	VeinholeData const * data = Monsters().Find(monster);
	return(data != nullptr && data->DyingSince >= 0 ? Frame - data->DyingSince : -1);
}


bool Veinhole_Death_Finished(VeinholeMonsterClass const * monster)
{
	if (!Veinhole_Extension()) {
		return(true);
	}
	return(Dying_Ticks(monster) < 0 || Dying_Ticks(monster) >= DEATH_END);
}


int Veinhole_Body_Frame(VeinholeMonsterClass const * monster, int frame)
{
	if (!Veinhole_Extension()) {
		return(frame);
	}
	int const dying = Dying_Ticks(monster);
	if (dying >= 0) {
		static int const swell[] = {0, 7, 8};
		return(dying < DEATH_SWELL ? swell[dying / 4] : dying < DEATH_BURST ? 9 : 4);
	}
	// A monster that thrusts out tentacles keeps its mouth open wide instead of raising the spout.
	// The spout also tops out at the frame after these, which only the dying shows.
	if (frame >= SPOUT_FIRST && frame <= SPOUT_LAST + 1 && Rules_For(Veinhole_Level(monster)).MouthTentacles) {
		return(frame == SPOUT_FIRST ? 3 : 4);
	}
	// A monster that sends its gas out through the pores holds its swell instead of raising the spout.
	if (frame > 9 && Rules_For(Veinhole_Level(monster)).PoreGas) {
		return(9);
	}
	return(frame);
}


static bool Is_Closed(VeinholeMonsterClass const * monster)
{
	VeinholeData const * data = Monsters().Find(monster);
	return(data != nullptr && Frame < data->ClosedUntil);
}


bool Veinhole_Veins_Touch_Tiberium(void)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(General.VeinsTouchTiberium);
}


//---------------------------------------------------------------------------------------------
// Veins under Tiberium: a Tiberium cell keeps its crystals, and the monster's veins run underneath them.

// Owner of the veins under each Tiberium cell, as the packed cell of the monster's center.
static std::unordered_map<int, int> & Under(void)
{
	static std::unordered_map<int, int> table;
	return(table);
}


// Frames each cell under veins of the last level has spent turning red.
static std::unordered_map<int, int> & Red_Progress(void)
{
	static std::unordered_map<int, int> table;
	return(table);
}


static int Pack_Cell(Cell const & cell)
{
	return((int)(unsigned short)cell.X | ((int)(unsigned short)cell.Y << 16));
}


static Cell Unpack_Cell(int packed)
{
	return(Cell((short)(packed & 0xFFFF), (short)((unsigned)packed >> 16)));
}


static void Dirty_Cell(Cell const & cell)
{
	if (TacticalMap == nullptr) {
		return;
	}
	CellClass const & cellptr = Map[cell];
	Point2D pixel;
	TacticalMap->Coord_To_Pixel(Coord(cell, Map.Get_Height_GL(Coord(cell, 0))), pixel);
	Rect area(pixel.X - CELL_PIXEL_W, pixel.Y - CELL_PIXEL_W * 2, CELL_PIXEL_W * 2, CELL_PIXEL_W * 3);
	area = Union(area, Union(cellptr.Overlay_Render_Rect(), cellptr.Overlay_Shadow_Render_Rect()));
	TacticalMap->Register_Dirty_Area(area - TacticalRect.Top_Left());
}


static VeinholeMonsterClass * Under_Owner(int packed_owner)
{
	VeinholeMonsterClass * monster = VeinholeMonsterClass::Get_Monster_At(Unpack_Cell(packed_owner));
	return(monster != nullptr && !monster->IsDead ? monster : nullptr);
}


bool Veinhole_Vein_Under(CellClass const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (!Under().empty() && Under().count(Pack_Cell(cell.CellID)) != 0) {
		return(true);
	}
	TerrainClass const * tree = VeinholeMonsterClass::VeinholeMonsters.Count() > 0 ? cell.Cell_Terrain() : nullptr;
	return(tree != nullptr && tree->Class->IsTiberiumSpawn && Veinhole_Tree_Infested(cell.CellID));
}


static bool Has_Vein_Tracks(void)
{
	return(Railway_Enabled() && !General.VeinTracks.empty());
}


bool Veinhole_Is_Vein_Track(CellClass const & cell)
{
	if (!Veinhole_Extension() || !Has_Vein_Tracks() || cell.Overlay == OVERLAY_NONE) {
		return(false);
	}
	char const * name = OverlayTypes[cell.Overlay]->IniName;
	for (std::string const & track : General.VeinTracks) {
		if (stricmp(track.c_str(), name) == 0) {
			return(true);
		}
	}
	return(false);
}


// Veins take a track only where they lie on the ground within two cells of it, so a field crosses a railway but does
// not run along it over the whole map.
static bool May_Grow_Under_Track(CellClass const & cell)
{
	if (cell.Ramp != RAMP_NONE || cell.IsBridgeDeck || cell.Land_Type() == LAND_WATER || Under().count(Pack_Cell(cell.CellID)) != 0) {
		return(false);
	}
	for (int y = -2; y <= 2; y++) {
		for (int x = -2; x <= 2; x++) {
			Cell const spot = cell.CellID + Cell(x, y);
			if (Map.In_Local_Radar(spot) && Map[spot].Overlay == OVERLAY_VEINS && Map[spot].OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN && abs(Map[spot].Height - cell.Height) < 2) {
				return(true);
			}
		}
	}
	return(false);
}


bool Veinhole_May_Grow_Under(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (!Map.In_Local_Radar(cell)) {
		return(false);
	}
	if (Veinhole_Is_Vein_Track(Map[cell])) {
		return(May_Grow_Under_Track(Map[cell]));
	}
	if (!General.VeinsTouchTiberium) {
		return(false);
	}
	CellClass const & cellptr = Map[cell];
	return(cellptr.Ramp == RAMP_NONE && cellptr.Tiberium_Type_Here() != TIBERIUM_NONE && Under().count(Pack_Cell(cell)) == 0);
}


// Cells of the playable map where veins could lie, counted again now and then as the map is the same all game.
// Frame of the last count of land cells; negative makes the next call count again.
static int LandCounted = -1;

static int Land_Cells(void)
{
	static int count = 0;
	int & counted = LandCounted;
	if (counted < 0 || Frame < counted || Frame - counted > TICKS_PER_MINUTE) {
		count = 0;
		Map.Reset_Iterator();
		for (CellClass * cellptr = Map.Iterate(); cellptr != nullptr; cellptr = Map.Iterate()) {
			LandType const land = cellptr->Land_Type();
			count += Map.In_Local_Radar(cellptr->CellID) && land != LAND_WATER && land != LAND_ROCK && land != LAND_ICE && land != LAND_BEACH;
		}
		counted = Frame;
	}
	return(count);
}


// Vein cells the monster may own: what its level grows by itself, and one more for every bit of Tiberium it ate,
// never past a share of the land of the map. A level that does not eat is full grown and keeps the limit of its level.
static int Vein_Limit(VeinholeMonsterClass const * monster)
{
	int limit = Rules_For(Veinhole_Level(monster)).MaxGrowth;
	if (limit <= 0) {
		return(limit);
	}
	if (General.FoodPerVein > 0 && Rules_For(Veinhole_Level(monster)).EatsTiberium && !Rules_For(Veinhole_Level(monster)).EatsToLimit) {
		VeinholeData const * data = Monsters().Find(monster);
		limit += data != nullptr ? data->Grown / General.FoodPerVein : 0;
	}
	limit = std::min(limit, std::max(1, Rule->MaxVeinholeGrowth - 100));
	if (General.MaxShare > 0) {
		limit = std::min(limit, std::max(1, Land_Cells() * General.MaxShare / 100));
	}
	return(limit);
}


bool Veinhole_May_Grow(VeinholeMonsterClass const * monster)
{
	if (!Veinhole_Extension()) {
		return(monster->GrowthCount <= Rule->MaxVeinholeGrowth - 40 && monster->VeinCount <= Rule->MaxVeinholeGrowth - 100);
	}
	if (Is_Closed(monster)) {
		return(false);
	}
	int const limit = Vein_Limit(monster);
	if (limit <= 0) {
		return(monster->GrowthCount <= Rule->MaxVeinholeGrowth - 40 && monster->VeinCount <= Rule->MaxVeinholeGrowth - 100);
	}
	// Each monster keeps to its own limit, even where its veins touch another monster's.
	return(monster->VeinCount < limit);
}


int Veinhole_Queue_Limit(VeinholeMonsterClass const * monster)
{
	if (!Veinhole_Extension()) {
		return(Rule->MaxVeinholeGrowth);
	}
	int const limit = Vein_Limit(monster);
	// The queue also holds cells that never mature, so it needs room beyond the vein limit itself.
	return(limit <= 0 ? Rule->MaxVeinholeGrowth : std::min(limit * 2, Rule->MaxVeinholeGrowth));
}


static double Char_Level(Cell const & cell);

// A unit made of Tiberium: one that Tiberium heals or cannot hurt. A harvester's sealed hold does not make it one.
static bool Is_Tiberium_Unit(TechnoClass const * victim)
{
	if (victim == nullptr) {
		return(false);
	}
	if (victim->TClass->IsTiberiumHeal || victim->Has_Ability(ABILITY_TIBERIUM_HEAL) || victim->Has_Ability(ABILITY_TIBERIUM_PROOF)) {
		return(true);
	}
	return(victim->RTTI == RTTI_INFANTRY && ((InfantryClass const *)victim)->Class->IsTiberiumProof);
}


// The monster whose veins or body lie under the cell, and whether the cell is in the zone around its body.
static VeinholeMonsterClass const * Hunter_At(Cell const & cell, bool & in_zone)
{
	VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	if (owner == nullptr) {
		for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
			VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[index];
			if (abs(cell.X - monster->CellID.X) <= 1 && abs(cell.Y - monster->CellID.Y) <= 1) {
				owner = monster;
			}
		}
	}
	int const radius = owner != nullptr ? Rules_For(Veinhole_Level(owner)).ZoneRadius : 0;
	in_zone = owner != nullptr && abs(cell.X - owner->CellID.X) <= radius && abs(cell.Y - owner->CellID.Y) <= radius;
	return(owner != nullptr && !owner->IsDead && owner->Strength > 0 ? owner : nullptr);
}


// Units made of Tiberium are prey on all the veins; around the body every soldier is food.
static bool Is_Zone_Vehicle(TechnoClass const * victim, bool in_zone, VeinholeLevelRules const & rules)
{
	return(victim != nullptr && in_zone && rules.ZoneVehicleDamage > 0 && victim->RTTI == RTTI_UNIT && victim->TClass->Armor != ARMOR_STEEL);
}


static bool Is_Prey(TechnoClass const * victim, bool in_zone, VeinholeLevelRules const & rules)
{
	if (victim == nullptr) {
		return(false);
	}
	return(Is_Tiberium_Unit(victim) || (in_zone && rules.ZoneDamage > 0 && victim->RTTI == RTTI_INFANTRY));
}


// What one strike drains from a unit made of Tiberium: away from the body it bites seldom and stops short of killing;
// in the zone around the body it drains to death.
static int Absorb_Bite(VeinholeLevelRules const & rules, TechnoClass const * victim, bool in_zone)
{
	if (victim == nullptr) {
		return(0);
	}
	if (in_zone && rules.ZoneDamage > 0) {
		return(std::min(rules.ZoneDamage, victim->Strength));
	}
	if (rules.AbsorbDamage <= 0) {
		return(0);
	}
	if (rules.AbsorbEvery > 1 && (Frame / 2) % rules.AbsorbEvery != 0) {
		return(0);
	}
	int const floor = victim->TClass->MaxStrength * rules.AbsorbFloor / 100;
	return(std::max(0, std::min(rules.AbsorbDamage, victim->Strength - floor)));
}


bool Veinhole_Provokes_At(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(true);
	}
	VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	if (owner == nullptr) {
		owner = VeinholeMonsterClass::Get_Monster_At(cell);
	}
	return(owner == nullptr || Rules_For(Veinhole_Level(owner)).Provokes);
}


int Veinhole_Vein_Damage(Cell const & cell, TechnoClass const * victim, int original)
{
	if (!Veinhole_Extension()) {
		return(original);
	}
	VeinholeMonsterClass const * closed_owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	if (closed_owner != nullptr && Is_Closed(closed_owner)) {
		return(0);
	}
	// Veins charred by a firestorm wall are dead.
	if (Char_Level(cell) > 0.3) {
		return(0);
	}
	// The first two levels draw units made of Tiberium into themselves, and soldiers near the body; the last level leaves them be.
	{
		bool in_zone = false;
		VeinholeMonsterClass const * eater = Hunter_At(cell, in_zone);
		if (eater != nullptr && Is_Zone_Vehicle(victim, in_zone, Rules_For(Veinhole_Level(eater)))) {
			return(Rules_For(Veinhole_Level(eater)).ZoneVehicleDamage);
		}
		if (eater != nullptr && Is_Prey(victim, in_zone, Rules_For(Veinhole_Level(eater)))) {
			return(Absorb_Bite(Rules_For(Veinhole_Level(eater)), victim, in_zone));
		}
		if (Is_Tiberium_Unit(victim)) {
			return(0);
		}
	}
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


bool Veinhole_Grow_Under(VeinholeMonsterClass * monster, Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (monster == nullptr || monster->IsDead || !Map.In_Local_Radar(cell) || (!General.VeinsTouchTiberium && !Veinhole_Is_Vein_Track(Map[cell]))) {
		return(false);
	}
	int const packed = Pack_Cell(cell);
	auto const found = Under().find(packed);
	if (found != Under().end()) {
		return(found->second == Pack_Cell(monster->CellID));
	}
	// Veins under Tiberium do not count toward the monster's limit, so whole fields can be covered.
	if (!Veinhole_May_Grow_Under(cell) || Is_Closed(monster)) {
		return(false);
	}
	Under()[packed] = Pack_Cell(monster->CellID);
	int const index = Map_Cell_Index(cell);
	if (monster->GrowthState != nullptr && index >= 0 && index < Map_Cell_Count()) {
		monster->GrowthState[index] = true;
	}
	if (Rules_For(Veinhole_Level(monster)).EatsTiberium && !Veinhole_Is_Vein_Track(Map[cell])) {
		VeinholeData & data = Monsters().Fetch(monster);
		if (std::find(data.FeedCells.begin(), data.FeedCells.end(), packed) == data.FeedCells.end()) {
			data.FeedCells.push_back(packed);
		}
	}
	Dirty_Cell(cell);
	return(true);
}


void Veinhole_Vein_Matured(VeinholeMonsterClass * monster, Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return;
	}
	// With veins under Tiberium the monster feeds on the cells its veins have grown under.
	if (General.VeinsTouchTiberium) {
		return;
	}
	if (Rules_For(Veinhole_Level(monster)).EatsTiberium) {
		Note_Tiberium_Near(Monsters().Fetch(monster), cell);
	}
}


static void Scan_Start_Veins(VeinholeMonsterClass * monster, VeinholeData & data)
{
	data.Scanned = true;
	if (monster->GrowthState == nullptr || General.VeinsTouchTiberium) {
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


// Eats one bail from the fullest cell on the list, so every crystal of a field shrinks evenly as if sucked
// from below; a cell eaten bare opens to the veins.
static bool Is_Ground_Target(TechnoClass const * techno);


// The body is no vein, so the veins never strike there; units of Tiberium standing on it are drained all the same.
// A monster that no longer eats Tiberium grows on the worth of what it kills instead.
static void Feed_On_Kill(VeinholeMonsterClass * monster, int cost)
{
	if (monster == nullptr || cost <= 0 || Rules_For(Veinhole_Level(monster)).EatsTiberium) {
		return;
	}
	Monsters().Fetch(monster).Food += cost;
}


static void Drain_Body(VeinholeMonsterClass * monster, VeinholeLevelRules const & rules)
{
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			Cell const cell = monster->CellID + Cell(x, y);
			if (!Map.In_Radar(cell)) {
				continue;
			}
			for (ObjectClass * object = Map[cell].Cell_Occupier(); object != nullptr; ) {
				ObjectClass * next = object->Next;
				TechnoClass * techno = object->Is_Techno() ? (TechnoClass *)object : nullptr;
				if (techno != nullptr && Is_Ground_Target(techno) && Is_Prey(techno, true, rules)) {
					int bite = Absorb_Bite(rules, techno, true);
					if (bite > 0) {
						int const cost = techno->TClass->Raw_Cost();
						Veinhole_Drained(monster->CellID, techno, bite);
						if (techno->Take_Damage(bite, 0, Rule->VeinholeWarhead) == RESULT_DESTROYED) {
							Feed_On_Kill(monster, cost);
						}
					}
				}
				object = next;
			}
		}
	}
}


// The frame each unit was last pulled a cell towards a monster; only compared, never followed, and not saved.
// Never freed: objects deleted while the program exits still remove themselves from it.
static std::unordered_map<FootClass const *, std::pair<int, int>> & Pulled(void)
{
	static auto * const table = new std::unordered_map<FootClass const *, std::pair<int, int>>;
	return(*table);
}


// Whether the unit is being dragged a cell towards a monster just now.
static bool Is_Dragged(FootClass const * foot)
{
	auto const found = Pulled().find(foot);
	return(found != Pulled().end() && foot->NavCom == &Map[Unpack(found->second.second)] && Frame - found->second.first < TICKS_PER_SECOND * 10);
}


static void Pull_Prey(VeinholeMonsterClass * monster)
{
	int const every = Rules_For(Veinhole_Level(monster)).PullSeconds * TICKS_PER_SECOND;
	if (Frame % TICKS_PER_SECOND == 0) {
		for (auto it = Pulled().begin(); it != Pulled().end(); ) {
			it = Frame - it->second.first > TICKS_PER_MINUTE ? Pulled().erase(it) : std::next(it);
		}
	}
	auto pull = [monster, every](FootClass * foot) {
		if (foot->IsInLimbo || foot->Strength <= 0 || foot->HeightAGL > 5 || foot->NavCom != nullptr || !Is_Tiberium_Unit(foot)) {
			return;
		}
		// Each unit keeps its own beat, so a step that took long to walk does not wait for the next round number.
		auto const last = Pulled().find(foot);
		if (last != Pulled().end() && Frame - last->second.first < every) {
			return;
		}
		bool in_zone = false;
		Cell const cell = foot->Get_Cell();
		if (Hunter_At(cell, in_zone) != monster || in_zone) {
			return;
		}
		Cell const step((short)(cell.X + (monster->CellID.X > cell.X) - (monster->CellID.X < cell.X)),
			(short)(cell.Y + (monster->CellID.Y > cell.Y) - (monster->CellID.Y < cell.Y)));
		foot->Assign_Mission(MISSION_MOVE);
		foot->Assign_Destination(&Map[step]);
		Pulled()[foot] = std::make_pair(Frame, Pack_Cell(step));
		DebugString("VEINHOLE f=%d pulls %s to %d,%d\n", Frame, (char const *)foot->TClass->IniName, step.X, step.Y);
	};
	for (int index = 0; index < Infantry.Count(); index++) {
		pull(Infantry[index]);
	}
	for (int index = 0; index < Units.Count(); index++) {
		pull(Units[index]);
	}
}


static TiberiumType Red_Tiberium(void);


static void Feed(VeinholeMonsterClass * monster, VeinholeData & data)
{
	// A level that eats only up to its limit stops once its veins fill it.
	if (Rules_For(data.Level).EatsToLimit && monster->VeinCount >= Vein_Limit(monster)) {
		return;
	}
	data.FeedCells.erase(std::remove_if(data.FeedCells.begin(), data.FeedCells.end(), [](int packed) {
		return(Map[Unpack(packed)].Tiberium_Type_Here() == TIBERIUM_NONE);
	}), data.FeedCells.end());
	// The last level leaves common Tiberium to turn red and feeds only on the red it made.
	bool const only_red = Rules_For(data.Level).EatsOnlyRed;
	auto fullest = data.FeedCells.end();
	for (auto entry = data.FeedCells.begin(); entry != data.FeedCells.end(); ++entry) {
		if (only_red && Map[Unpack(*entry)].Tiberium_Type_Here() != Red_Tiberium()) {
			continue;
		}
		if (fullest == data.FeedCells.end() || Map[Unpack(*entry)].OverlayData > Map[Unpack(*fullest)].OverlayData) {
			fullest = entry;
		}
	}
	if (fullest == data.FeedCells.end()) {
		return;
	}
	Cell const cell = Unpack(*fullest);
	CellClass & cellptr = Map[cell];
	TiberiumType const type = cellptr.Tiberium_Type_Here();
	data.Food += Tiberiums[type]->CreditValue;
	data.Grown += Tiberiums[type]->CreditValue;
	data.FeedFrom = Pack_Cell(cell);
	data.FeedType = type;
	data.FeedUntil = Frame + General.FeedRate + TICKS_PER_SECOND * 2;
	cellptr.Reduce_Tiberium(1);
	if (cellptr.Tiberium_Type_Here() == TIBERIUM_NONE) {
		data.FeedCells.erase(fullest);
		monster->Queue_Growth_At(cell);
		for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
			monster->Queue_Growth_At(::Adjacent_Cell(cell, (FacingType)facing));
		}
	}
}


static void Promote(VeinholeMonsterClass * monster, VeinholeData & data)
{
	VeinholeLevelRules const & rules = Rules_For(data.Level);
	if (data.Level >= LEVEL_COUNT || rules.PromoteFood <= 0 || data.Food < rules.PromoteFood) {
		return;
	}
	if (Session.Type != GAME_NORMAL && data.Level >= General.SkirmishTopLevel) {
		return;
	}
	// The veins must cover enough land for a while on end; cutting them back starts the wait again.
	if (rules.PromoteVeins > 0 && monster->VeinCount < rules.PromoteVeins) {
		data.VeinsFrame = -1;
		return;
	}
	if (rules.PromoteVeins > 0 && data.VeinsFrame < 0) {
		data.VeinsFrame = Frame;
	}
	if (Frame - data.LevelFrame < rules.PromoteMinutes * TICKS_PER_MINUTE) {
		return;
	}
	if (rules.PromoteVeins > 0 && Frame - data.VeinsFrame < rules.PromoteVeinsSeconds * TICKS_PER_SECOND) {
		return;
	}
	if (monster->Strength * 100 < Veinhole_Type(monster)->MaxStrength * rules.PromoteHealth) {
		return;
	}
	Veinhole_Set_Level(monster, data.Level + 1);
	DebugString("VEINHOLE %d,%d rose to level %d\n", monster->CellID.X, monster->CellID.Y, Veinhole_Level(monster));
	if (PlayerPtr == NULL || !Map[monster->CellID].IsMapped[PlayerPtr]) {
		return;
	}
	Session.Messages.Add_Message(NULL, 0, "Veinhole growth detected.", PlayerPtr != NULL ? PlayerPtr->Scheme : 0,
		TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), 1200);
	Submit_Radar_Event(RADAREVENT_ENEMY_SENSED, monster->CellID);
}


static ParticleTypeClass * Gas_Type(char const * name)
{
	ParticleType type = ParticleTypeClass::From_Name(name);
	if (type == PARTICLE_NONE) {
		type = ParticleTypeClass::From_Name("GasCloudM1");
	}
	if (type == PARTICLE_NONE) {
		return(nullptr);
	}
	ParticleTypeClass * ptype = ParticleTypes[type];
	// A mod image lying loose beside the game is not in the mix cache the type looked in.
	if (ptype->ImageData == nullptr) {
		char file[260];
		_makepath(file, NULL, NULL, ptype->GraphicName, ".SHP");
		ShapeSet const * image = (ShapeSet const *)Load_Shape(file);
		if (image != nullptr) {
			ptype->ImageData = image;
			ptype->MaxSize = std::max({image->Get_Width(), image->Get_Height(), 8});
		}
	}
	return(ptype);
}


// The small pore spurt has its foot at the gas coordinate and rises nowhere, so its cloud stays at knee height.
static void Spawn_Gas(Coord const & coord, int drift, bool pore = false)
{
	ParticleTypeClass * type = Gas_Type(pore ? "GasPoreM1" : "GasCloudM1");
	if (type == nullptr || GasSystem == nullptr) {
		return;
	}
	ParticleClass * particle = GasSystem->Spawn_Particle(type, coord);
	if (particle == nullptr) {
		return;
	}
	double const angle = (Scen->RandomNumber() % 360) * DEG_TO_RAD(1);
	particle->GasDrift.Z = pore ? 0 : 4;
	particle->GasDrift.X = DetMath::cos(angle) * drift;
	particle->GasDrift.Y = DetMath::sin(angle) * drift;
}


static bool Is_Ground_Target(TechnoClass const * techno)
{
	return(techno != nullptr && !techno->IsInLimbo && techno->Strength > 0 && techno->HeightAGL < 64
		&& (techno->RTTI == RTTI_UNIT || techno->RTTI == RTTI_INFANTRY));
}


// Calls the action for every ground unit and soldier standing on veins in the zone around the monster's body.
template<typename Action>
static void For_Each_On_Zone_Veins(VeinholeMonsterClass const * monster, Action action)
{
	int const radius = Rules_For(Veinhole_Level(monster)).ZoneRadius;
	for (int y = -radius; y <= radius; y++) {
		for (int x = -radius; x <= radius; x++) {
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
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (Is_Closed(monster)) {
		return(true);
	}
	int const level = Veinhole_Level(monster);
	if (Rules_For(level).PoreGas) {
		For_Each_On_Zone_Veins(monster, [](TechnoClass * techno) {
			// Healing gas would undo the draining; a unit the veins feed on gets none.
			if (Veinhole_Absorbs(techno->Get_Cell(), techno)) {
				return;
			}
			// Aimed at the lower part of the unit's cell, a little above its bottom corner.
			Coord coord = Coord(techno->Get_Cell(), 0);
			coord.X += 75;
			coord.Y += 75;
			// The pore image draws its foot 17 pixels below the gas point, which sits as high so its cloud clears the ground.
			coord.Z = Map.Get_Height_GL(coord) + LEVEL_LEPTON_H * 17 / LEVEL_PIXEL_H;
			Spawn_Gas(coord, 0, true);
		});
		return(true);
	}
	// The tentacled mouth never raises the spout to spit.
	return(Rules_For(level).MouthTentacles);
}


void Veinhole_Death_Gas(VeinholeMonsterClass * monster)
{
	if (!Veinhole_Extension()) {
		return;
	}
	VeinholeLevelRules const & rules = Rules_For(Veinhole_Level(monster));
	int const span = rules.DeathGasRadius * 2 + 1;
	for (int index = 0; index < rules.DeathGas; index++) {
		Cell const cell = monster->CellID + Cell(Scen->RandomNumber() % span - rules.DeathGasRadius, Scen->RandomNumber() % span - rules.DeathGasRadius);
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


static bool Is_Held(TechnoClass const * techno);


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


// Ground distance in leptons from the middle of the monster's cell to the object.
static int Reach_Distance(VeinholeMonsterClass const * monster, ObjectClass const * object)
{
	Coord const at = object->Center_Coord();
	double const dx = at.X - (monster->CellID.X * 256 + 128);
	double const dy = at.Y - (monster->CellID.Y * 256 + 128);
	return((int)std::sqrt(dx * dx + dy * dy));
}


static int Tentacle_Range(VeinholeMonsterClass const * monster)
{
	int const range = Rules_For(Veinhole_Level(monster)).TentacleRange;
	return(range >= 0 ? range : General.TentacleRange);
}


static int Tentacle_Count(VeinholeMonsterClass const * monster)
{
	int const count = Rules_For(Veinhole_Level(monster)).TentacleCount;
	return(count >= 0 ? count : General.TentacleCount);
}


static bool Can_Grab(VeinholeMonsterClass const * monster, InfantryClass const * soldier)
{
	if (!Is_Ground_Target(soldier)) {
		return(false);
	}
	return(Reach_Distance(monster, soldier) <= Tentacle_Range(monster) * 256 + 128 && !Is_Held(soldier));
}


// Ground vehicles within reach: light ones are dragged into the mouth, heavy ones into the gas zone; aircraft are out of reach.
static bool Can_Crush(VeinholeMonsterClass const * monster, UnitClass const * unit)
{
	if (!Is_Ground_Target(unit) || unit->HeightAGL > 5 || Is_Wreck(unit) || Reach_Distance(monster, unit) > Tentacle_Range(monster) * 256 + 128) {
		return(false);
	}
	return(!Is_Held(unit));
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
	VeinholeCrush * free_crush = nullptr;
	for (VeinholeCrush & crush : data.Crushes) {
		if (crush.Victim != nullptr) {
			busy++;
		} else if (free_crush == nullptr) {
			free_crush = &crush;
		}
	}
	if (busy >= Tentacle_Count(monster)) {
		return;
	}
	UnitClass * best_unit = nullptr;
	int best_unit_distance = 0;
	for (int index = 0; free_crush != nullptr && index < Units.Count(); index++) {
		UnitClass * unit = Units[index];
		if (!Can_Crush(monster, unit)) {
			continue;
		}
		int const distance = monster->Distance(unit);
		if (best_unit == nullptr || distance < best_unit_distance) {
			best_unit = unit;
			best_unit_distance = distance;
		}
	}
	InfantryClass * best = nullptr;
	int best_distance = 0;
	bool best_held = false;
	for (int index = 0; index < Infantry.Count(); index++) {
		InfantryClass * soldier = Infantry[index];
		if (!Can_Grab(monster, soldier)) {
			continue;
		}
		// A soldier the zone already holds still is taken before any free one.
		bool const held = Veinhole_Speed_Percent(soldier) == 0;
		int const distance = monster->Distance(soldier);
		if (best == nullptr || (held && !best_held) || (held == best_held && distance < best_distance)) {
			best = soldier;
			best_distance = distance;
			best_held = held;
		}
	}
	if (best_unit != nullptr && (best == nullptr || free_grab == nullptr)) {
		free_crush->Victim = best_unit;
		free_crush->Start = Frame;
		data.NextGrab = Frame + General.TentacleRate;
		DebugString("VEINHOLE f=%d %d,%d crushes %s at %d\n", Frame, monster->CellID.X, monster->CellID.Y, (char const *)best_unit->Class->IniName, Reach_Distance(monster, best_unit));
		return;
	}
	if (best == nullptr || free_grab == nullptr) {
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
	DebugString("VEINHOLE %d,%d grabs %s held=%d\n", monster->CellID.X, monster->CellID.Y, (char const *)best->Class->IniName, (int)best_held);
}


static bool Is_Held(TechnoClass const * techno)
{
	bool held = false;
	Monsters().For_Each([techno, &held](AbstractClass *, VeinholeData & data) {
		for (int index = 0; index < MAX_GRABS; index++) {
			held = held || data.Grabs[index].Victim == techno || data.Crushes[index].Victim == techno || data.Stabs[index].Victim == techno;
		}
	});
	return(held);
}


static BuildingClass * Raise_Stab_Body(VeinholeMonsterClass const * monster, TechnoClass const * target, int egg);


// Lets a red tentacle sink, taking away the building at its root.
static void End_Stab(VeinholeStab & stab)
{
	BuildingClass * body = stab.Body;
	stab = VeinholeStab();
	if (body != nullptr) {
		if (!body->IsInLimbo) {
			body->Limbo();
		}
		delete body;
	}
}


static void Start_Stab(VeinholeMonsterClass * monster)
{
	VeinholeLevelRules const & rules = Rules_For(Veinhole_Level(monster));
	VeinholeData & data = Monsters().Fetch(monster);
	if (rules.RedTentacles <= 0 || Frame < data.NextStab) {
		return;
	}
	VeinholeStab * free_stab = nullptr;
	for (int index = 0; index < rules.RedTentacles && index < MAX_GRABS; index++) {
		if (data.Stabs[index].Victim == nullptr && data.Stabs[index].Body == nullptr && Frame >= data.StabRegrow[index]) {
			free_stab = &data.Stabs[index];
			break;
		}
	}
	if (free_stab == nullptr) {
		return;
	}
	int const reach = rules.RedTentacleRange * 256 + 128;
	TechnoClass * best = nullptr;
	int best_distance = 0;
	int best_egg = -1;
	// The same tentacles rise round an egg of this monster that was hit a short while ago.
	std::vector<int> guarded;
	for (VeinholeEgg const & egg : Eggs()) {
		if (egg.Mother == monster && egg.Object != nullptr && Frame - egg.Alarm <= General.EggGuardSeconds * TICKS_PER_SECOND) {
			guarded.push_back(egg.Center);
		}
	}
	int const guard = General.EggGuardRange * 256 + 128;
	auto consider = [&](TechnoClass * techno) {
		if (techno->IsInLimbo || techno->Strength <= 0 || !Is_Ground_Target(techno) || techno->HeightAGL > 5
			|| (techno->RTTI == RTTI_UNIT && Is_Wreck((UnitClass const *)techno))) {
			return;
		}
		int distance = Reach_Distance(monster, techno);
		int from = -1;
		if (distance > reach) {
			distance = 1 << 30;
			Coord const at = techno->Center_Coord();
			for (int center : guarded) {
				Cell const cell = Unpack_Cell(center);
				double const dx = at.X - (cell.X * 256 + 128);
				double const dy = at.Y - (cell.Y * 256 + 128);
				int const gap = (int)std::sqrt(dx * dx + dy * dy);
				if (gap <= guard && gap < distance) {
					distance = gap;
					from = center;
				}
			}
			if (from < 0) {
				return;
			}
		}
		if ((best != nullptr && distance >= best_distance) || Is_Held(techno)) {
			return;
		}
		best = techno;
		best_distance = distance;
		best_egg = from;
	};
	for (int index = 0; index < Infantry.Count(); index++) {
		consider(Infantry[index]);
	}
	for (int index = 0; index < Units.Count(); index++) {
		consider(Units[index]);
	}
	if (best == nullptr) {
		return;
	}
	free_stab->Victim = best;
	free_stab->Start = Frame;
	free_stab->Egg = best_egg;
	free_stab->Body = Raise_Stab_Body(monster, best, best_egg);
	data.NextStab = Frame + General.TentacleRate;
	DebugString("VEINHOLE f=%d %d,%d stabs %s at %d%s, tentacle %d%s\n", Frame, monster->CellID.X, monster->CellID.Y, (char const *)best->TClass->IniName, best_distance,
		best_egg >= 0 ? " by the egg" : "", int(free_stab - data.Stabs), free_stab->Body != nullptr ? "" : " (no root)");
}


// Seconds a red tentacle needs to kill a target of full strength: soldiers fast, heavy armor slowly.
static int Stab_Damage(TechnoClass const * techno)
{
	int const full = std::max(1, techno->TClass->MaxStrength);
	switch (techno->TClass->Armor) {
		case ARMOR_NONE:
			return(std::max(1, full / 2));
		case ARMOR_STEEL:
			return(30);
		default:
			return(std::max(1, full / 6));
	}
}


static void Run_Stabs(VeinholeMonsterClass * monster)
{
	for (int index = 0; index < MAX_GRABS; index++) {
		VeinholeStab & stab = Monsters().Fetch(monster).Stabs[index];
		TechnoClass * techno = stab.Victim;
		if (techno == nullptr) {
			// A tentacle whose prey left the game sinks here, outside the removal of that prey.
			if (stab.Body != nullptr) {
				End_Stab(stab);
			}
			continue;
		}
		// A vehicle left as a wreck is no longer a target.
		if (techno->IsInLimbo || techno->Strength <= 0 || (techno->RTTI == RTTI_UNIT && Is_Wreck((UnitClass const *)techno))) {
			End_Stab(stab);
			continue;
		}
		// A tentacle that rose to guard an egg sinks back once the egg is gone.
		if (stab.Egg >= 0 && std::none_of(Eggs().begin(), Eggs().end(), [&stab](VeinholeEgg const & egg) { return(egg.Center == stab.Egg && egg.Object != nullptr); })) {
			End_Stab(stab);
			continue;
		}
		// Pinned: it neither moves nor fires while the tentacle is in it.
		techno->Assign_Target(nullptr);
		if (techno->Is_Foot()) {
			((FootClass *)techno)->Assign_Destination(nullptr);
			((FootClass *)techno)->Stop_Driver();
		}
		int const age = Frame - stab.Start;
		if (age >= GRAB_REACH && (age - GRAB_REACH) % TICKS_PER_SECOND == 0) {
			int damage = Stab_Damage(techno);
			techno->Take_Damage(damage, 0, Rule->VeinholeWarhead);
		}
	}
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
			Feed_On_Kill(monster, soldier->Class->Raw_Cost());
			grab = VeinholeGrab();
			// Counts the swallowed soldier as lost, so scores and mission triggers see its death.
			soldier->Record_The_Kill(nullptr);
			delete soldier;
			int const full = Veinhole_Type(monster)->MaxStrength;
			monster->Strength = std::min(full, monster->Strength + strength * General.KillHeal / 100);
		}
	}
	for (int index = 0; index < MAX_GRABS; index++) {
		VeinholeCrush & crush = Monsters().Fetch(monster).Crushes[index];
		UnitClass * unit = crush.Victim;
		if (unit == nullptr) {
			continue;
		}
		if (unit->IsInLimbo || unit->Strength <= 0 || Is_Wreck(unit)) {
			crush = VeinholeCrush();
			continue;
		}
		int const age = Frame - crush.Start;
		bool const heavy = unit->Class->Armor == ARMOR_STEEL;
		bool in_zone = false;
		bool const zone = Hunter_At(unit->Get_Cell(), in_zone) == monster && in_zone;
		int const distance = Reach_Distance(monster, unit);
		// A light vehicle that reaches the mouth is bitten through and eaten, leaving no wreck.
		if (!heavy && age >= GRAB_REACH && (distance <= 384 || (age > TICKS_PER_MINUTE && distance <= 3 * 256))) {
			int const strength = unit->Class->MaxStrength;
			Feed_On_Kill(monster, unit->Class->Raw_Cost());
			crush = VeinholeCrush();
			DebugString("VEINHOLE f=%d %d,%d eats %s\n", Frame, monster->CellID.X, monster->CellID.Y, (char const *)unit->Class->IniName);
			unit->Record_The_Kill(nullptr);
			unit->Limbo();
			delete unit;
			int const full = Veinhole_Type(monster)->MaxStrength;
			monster->Strength = std::min(full, monster->Strength + strength * General.KillHeal / 100);
			continue;
		}
		// A light vehicle is dragged without firing; a heavy one keeps its guns.
		if (!heavy) {
			unit->Assign_Target(nullptr);
		}
		auto const pulled = Pulled().find(unit);
		bool const stepping = pulled != Pulled().end() && unit->NavCom == &Map[Unpack(pulled->second.second)];
		if (age < GRAB_REACH || (heavy && zone)) {
			unit->Assign_Destination(nullptr);
			unit->Stop_Driver();
		} else if ((age - GRAB_REACH) % ((heavy ? 6 : 3) * TICKS_PER_SECOND) == 0) {
			Cell const cell = unit->Get_Cell();
			Cell const step((short)(cell.X + (monster->CellID.X > cell.X) - (monster->CellID.X < cell.X)),
				(short)(cell.Y + (monster->CellID.Y > cell.Y) - (monster->CellID.Y < cell.Y)));
			unit->Assign_Mission(MISSION_MOVE);
			unit->Assign_Destination(&Map[step]);
			Pulled()[unit] = std::make_pair(Frame, Pack_Cell(step));
		} else if (!stepping && unit->NavCom != nullptr) {
			// Orders of its owner do not free it; only the pull moves it.
			unit->Assign_Destination(nullptr);
			unit->Stop_Driver();
		}
		if (age >= GRAB_REACH && (age - GRAB_REACH) % TICKS_PER_SECOND == 0 && General.CrushDamage > 0) {
			int damage = General.CrushDamage;
			unit->Take_Damage(damage, 0, Rule->VeinholeWarhead);
		}
	}
}


void Veinhole_AI(VeinholeMonsterClass * monster)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (monster->DesiredState == VeinholeMonsterClass::DYING || monster->CurrentState == VeinholeMonsterClass::DYING) {
		VeinholeData * data = Monsters().Find(monster);
		if (data != nullptr) {
			if (data->DyingSince < 0) {
				data->DyingSince = Frame;
			}
			if (!data->DeathGasOut && Frame - data->DyingSince >= DEATH_BURST) {
				data->DeathGasOut = true;
				Veinhole_Death_Gas(monster);
			}
		}
		return;
	}
	if (Is_Closed(monster)) {
		// A closed monster keeps its mouth shut and does nothing but hold what its tentacles already caught.
		monster->LogicTimer = 0;
		monster->DesiredState = VeinholeMonsterClass::IDLE;
		for (VeinholeCrush & crush : Monsters().Fetch(monster).Crushes) {
			crush = VeinholeCrush();
		}
		for (VeinholeStab & stab : Monsters().Fetch(monster).Stabs) {
			End_Stab(stab);
		}
		Run_Grabs(monster);
		return;
	}
	if (Tentacle_Count(monster) > 0) {
		Start_Grab(monster);
	}
	Start_Stab(monster);
	Run_Stabs(monster);
	if (Rules_For(Veinhole_Level(monster)).HoldSeconds > 0) {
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
			data.NextFeed = Frame + (rules.FeedRate > 0 ? rules.FeedRate : General.FeedRate);
			Feed(monster, data);
		}
	}
	if ((rules.AbsorbDamage > 0 || rules.ZoneDamage > 0) && Frame % 2 == 0) {
		Drain_Body(monster, rules);
	}
	if (rules.PullSeconds > 0) {
		Pull_Prey(monster);
	}
	Promote(monster, data);

	int const full = Veinhole_Type(monster)->MaxStrength;
	if (General.HealRate > 0 && monster->Strength > 0 && monster->Strength < full && Frame >= data.NextHeal) {
		data.NextHeal = Frame + General.HealRate;
		monster->Strength = std::min(full, monster->Strength + std::max(1, full / 100));
	}
}


bool Veinhole_Absorbs(Cell const & cell, TechnoClass const * victim)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	bool in_zone = false;
	VeinholeMonsterClass const * owner = Hunter_At(cell, in_zone);
	if (owner == nullptr) {
		return(false);
	}
	VeinholeLevelRules const & rules = Rules_For(Veinhole_Level(owner));
	if (Is_Zone_Vehicle(victim, in_zone, rules)) {
		return(true);
	}
	if (!Is_Tiberium_Unit(victim)) {
		return(false);
	}
	return(rules.AbsorbDamage > 0 || (in_zone && rules.ZoneDamage > 0));
}


int Veinhole_Speed_Percent(FootClass const * foot)
{
	if (!Veinhole_Extension()) {
		return(100);
	}
	if (foot == nullptr || foot->HeightAGL > 5) {
		return(100);
	}
	if (foot->RTTI == RTTI_UNIT && Is_Dragged(foot)) {
		return(100);
	}
	bool in_zone = false;
	VeinholeMonsterClass const * owner = Hunter_At(foot->Get_Cell(), in_zone);
	if (owner == nullptr || Is_Closed(owner)) {
		return(100);
	}
	VeinholeLevelRules const & rules = Rules_For(Veinhole_Level(owner));
	// Light vehicles wade through the zone as through mud.
	if (in_zone && foot->RTTI == RTTI_UNIT && foot->TClass->Armor != ARMOR_STEEL) {
		return(rules.ZoneVehicleSpeed);
	}
	if (!Is_Prey(foot, in_zone, rules)) {
		return(100);
	}
	// A unit the monster drags walks at its own pace; the veins do not slow the pull.
	if (!in_zone && Is_Dragged(foot)) {
		return(100);
	}
	if (in_zone && rules.HoldSeconds > 0) {
		int const cycle = (rules.HoldSeconds + rules.FreeSeconds) * TICKS_PER_SECOND;
		if (Frame % cycle < rules.HoldSeconds * TICKS_PER_SECOND) {
			return(0);
		}
	}
	return(Is_Tiberium_Unit(foot) ? rules.VeinSpeed : 100);
}


void Veinhole_Drained(Cell const & cell, TechnoClass const * victim, int damage)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (damage <= 0) {
		return;
	}
	bool in_zone = false;
	VeinholeMonsterClass * owner = const_cast<VeinholeMonsterClass *>(Hunter_At(cell, in_zone));
	if (owner == nullptr || !Is_Prey(victim, in_zone, Rules_For(Veinhole_Level(owner)))) {
		return;
	}
	// What the veins drain counts as Tiberium eaten, and the veins glow green on the way to the mouth.
	VeinholeData & data = Monsters().Fetch(owner);
	if (Rules_For(data.Level).EatsTiberium) {
		data.Food += damage;
	}
	data.Grown += damage;
	data.FeedFrom = Pack_Cell(cell);
	data.FeedType = TIBERIUM_RIPARIUS;
	data.FeedUntil = Frame + TICKS_PER_SECOND * 2;
	if (victim->Strength <= damage) {
		DebugString("VEINHOLE absorbed %s at %d,%d\n", victim->TClass->IniName, cell.X, cell.Y);
	}
}


void Veinhole_Killed_On_Veins(Cell const & cell, int victim_strength, int victim_cost)
{
	if (!Veinhole_Extension()) {
		return;
	}
	VeinholeMonsterClass * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
	if (owner == nullptr || owner->IsDead || owner->Strength <= 0) {
		return;
	}
	int const full = Veinhole_Type(owner)->MaxStrength;
	owner->Strength = std::min(full, owner->Strength + victim_strength * General.KillHeal / 100);
	Feed_On_Kill(owner, victim_cost);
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
	// The veins of a dead monster hold on until they wither, from the edge of the field back to the pit.
	return(VeinholeMonsterClass::Get_Vein_Owner_At(cell) != nullptr);
}


void Veinhole_Cut_Veins(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return;
	}
	auto const under = Under().find(Pack_Cell(cell));
	if (under != Under().end()) {
		VeinholeMonsterClass * owner = Under_Owner(under->second);
		Under().erase(under);
		Red_Progress().erase(Pack_Cell(cell));
		Veinhole_Vein_Reduced(cell);
		if (owner != nullptr) {
			owner->Requeue_Growth_At(cell);
		}
		Dirty_Cell(cell);
		return;
	}
	for (int pass = 0; pass < 8; pass++) {
		CellClass & cellptr = Map[cell];
		if (cellptr.Overlay != OVERLAY_VEINS || cellptr.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN) {
			return;
		}
		int const before = cellptr.OverlayData;
		cellptr.Reduce_Weed();
		if (cellptr.Overlay == OVERLAY_VEINS && cellptr.OverlayData == before) {
			return;
		}
	}
}


bool Veinhole_Refinery_Buys_Veins(BuildingClass const * building, TechnoClass const * from)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(General.VeinPrice > 0 && building->Class->IsRefinery && !building->Class->IsWeeder && from != nullptr
		&& from->RTTI == RTTI_UNIT && ((UnitClass const *)from)->Class->IsToVeinHarvest);
}


bool Veinhole_Sell_Veins(BuildingClass const * building, HouseClass * house, int amount)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (building == nullptr || !building->Class->IsRefinery || building->Class->IsWeeder || General.VeinPrice <= 0) {
		return(false);
	}
	house->Refund_Money(amount * General.VeinPrice, INCOME_HARVESTED);
	return(true);
}


static bool Touches_Red_Vein(Cell const & cell)
{
	for (int facing = FACING_FIRST; facing < FACING_COUNT; facing++) {
		Cell const adjacent = ::Adjacent_Cell(cell, (FacingType)facing);
		if (!Map.In_Radar(adjacent)) {
			continue;
		}
		CellClass const & cellptr = Map[adjacent];
		if (cellptr.Overlay != OVERLAY_VEINS || cellptr.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN) {
			continue;
		}
		VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Vein_Owner_At(adjacent);
		if (owner != nullptr && !owner->IsDead && Rules_For(Veinhole_Level(owner)).MakesRed) {
			return(true);
		}
	}
	return(false);
}


static bool Touches_Red_Tiberium(Cell const & cell)
{
	for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
		Cell const adjacent = ::Adjacent_Cell(cell, (FacingType)facing);
		if (Map.In_Radar(adjacent) && Map[adjacent].Tiberium_Type_Here() == General.RedTiberium) {
			return(true);
		}
	}
	return(false);
}


static std::vector<std::pair<int, int>> & Red_Timers(void)
{
	static std::vector<std::pair<int, int>> timers;
	return(timers);
}


static void Turn_Red(Cell const & cell)
{
	CellClass & cellptr = Map[cell];
	int const data = cellptr.OverlayData;
	cellptr.Reduce_Tiberium(data + 1);
	cellptr.Place_Tiberium(General.RedTiberium, std::min(data, Tiberiums[General.RedTiberium]->FrameCount - 1));
}


// Turns Tiberium next to full veins of the last level red, and lets red fields take over the fields they touch.
// The Tiberium types are read after [General], so the red one is looked up by name when it is first needed.
static TiberiumType Red_Tiberium(void)
{
	if (General.RedTiberium == TIBERIUM_NONE && !General.RedTiberiumName.empty()) {
		for (int index = 0; index < Tiberiums.Count(); index++) {
			if (_stricmp(Tiberiums[index]->IniName, General.RedTiberiumName.c_str()) == 0) {
				General.RedTiberium = (TiberiumType)index;
			}
		}
	}
	return(General.RedTiberium);
}


// Frames a crystal over the veins of the monster takes to turn red.
static int Red_Frames(VeinholeMonsterClass const * owner)
{
	int const seconds = owner != nullptr && Rules_For(Veinhole_Level(owner)).RedTime > 0 ? Rules_For(Veinhole_Level(owner)).RedTime : General.RedTime;
	return(std::max(1, seconds * TICKS_PER_SECOND));
}


// Turns the Tiberium over veins of the last level red, one cell at a time as the veins grow under the field.
static void Update_Red_Under(void)
{
	std::unordered_map<int, int> & progress = Red_Progress();
	for (auto const & entry : Under()) {
		VeinholeMonsterClass const * owner = Under_Owner(entry.second);
		int const limit = Red_Frames(owner);
		Cell const cell = Unpack_Cell(entry.first);
		TiberiumType const type = Map[cell].Tiberium_Type_Here();
		if (owner == nullptr || !Rules_For(Veinhole_Level(owner)).MakesRed || type == TIBERIUM_NONE || type == General.RedTiberium) {
			continue;
		}
		int & time = progress[entry.first];
		int const before = time * 24 / limit;
		time += ENTWINE_STEP;
		if (time >= limit) {
			// The last level digests a field by turning it red: the red is its own flesh, so it grows as if it had eaten it.
			Monsters().Fetch(owner).Grown += (Map[cell].OverlayData + 1) * Tiberiums[type]->CreditValue;
			DebugString("VEINHOLE f=%d red %d,%d after %d\n", Frame, cell.X, cell.Y, time);
			Turn_Red(cell);
			progress.erase(entry.first);
			Dirty_Cell(cell);
		} else if (time * 24 / limit != before) {
			Dirty_Cell(cell);
		}
	}
	for (auto entry = progress.begin(); entry != progress.end();) {
		if (Under().count(entry->first) == 0) {
			entry = progress.erase(entry);
		} else {
			++entry;
		}
	}
}


static void Update_Red_Tiberium(void)
{
	if (Red_Tiberium() == TIBERIUM_NONE) {
		return;
	}
	if (General.VeinsTouchTiberium) {
		Update_Red_Under();
		return;
	}
	bool any = false;
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[index];
		any = any || (!monster->IsDead && Rules_For(Veinhole_Level(monster)).MakesRed);
	}
	std::vector<std::pair<int, int>> & timers = Red_Timers();
	std::unordered_map<int, int> const earlier(timers.begin(), timers.end());
	std::vector<std::pair<int, int>> next;
	if (any) {
		Map.Reset_Iterator();
		for (CellClass * cellptr = Map.Iterate(); cellptr != nullptr; cellptr = Map.Iterate()) {
			TiberiumType const type = cellptr->Tiberium_Type_Here();
			if (type == TIBERIUM_NONE || type == General.RedTiberium) {
				continue;
			}
			Cell const cell = cellptr->CellID;
			int limit = 0;
			if (Touches_Red_Vein(cell)) {
				limit = General.RedTime * TICKS_PER_SECOND;
			} else if (Touches_Red_Tiberium(cell)) {
				limit = General.RedSpreadTime * TICKS_PER_SECOND;
			} else {
				continue;
			}
			auto const found = earlier.find(Pack(cell));
			int const time = ENTWINE_STEP + (found != earlier.end() ? found->second : 0);
			if (time >= limit) {
				Turn_Red(cell);
			} else {
				next.push_back({Pack(cell), time});
			}
		}
	}
	timers.swap(next);
}


// A full vein of a living monster of the last level, which new Tiberium may grow over.
static VeinholeMonsterClass * Red_Vein_Owner(CellClass const & cell)
{
	if (!General.VeinsTouchTiberium || Red_Tiberium() == TIBERIUM_NONE || cell.Overlay != OVERLAY_VEINS || cell.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN) {
		return(nullptr);
	}
	VeinholeMonsterClass * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell.CellID);
	return(owner != nullptr && !owner->IsDead && Rules_For(Veinhole_Level(owner)).MakesRed ? owner : nullptr);
}


bool Veinhole_Takes_Tiberium(CellClass const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(Red_Vein_Owner(cell) != nullptr);
}


TiberiumType Veinhole_Tiberium_Onto_Vein(CellClass & cell, TiberiumType type)
{
	if (!Veinhole_Extension()) {
		return(type);
	}
	VeinholeMonsterClass * owner = Red_Vein_Owner(cell);
	if (owner == nullptr) {
		return(type);
	}
	// The vein sinks under the new crystals, which grow red from the monster's flesh at once. It is counted again
	// when it comes back to the surface.
	if (cell.Overlay == OVERLAY_VEINS && cell.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN && owner->VeinCount > 0) {
		owner->VeinCount--;
	}
	cell.Overlay = OVERLAY_NONE;
	cell.OverlayData = 0;
	int const packed = Pack_Cell(cell.CellID);
	Under()[packed] = Pack_Cell(owner->CellID);
	int const index = Map_Cell_Index(cell.CellID);
	if (owner->GrowthState != nullptr && index >= 0 && index < Map_Cell_Count()) {
		owner->GrowthState[index] = true;
	}
	DebugString("VEINHOLE red grows over vein %d,%d\n", cell.CellID.X, cell.CellID.Y);
	return(General.RedTiberium);
}


bool Veinhole_Poisons_All(TiberiumType type)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(type != TIBERIUM_NONE && type == Red_Tiberium());
}


bool Veinhole_Shuns_Tiberium(CellClass const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(Veinhole_Poisons_All(cell.Tiberium_Type_Here()));
}


float Veinhole_Path_Penalty(CellClass const & cell, FootClass const * foot)
{
	if (!Veinhole_Extension()) {
		return(0);
	}
	if (foot == nullptr || foot->What_Am_I() != RTTI_INFANTRY || Red_Tiberium() == TIBERIUM_NONE) {
		return(0);
	}
	if (Veinhole_Shuns_Tiberium(cell)) {
		return(General.RedPathCost);
	}
	// Soldiers keep a cell away from a red field, unless the shorter way is worth the risk.
	for (int facing = FACING_FIRST; facing < FACING_COUNT; facing++) {
		Cell const adjacent = ::Adjacent_Cell(cell.CellID, (FacingType)facing);
		if (Map.In_Radar(adjacent) && Veinhole_Shuns_Tiberium(Map[adjacent])) {
			return(General.RedPathCost / 6);
		}
	}
	return(0);
}


bool Veinhole_Path_Blocks_Shortcut(CellClass const & cell, FootClass const * foot)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(foot != nullptr && foot->What_Am_I() == RTTI_INFANTRY && Veinhole_Shuns_Tiberium(cell));
}


bool Veinhole_Red_Between(Cell const & from, Cell const & to, FootClass const * foot)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (foot == nullptr || foot->What_Am_I() != RTTI_INFANTRY || Red_Tiberium() == TIBERIUM_NONE) {
		return(false);
	}
	int const x1 = std::min(from.X, to.X) - 3;
	int const x2 = std::max(from.X, to.X) + 3;
	int const y1 = std::min(from.Y, to.Y) - 3;
	int const y2 = std::max(from.Y, to.Y) + 3;
	// Long walks keep the fast corridor search; red fields are avoided on the last stretch near them.
	if (x2 - x1 > 64 || y2 - y1 > 64) {
		return(false);
	}
	for (int y = y1; y <= y2; y++) {
		for (int x = x1; x <= x2; x++) {
			Cell const cell{short(x), short(y)};
			if (Map.In_Radar(cell) && Veinhole_Shuns_Tiberium(Map[cell])) {
				return(true);
			}
		}
	}
	return(false);
}


bool Veinhole_Tree_Spreads_Red(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (Red_Tiberium() == TIBERIUM_NONE) {
		return(false);
	}
	if (!Touches_Red_Vein(cell)) {
		return(false);
	}
	FacingType const offset = (FacingType)(Scen->RandomNumber() % FACING_COUNT);
	TiberiumClass * red = Tiberiums[General.RedTiberium];
	for (int index = 0; index < FACING_COUNT; index++) {
		Cell const adjacent = ::Adjacent_Cell(cell, (FacingType)((index + offset) % FACING_COUNT));
		if (Map.In_Radar(adjacent) && Map[adjacent].Can_Tiberium_Germinate(red)) {
			Map[adjacent].Place_Tiberium(General.RedTiberium, 5);
			return(true);
		}
	}
	return(true);
}


static double Hash_Fraction(int a, int b, int c, int d);
static RGBClass Feed_Ramp(ColorScheme const * scheme, int index);
static bool Is_Vein_Orange(RGBClass const & rgb, bool mouth);


// A third of the growth of the last level shows red, in the same small pieces as its veins on the ground.
static bool Last_Level_Piece(int x, int y)
{
	return(Hash_Fraction(5, x >> 2, y >> 2, 0) < 0.3 && Hash_Fraction(6, x, y, 0) < 0.8);
}


static RGBClass Last_Level_Red(int red, int green, int blue)
{
	int const shade = (red + green + blue) / 3;
	return(Feed_Ramp(nullptr, std::clamp(16 + int(std::lround((1 - std::min(255.0, shade * 1.7) / 255) * 15)), 16, 28)));
}


static bool Last_Level_Owner(VeinholeMonsterClass const * owner)
{
	return(owner != nullptr && !owner->IsDead && Rules_For(Veinhole_Level(owner)).RedLook);
}

// Pixels of terrain objects drawn in this frame. The veins painted afterwards on the cells behind them leave these
// pixels alone, as the vein artwork itself would through the depth buffer.
struct DrawnTerrain
{
	Rect Area;
	std::vector<unsigned char> Mask;
};


static std::vector<DrawnTerrain> & Drawn_Terrain(void)
{
	static std::vector<DrawnTerrain> drawn;
	return(drawn);
}


bool Veinhole_Tree_Infested(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(Red_Tiberium() != TIBERIUM_NONE && Touches_Red_Vein(cell));
}


Rect Veinhole_Tree_Begin(Point2D const & drawpoint, int width, int height, Rect const & cliprect, std::vector<unsigned short> & before)
{
	if (!Veinhole_Extension()) {
		return(Rect());
	}
	before.clear();
	if (VeinholeMonsterClass::VeinholeMonsters.Count() == 0 || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2) {
		return(Rect(0, 0, 0, 0));
	}
	Point2D const center = drawpoint + TacticalRect.Top_Left();
	Rect const area = Intersect(Intersect(Rect(center.X - width / 2, center.Y - height / 2, width, height), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return(Rect(0, 0, 0, 0));
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return(Rect(0, 0, 0, 0));
	}
	int const stride = LogicalSurface->Stride();
	before.resize(size_t(area.Width) * area.Height);
	for (int y = 0; y < area.Height; y++) {
		memcpy(&before[size_t(y) * area.Width], bits + (area.Y + y) * stride + area.X * 2, size_t(area.Width) * 2);
	}
	LogicalSurface->Unlock();
	return(area);
}


// Distance between the two nearest seeds of a jittered grid: small along the borders between seeds, so the
// borders form a net of strands like the veins on the ground.
static double Vein_Net(double x, double y)
{
	int const gx = int(std::floor(x));
	int const gy = int(std::floor(y));
	double first = 9.0;
	double second = 9.0;
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			double const sx = gx + dx + Hash_Fraction(71, gx + dx, gy + dy, 0);
			double const sy = gy + dy + Hash_Fraction(72, gx + dx, gy + dy, 0);
			double const d = std::sqrt((sx - x) * (sx - x) + (sy - y) * (sy - y));
			if (d < first) {
				second = first;
				first = d;
			} else if (d < second) {
				second = d;
			}
		}
	}
	return(second - first);
}


// Opaque pixels of one shape, from its stored rows; a compressed row is a two byte length and then pixels, where a
// zero is followed by the count of transparent pixels.
static std::vector<unsigned char> Shape_Mask(ShapeSet const * shapefile, int shapenum, Rect & rect)
{
	rect = shapefile->Get_Rect(shapenum);
	std::vector<unsigned char> mask;
	unsigned char const * data = (unsigned char const *)shapefile->Get_Data(shapenum);
	if (data == nullptr || rect.Width <= 0 || rect.Height <= 0) {
		return(mask);
	}
	mask.assign(size_t(rect.Width) * rect.Height, 0);
	if (!shapefile->Is_RLE_Compressed(shapenum)) {
		for (size_t at = 0; at < mask.size(); at++) {
			mask[at] = data[at] != 0;
		}
		return(mask);
	}
	for (int y = 0; y < rect.Height; y++) {
		int const length = data[0] | (data[1] << 8);
		unsigned char const * read = data + 2;
		unsigned char const * const end = data + length;
		int x = 0;
		while (read < end && x < rect.Width) {
			if (*read == 0) {
				x += read + 1 < end ? read[1] : rect.Width;
				read += 2;
			} else {
				mask[size_t(y) * rect.Width + x++] = 1;
				read++;
			}
		}
		data = end;
	}
	return(mask);
}


// One shape's opaque pixels placed on a canvas of the shape set's size.
static void Canvas_Mask(ShapeSet const * shapefile, int shapenum, std::vector<unsigned char> & canvas, int width, int height, unsigned char value)
{
	if (shapefile == nullptr || shapenum < 0 || shapenum >= shapefile->Get_Count()) {
		return;
	}
	Rect rect;
	std::vector<unsigned char> const mask = Shape_Mask(shapefile, shapenum, rect);
	int const dx = (width - shapefile->Get_Width()) / 2 + rect.X;
	int const dy = (height - shapefile->Get_Height()) / 2 + rect.Y;
	for (int y = 0; y < rect.Height; y++) {
		for (int x = 0; x < rect.Width; x++) {
			int const cx = x + dx;
			int const cy = y + dy;
			if (mask.size() > size_t(y) * rect.Width + x && mask[size_t(y) * rect.Width + x] && cx >= 0 && cy >= 0 && cx < width && cy < height) {
				unsigned char & cell = canvas[size_t(cy) * width + cx];
				cell = std::max(cell, value);
			}
		}
	}
}


// Buildings drawn this frame with an engineer's bypass running, and the screen point over the top of each one.
static std::map<BuildingClass const *, Point2D> & Bypass_Bars(void)
{
	static std::map<BuildingClass const *, Point2D> bars;
	return(bars);
}


void Veinhole_Building_Entwine(BuildingClass const * building, ShapeSet const * body, int bodyframe, ShapeSet const * bib, int bibframe, Point2D const & drawpoint, Rect const & cliprect, bool attached)
{
	if (!Veinhole_Extension()) {
		return;
	}
	int const percent = Veinhole_Entwine_Percent(building);
	if (percent <= 0 || body == nullptr || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2) {
		return;
	}
	bool last_level = false;
	Cell const middle = building->Get_Cell();
	for (int dy = -3; dy <= 3 && !last_level; dy++) {
		for (int dx = -3; dx <= 3 && !last_level; dx++) {
			Cell const near_cell = middle + Cell(dx, dy);
			last_level = Map.In_Radar(near_cell) && Last_Level_Owner(VeinholeMonsterClass::Get_Vein_Owner_At(near_cell));
		}
	}
	// A canvas a little wider than the shapes, so strands may wrap round the outline.
	int const margin = 3;
	int const width = std::max(body->Get_Width(), bib != nullptr ? bib->Get_Width() : 0) + 2 * margin;
	int const height = std::max(body->Get_Height(), bib != nullptr ? bib->Get_Height() : 0) + 2 * margin;
	// 1 marks the concrete, 2 the building body standing on it.
	std::vector<unsigned char> mask(size_t(width) * height, 0);
	Canvas_Mask(bib, bibframe, mask, width, height, 1);
	Canvas_Mask(body, bodyframe, mask, width, height, 2);
	auto const at = [&](int x, int y) {
		return(x >= 0 && y >= 0 && x < width && y < height ? mask[size_t(y) * width + x] : 0);
	};

	// Where the walls meet the ground in each column: the lowest body pixel there; concrete counts as ground.
	std::vector<double> foot(width, -1.0);
	for (int x = 0; x < width; x++) {
		for (int y = height - 1; y >= 0; y--) {
			if (at(x, y) == 2) {
				foot[x] = y;
				break;
			}
		}
	}
	auto const ground = [&](int x) {
		return(x >= 0 && x < width ? foot[x] : -1.0);
	};

	double const share = std::clamp(percent, 0, 100) / 100.0;
	// Reach as a share of the wall height: a fifth early on, three quarters when fully taken.
	double const reach = 0.2 + 0.55 * share;
	bool const late = percent >= 45;
	// Concrete is overgrown first: a third of it early on, all of it once the building is half taken.
	double const concrete = std::min(1.0, 0.35 + 1.3 * share);

	std::vector<int> painted(mask.size(), -1);
	std::vector<unsigned char> covered(mask.size(), 0);
	auto const paint = [&](int x, int y, int red, int green, int blue) {
		if (x >= 0 && y >= 0 && x < width && y < height) {
			if (last_level && Last_Level_Piece(x, y)) {
				RGBClass const rgb = Last_Level_Red(std::clamp(red, 0, 255), std::clamp(green, 0, 255), std::clamp(blue, 0, 255));
				red = rgb.Get_Red();
				green = rgb.Get_Green();
				blue = rgb.Get_Blue();
			}
			painted[size_t(y) * width + x] = DSurface::Build_Hicolor_Pixel(std::clamp(red, 0, 255), std::clamp(green, 0, 255), std::clamp(blue, 0, 255));
			covered[size_t(y) * width + x] = 1;
		}
	};
	// A strand pixel: bright core, darker towards its edge.
	auto const strand = [&](int x, int y, double light) {
		paint(x, y, int((150 + 105 * light)), int((60 + 120 * light)), int((10 + 50 * light)));
	};

	// Top of the building in each column, and how tall its wall stands above the ground line there.
	std::vector<int> top(width, -1);
	for (int x = 0; x < width; x++) {
		for (int y = 0; y < height; y++) {
			if (at(x, y) == 2) {
				top[x] = y;
				break;
			}
		}
	}

	// The net and the flesh: dense on the concrete and at the foot of the walls, thinning upwards.
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			int const kind = at(x, y);
			if (kind == 0) {
				continue;
			}
			int const lx = x + 4096;
			int const ly = y + 4096;
			double const rise = ground(x) - y;
			double p = 0.0;
			if (kind == 1 || rise <= 4.0) {
				p = concrete;
			} else {
				double const wall = top[x] >= 0 ? std::max(10.0, ground(x) - top[x]) : 10.0;
				double const limit = std::max(8.0, wall * reach);
				p = std::pow(std::max(0.0, 1.0 - rise / limit), late ? 0.7 : 1.1);
				// Patches and tongues rather than an even edge.
				p *= 0.75 + 0.5 * Hash_Fraction(73, lx / 6, ly / 7, 0);
			}
			if (Hash_Fraction(74, lx / 2, ly / 2, 0) >= p * 1.6) {
				continue;
			}
			covered[size_t(y) * width + x] = 1;
			double const wx = lx / 10.0 + 0.35 * std::sin(ly * 0.45 + lx * 0.13);
			double const wy = ly / 5.5 + 0.35 * std::sin(lx * 0.4 - ly * 0.17);
			double const net = Vein_Net(wx, wy);
			bool const broken = Hash_Fraction(78, int(std::floor(wx * 2.0)), int(std::floor(wy * 2.0)), 0) < 0.22;
			double const shade = 0.85 + 0.25 * Hash_Fraction(77, lx / 3, ly / 3, 0);
			if (net < 0.13 && !broken) {
				double const core = 1.0 - net / 0.13;
				paint(x, y, int((214 + 41 * core) * shade), int((104 + 86 * core) * shade), int((20 + 50 * core) * shade));
			} else if (kind == 1) {
				// On concrete only the orange strands show, with the concrete between them.
				covered[size_t(y) * width + x] = 0;
			} else if ((rise <= 4.0 || (late && p > 0.55)) && Hash_Fraction(75, lx / 2, ly / 2, 1) < 0.6) {
				// The flesh of the veins fills the gaps between the strands.
				double const dim = 0.7 * (0.35 + 0.3 * Hash_Fraction(76, lx, ly, 0));
				paint(x, y, int(214 * dim), int(104 * dim), int(20 * dim));
			}
		}
	}

	// Thick strands climb from the ground line along the whole foot of the building, leaning and winding.
	for (int x0 = 0; x0 < width;) {
		int const gap = 11 + int(Hash_Fraction(79, x0, 0, 0) * 9.0);
		int base = -1;
		for (int y = std::min(height - 1, int(ground(x0)) + 2); y >= 0 && y >= int(ground(x0)) - 10; y--) {
			if (at(x0, y) == 2) {
				base = y;
				break;
			}
		}
		if (base >= 0 && top[x0] >= 0) {
			double const wall = std::max(10.0, ground(x0) - top[x0]);
			int const climb = int(wall * reach * (0.6 + 0.7 * Hash_Fraction(80, x0, 1, 0)));
			double const phase = Hash_Fraction(81, x0, 2, 0) * 6.28;
			double const lean = (Hash_Fraction(82, x0, 3, 0) - 0.5) * 0.5;
			for (int up = 0; up < climb; up++) {
				int const y = base - up;
				int const x = x0 + int(std::lround(std::sin(up * 0.35 + phase) * 1.6 + lean * up));
				if (at(x, y) != 2) {
					break;
				}
				// Thicker at the foot, a thin tip at the top.
				int const thick = up < climb / 2 ? 2 : 1;
				strand(x - 1, y, 0.25);
				for (int k = 0; k < thick; k++) {
					strand(x + k, y, k == 0 ? 0.95 : 0.6);
				}
				if (at(x + thick, y) == 2) {
					paint(x + thick, y, 70, 14, 6);
				}
				// Now and then a thin side shoot.
				if (up > 3 && Hash_Fraction(83, x0, up, 0) < 0.08) {
					int const side = Hash_Fraction(84, x0, up, 0) < 0.5 ? -1 : 1;
					for (int k = 1; k <= 4 && at(x + side * k, y - k / 2) == 2; k++) {
						strand(x + side * k, y - k / 2, 0.7);
					}
				}
			}
		}
		x0 += gap;
	}

	// On the left and right outline the strands come round from behind: they run up the edge, partly outside it,
	// with short clasps reaching onto the wall.
	for (int side = -1; side <= 1; side += 2) {
		int lowest = -1;
		for (int y = height - 1; y >= 0 && lowest < 0; y--) {
			for (int x = 0; x < width; x++) {
				if (at(x, y) == 2) {
					lowest = y;
					break;
				}
			}
		}
		if (lowest < 0) {
			continue;
		}
		int highest = -1;
		for (int y = 0; y < height && highest < 0; y++) {
			for (int x = 0; x < width; x++) {
				if (at(x, y) == 2) {
					highest = y;
					break;
				}
			}
		}
		for (int y = 0; y < height; y++) {
			int edge = -1;
			if (side < 0) {
				for (int x = 0; x < width && edge < 0; x++) {
					if (at(x, y) == 2) {
						edge = x;
					}
				}
			} else {
				for (int x = width - 1; x >= 0 && edge < 0; x--) {
					if (at(x, y) == 2) {
						edge = x;
					}
				}
			}
			if (edge < 0) {
				continue;
			}
			double const rise = ground(edge) - y;
			double const wall = std::max(10.0, ground(edge) - highest);
			double const limit = wall * reach * (0.8 + 0.4 * Hash_Fraction(85, side, 0, 0));
			if (rise > limit || rise < -2.0) {
				continue;
			}
			int const wobble = int(std::lround(std::sin(y * 0.5 + side) * 0.8));
			strand(edge - side + wobble, y, 0.9);
			strand(edge + wobble, y, 0.55);
			paint(edge + side * 1 + wobble, y, 70, 14, 6);
			if (Hash_Fraction(86, side, y / 3, 0) < 0.12) {
				for (int k = 1; k <= 5 && at(edge - side * k, y - k / 2) == 2; k++) {
					strand(edge - side * k, y - k / 2, 0.75);
				}
			}
		}
	}

	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	Point2D const center = drawpoint + TacticalRect.Top_Left();
	int const left = center.X - width / 2;
	int const upper = center.Y - height / 2;
	Rect const clip = Intersect(cliprect, LogicalSurface->Get_Rect());
	for (int y = 0; y < height; y++) {
		int const sy = upper + y;
		if (sy < clip.Y || sy >= clip.Y + clip.Height) {
			continue;
		}
		for (int x = 0; x < width; x++) {
			int const sx = left + x;
			int color = painted[size_t(y) * width + x];
			if (color < 0 || sx < clip.X || sx >= clip.X + clip.Width) {
				continue;
			}
			// A dark rim where the veins end on the bare building.
			bool const rim = at(x, y) != 0 && ((at(x, y - 1) != 0 && !covered[size_t(y - 1) * width + x])
				|| (at(x + 1, y) != 0 && x + 1 < width && !covered[size_t(y) * width + x + 1])
				|| (at(x - 1, y) != 0 && x > 0 && !covered[size_t(y) * width + x - 1]));
			if (rim) {
				RGBClass const c = DSurface::Deconstruct_Hicolor_Pixel((unsigned short)color);
				color = DSurface::Build_Hicolor_Pixel(c.Get_Red() * 6 / 10, c.Get_Green() * 6 / 10, c.Get_Blue() * 6 / 10);
			}
			((unsigned short *)(bits + sy * stride))[sx] = (unsigned short)color;
		}
	}

	// While an engineer's bypass lasts, a bar over the building shows the time left before the veins switch it off.
	int const bypass = attached ? 0 : Veinhole_Bypass_Left(building);
	if (bypass > 0) {
		int bar_top = height;
		for (int y = 0; y < height && bar_top == height; y++) {
			for (int x = 0; x < width; x++) {
				if (at(x, y) == 2) {
					bar_top = y;
					break;
				}
			}
		}
		// Drawn later with the EMP bars, once the surface is free for text.
		Bypass_Bars()[building] = Point2D(left + width / 2, upper + std::max(0, bar_top - 6));
	}
	LogicalSurface->Unlock();
}


// A tree taken by the veins: its crystals turn red and veins climb up the lower trunk. Only the pixels the tree
// itself just drew are touched.
void Veinhole_Tree_End(Rect const & area, std::vector<unsigned short> const & before, Cell const & cell, bool infested)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (!area.Is_Valid() || before.size() != size_t(area.Width) * area.Height) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	auto const pixel = [&](int x, int y) -> unsigned short & {
		return(((unsigned short *)(bits + (area.Y + y) * stride))[area.X + x]);
	};
	auto const tree = [&](int x, int y) {
		return(x >= 0 && y >= 0 && x < area.Width && y < area.Height && pixel(x, y) != before[size_t(y) * area.Width + x]);
	};
	int top = area.Height;
	int bottom = -1;
	for (int y = 0; y < area.Height; y++) {
		for (int x = 0; x < area.Width; x++) {
			if (tree(x, y)) {
				top = std::min(top, y);
				bottom = std::max(bottom, y);
			}
		}
	}
	if (bottom < top) {
		LogicalSurface->Unlock();
		return;
	}
	DrawnTerrain drawn;
	drawn.Area = area;
	drawn.Mask.resize(before.size());
	for (int y = top; y <= bottom; y++) {
		for (int x = 0; x < area.Width; x++) {
			drawn.Mask[size_t(y) * area.Width + x] = tree(x, y) ? 1 : 0;
		}
	}
	Drawn_Terrain().push_back(std::move(drawn));
	if (!infested || bottom < top + 8) {
		LogicalSurface->Unlock();
		return;
	}

	// The trunk's middle and half width on each row, from the tree's own pixels that are not crystals.
	std::vector<double> middle(area.Height, -1.0);
	std::vector<double> half(area.Height, 0.0);
	for (int y = top; y <= bottom; y++) {
		int left = -1;
		int right = -1;
		for (int x = 0; x < area.Width; x++) {
			if (!tree(x, y)) {
				continue;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(pixel(x, y));
			if (rgb.Get_Green() > rgb.Get_Red() + 18 || rgb.Get_Blue() > rgb.Get_Red() + 18) {
				continue;
			}
			left = left < 0 ? x : left;
			right = x;
		}
		if (left >= 0) {
			middle[y] = (left + right) / 2.0;
			half[y] = (right - left) / 2.0;
		}
	}

	// Veins wrap round the foot of the trunk: slanted bands that climb half the tree, a pixel thicker than the
	// trunk on both sides so they read as wound round it.
	int const reach = bottom - top;
	int const height = std::max(6, reach / 2);
	double const offset = Hash_Fraction(61, cell.X, cell.Y, 0) * 6.0;
	DrawnTerrain & wrapped = Drawn_Terrain().back();
	for (int up = 0; up < height; up++) {
		int const y = bottom - up;
		if (middle[y] < 0) {
			continue;
		}
		double const fade = 1.0 - double(up) / height;
		// Bands lie closer together at the foot, so the trunk is held tight there and loosely higher up.
		double const period = 4.0 + 3.0 * (1.0 - fade);
		for (int x = 0; x < area.Width; x++) {
			bool const inside = tree(x, y);
			bool const beside = !inside && (tree(x - 1, y) || tree(x + 1, y));
			if (!inside && !beside) {
				continue;
			}
			double const across = (x - middle[y]) / std::max(1.0, half[y] + 1.0);
			// Each band wanders a little, so the coils look grown rather than drawn with a ruler.
			double const wander = sin(up * 0.9 + offset) * 0.7 + (Hash_Fraction(68, x, y, cell.X) - 0.5) * 0.8;
			double const band = fmod(up + across * (2.0 + sin(up * 0.5 + offset)) + wander + offset + 100.0, period);
			unsigned short & color = pixel(x, y);
			if (band < 2.0) {
				color = (unsigned short)DSurface::Build_Hicolor_Pixel(beside ? 150 : 235, beside ? 30 : 70, beside ? 20 : 35);
			} else if (band < 2.8 && inside) {
				color = (unsigned short)DSurface::Build_Hicolor_Pixel(70, 12, 8);
			} else {
				continue;
			}
			wrapped.Mask[size_t(y) * area.Width + x] = 1;
		}
	}
	LogicalSurface->Unlock();
}


// Cells charred by a firestorm wall: the packed cell, its char level 0..100 and the frame it was last burnt.
static std::unordered_map<int, std::pair<int, int>> & Charred(void)
{
	static std::unordered_map<int, std::pair<int, int>> charred;
	return(charred);
}


// Charring fades away over a minute and a half after the wall stops burning.
static constexpr int CHAR_FADE = TICKS_PER_SECOND * 90;


// How far the charring of a cell has faded: 1 while the wall burns, 0 a minute and a half after it stops.
static double Char_Level(Cell const & cell)
{
	auto const found = Charred().find(Pack_Cell(cell));
	if (found == Charred().end()) {
		return(0);
	}
	double const fade = 1.0 - double(Frame - found->second.second) / CHAR_FADE;
	return(std::clamp(fade, 0.0, 1.0));
}


// Heat at a point of a charred cell, given in cell units from its center: full on the side of a wall, none at the far edge.
static double Char_Heat(int walls, double x, double y)
{
	double heat = 0;
	for (int bit = 0; bit < 9; bit++) {
		if ((walls & (1 << bit)) == 0) {
			continue;
		}
		double const wx = bit % 3 - 1;
		double const wy = bit / 3 - 1;
		double const distance = std::max(std::abs(x - wx), std::abs(y - wy));
		heat = std::max(heat, std::clamp((1.45 - distance) / 0.75, 0.0, 1.0));
	}
	return(heat);
}


// A firestorm wall burns the veins on its own cell away. The veins on the cells next to it die and stay charred,
// black on the side of the wall and scorched further away; a cell without veins keeps its ground.
static void Update_Firestorm(void)
{
	for (auto entry = Charred().begin(); entry != Charred().end();) {
		entry = Frame - entry->second.second > CHAR_FADE ? Charred().erase(entry) : std::next(entry);
	}
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass const * building = Buildings[index];
		if (!building->Class->IsFirestormWall || building->IsInLimbo || !building->House->FirestormDefenseActivated) {
			continue;
		}
		Cell const cell = building->Get_Cell();
		if (Map.In_Radar(cell) && (Map[cell].Overlay == OVERLAY_VEINS || Under().count(Pack_Cell(cell)) != 0)) {
			Veinhole_Cut_Veins(cell);
		}
		// Whatever vein is left under the wall is charred through.
		if (Map.In_Radar(cell)) {
			std::pair<int, int> & own = Charred()[Pack_Cell(cell)];
			own.first |= 1 << 4;
			own.second = Frame;
		}
		for (int facing = 0; facing < FACING_COUNT; facing++) {
			Cell const target = ::Adjacent_Cell(cell, (FacingType)facing);
			if (!Map.In_Radar(target)) {
				continue;
			}
			CellClass const & cellptr = Map[target];
			int const packed = Pack_Cell(target);
			auto const found = Charred().find(packed);
			bool const veins = cellptr.Overlay == OVERLAY_VEINS || Under().count(packed) != 0;
			if (found == Charred().end() && (!veins || cellptr.Cell_Building() != nullptr)) {
				continue;
			}
			Cell const offset = cell - target;
			std::pair<int, int> & charred = Charred()[packed];
			charred.first |= 1 << ((offset.Y + 1) * 3 + offset.X + 1);
			charred.second = Frame;
		}
	}
}


void Veinhole_EMP(VeinholeMonsterClass * monster, int duration)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (monster == nullptr || monster->IsDead) {
		return;
	}
	int const seconds = Rules_For(Veinhole_Level(monster)).EMPTime;
	int const frames = seconds > 0 ? seconds * TICKS_PER_SECOND : duration;
	VeinholeData & data = Monsters().Fetch(monster);
	// Time spent closed does not count towards rising to the next level.
	data.LevelFrame += std::max(0, Frame + frames - std::max(data.ClosedUntil, Frame));
	data.ClosedUntil = std::max(data.ClosedUntil, Frame + frames);
	data.ClosedFrames = data.ClosedUntil - Frame;
	if (Rule->EMPulseSparkles != nullptr) {
		AnimClass * sparks = new AnimClass(Rule->EMPulseSparkles, monster->Center_Coord(), 0, std::max(1, frames / 30));
		(void)sparks;
	}
	DebugString("VEINHOLE %d,%d closed for %d frames\n", monster->CellID.X, monster->CellID.Y, frames);
}


static void Update_Under(void)
{
	int withered = 0;
	for (auto entry = Under().begin(); entry != Under().end();) {
		Cell const cell = Unpack_Cell(entry->first);
		CellClass & cellptr = Map[cell];
		VeinholeMonsterClass * owner = Under_Owner(entry->second);
		if (owner == nullptr) {
			if (withered >= 4) {
				++entry;
				continue;
			}
			withered++;
			entry = Under().erase(entry);
			Dirty_Cell(cell);
			continue;
		}
		if (cellptr.Tiberium_Type_Here() != TIBERIUM_NONE || Veinhole_Is_Vein_Track(cellptr)) {
			++entry;
			continue;
		}
		// The Tiberium is gone, so the veins under it come to the surface.
		entry = Under().erase(entry);
		if (cellptr.Overlay == OVERLAY_NONE && cellptr.Can_Place_Veins()) {
			cellptr.Place_Veins();
			if (cellptr.Overlay == OVERLAY_VEINS && cellptr.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
				owner->VeinCount++;
			}
		}
		Dirty_Cell(cell);
	}
}


// Grows veins under the Tiberium cells that touch a monster's veins, a few cells per monster each step, so that
// fields next to the veins are covered first and whole, whatever the monster's vein limit.
static void Spread_Under(void)
{
	static int const PER_STEP = 2;
	if ((!General.VeinsTouchTiberium && !Has_Vein_Tracks()) || !Scen->IsVeinGrowth || VeinholeMonsterClass::VeinholeMonsters.Count() == 0) {
		return;
	}
	int const count = VeinholeMonsterClass::VeinholeMonsters.Count();
	std::vector<std::vector<Cell>> candidates(count);
	Map.Reset_Iterator();
	for (CellClass * cellptr = Map.Iterate(); cellptr != nullptr; cellptr = Map.Iterate()) {
		if (cellptr->Overlay == OVERLAY_NONE || !Veinhole_May_Grow_Under(cellptr->CellID)) {
			continue;
		}
		for (int side = 0; side < 4; side++) {
			Cell const adjacent = Adjacent_Cell(cellptr->CellID, FacingType(FACING_N + side * 2));
			if (!Map.In_Local_Radar(adjacent)) {
				continue;
			}
			CellClass const & adjptr = Map[adjacent];
			if (abs(adjptr.Height - cellptr->Height) >= 2) {
				continue;
			}
			bool const solid = (adjptr.Overlay == OVERLAY_VEINS && adjptr.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) || Veinhole_Vein_Under(adjptr);
			int const index = Map_Cell_Index(adjacent);
			if (!solid || index < 0 || index >= Map_Cell_Count()) {
				continue;
			}
			int found = -1;
			for (int i = 0; i < count; i++) {
				VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[i];
				if (!monster->IsDead && monster->GrowthState != nullptr && monster->GrowthState[index]) {
					found = i;
					break;
				}
			}
			if (found >= 0) {
				candidates[found].push_back(cellptr->CellID);
				break;
			}
		}
	}
	for (int i = 0; i < count; i++) {
		std::vector<Cell> & list = candidates[i];
		for (int grown = 0; grown < PER_STEP && !list.empty(); grown++) {
			int const pick = abs(Scen->RandomNumber()) % (int)list.size();
			Veinhole_Grow_Under(VeinholeMonsterClass::VeinholeMonsters[i], list[pick]);
			list[pick] = list.back();
			list.pop_back();
		}
	}
}


// Hurts the trains that stand on tracks held by veins. A train that moves tears loose at once.
static void Update_Train_Stands(void)
{
	if (!Has_Vein_Tracks()) {
		return;
	}
	for (int index = Units.Count() - 1; index >= 0; index--) {
		if (index >= Units.Count()) {
			continue;
		}
		UnitClass * unit = Units[index];
		if (unit->IsInLimbo || unit->Strength <= 0 || (!unit->TClass->IsTrain && !Is_Rail_Car(unit))) {
			continue;
		}
		Coord const spot = unit->Center_Coord();
		TrainStandData & stand = Train_Stands().Fetch(unit);
		if (stand.X != spot.X || stand.Y != spot.Y) {
			stand = TrainStandData{spot.X, spot.Y, Frame};
			continue;
		}
		Cell const cell = unit->Get_Cell();
		auto const under = Under().find(Pack_Cell(cell));
		if (General.VeinTrainDamage <= 0 || Frame - stand.Since < General.VeinTrainSeconds * TICKS_PER_SECOND || under == Under().end() || !Veinhole_Is_Vein_Track(Map[cell])) {
			continue;
		}
		VeinholeMonsterClass const * owner = Under_Owner(under->second);
		if (owner == nullptr || Is_Closed(owner) || Char_Level(cell) > 0.3) {
			continue;
		}
		int damage = std::max(1, General.VeinTrainDamage * ENTWINE_STEP / TICKS_PER_SECOND);
		unit->Take_Damage(damage, 0, Rule->VeinholeWarhead, nullptr, true);
	}
}


// The edges of the veins beside a track lie over it: the frame of a vein border cell that joins the veins on the sides
// where they lie on the ground, and now and then a tuft across the rail.
void Veinhole_Draw_Track_Veins(CellClass const & cell, Point2D const & xpoint, Rect const & cliprect)
{
	if (Under().empty() || cell.IsFogged || LogicalSurface == nullptr || !Veinhole_Is_Vein_Track(cell) || Under().count(Pack_Cell(cell.CellID)) == 0) {
		return;
	}
	ShapeSet const * veins = (ShapeSet const *)OverlayTypes[OVERLAY_VEINS]->Get_Image_Data();
	if (veins == nullptr) {
		return;
	}
	int sides = 0;
	for (int side = 0; side < 4; side++) {
		CellClass const & adjacent = cell.Adjacent_Cell(FacingType(FACING_N + side * 2));
		if (adjacent.Overlay == OVERLAY_VEINS && adjacent.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
			sides |= 1 << side;
		}
	}
	unsigned int const seed = (unsigned int)(cell.CellID.X * 7919 + cell.CellID.Y * 104729);
	int const yoffset = LEVEL_PIXEL_H_1 * cell.Height;
	Point2D const point = Point2D(ISO_TILE_PIXEL_W / 2, ISO_TILE_PIXEL_H / 2 - 12 + TacticalRect.Y - yoffset) + xpoint - cliprect.Top_Left();
	ShapeFlags_Type const flat = ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA);
	if (LogicalSurface->Bytes_Per_Pixel() != 2) {
		return;
	}
	// The vein artwork has soil painted between the strands, which would hide the track: only the strands are kept.
	Point2D const middle = point + cliprect.Top_Left();
	Rect const area = Intersect(Intersect(Rect(middle.X - 26, middle.Y - 26, 52, 52), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return;
	}
	std::vector<unsigned short> before(size_t(area.Width) * area.Height);
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (int y = 0; y < area.Height; y++) {
		std::memcpy(&before[size_t(y) * area.Width], (unsigned short *)(bits + (area.Y + y) * stride) + area.X, area.Width * sizeof(unsigned short));
	}
	LogicalSurface->Unlock();
	if (sides != 0) {
		Draw_Shape(*LogicalSurface, *ColorSchemes[PlayerPtr->Scheme]->Converter, veins, 3 * sides + seed % 3, point, cliprect, flat, 0, -4 - yoffset, ZGRAD_GROUND, cell.TileBrightness);
	}
	if (seed / 3 % 3 == 0) {
		Draw_Shape(*LogicalSurface, *ColorSchemes[PlayerPtr->Scheme]->Converter, veins, seed / 9 % 3, point, cliprect, flat, 0, -4 - yoffset, ZGRAD_GROUND, cell.TileBrightness);
	}
	bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	for (int y = 0; y < area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + (area.Y + y) * stride) + area.X;
		for (int x = 0; x < area.Width; x++) {
			unsigned short const old = before[size_t(y) * area.Width + x];
			if (row[x] != old && !Is_Vein_Orange(DSurface::Deconstruct_Hicolor_Pixel(row[x]), false)) {
				row[x] = old;
			}
		}
	}
	LogicalSurface->Unlock();
	Veinhole_Tint_Vein(cell, cliprect);
}


// Finds the fields each monster sucks from: groups of touching cells with its veins under the crystals.
static void Find_Fields(void)
{
	std::unordered_map<int, std::vector<int>> cells;
	for (auto const & entry : Under()) {
		TiberiumType const type = Map[Unpack_Cell(entry.first)].Tiberium_Type_Here();
		if (type == TIBERIUM_NONE) {
			continue;
		}
		// A monster that eats only red Tiberium sucks from no other field.
		VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Monster_At(Unpack_Cell(entry.second));
		if (owner != nullptr && Rules_For(Veinhole_Level(owner)).EatsOnlyRed && type != Red_Tiberium()) {
			continue;
		}
		cells[entry.second].push_back(entry.first);
	}
	Monsters().For_Each([&cells](AbstractClass * object, VeinholeData & data) {
		VeinholeMonsterClass const * monster = (VeinholeMonsterClass const *)object;
		data.Fields.clear();
		auto const found = cells.find(Pack_Cell(monster->CellID));
		if (found == cells.end()) {
			return;
		}
		std::unordered_map<int, bool> left;
		for (int packed : found->second) {
			left[packed] = true;
		}
		for (int start : found->second) {
			if (!left[start]) {
				continue;
			}
			left[start] = false;
			std::vector<int> group(1, start);
			for (std::size_t next = 0; next < group.size(); next++) {
				Cell const cell = Unpack_Cell(group[next]);
				for (int dy = -1; dy <= 1; dy++) {
					for (int dx = -1; dx <= 1; dx++) {
						int const packed = Pack_Cell(Cell(short(cell.X + dx), short(cell.Y + dy)));
						auto const other = left.find(packed);
						if (other != left.end() && other->second) {
							other->second = false;
							group.push_back(packed);
						}
					}
				}
			}
			long sx = 0;
			long sy = 0;
			for (int packed : group) {
				sx += Unpack_Cell(packed).X;
				sy += Unpack_Cell(packed).Y;
			}
			int const type = Map[Unpack_Cell(group[0])].Tiberium_Type_Here();
			data.Fields.push_back({int(sx * 16 / (long)group.size()) + 8, int(sy * 16 / (long)group.size()) + 8, type});
		}
	});
}


// Keeps the corridors between a sucking monster and its fields redrawn, so their colors can move.
static double Hash_Fraction(int a, int b, int c, int d);


// Vein cells of a living monster that lost their link to it: the packed cell and the frame it was cut off.
static std::unordered_map<int, int> & Severed(void)
{
	static std::unordered_map<int, int> severed;
	return(severed);
}


// Severed veins grey over this time and then fall away bit by bit.
static constexpr int SEVER_WITHER = TICKS_PER_SECOND * 30;


static bool Conducts(VeinholeMonsterClass const * monster, int packed)
{
	Cell const cell = Unpack_Cell(packed);
	int const index = Map_Cell_Index(cell);
	if (index < 0 || index >= Map_Cell_Count() || monster->GrowthState == nullptr || !monster->GrowthState[index]) {
		auto const under = Under().find(packed);
		return(under != Under().end() && under->second == Pack_Cell(monster->CellID));
	}
	CellClass const & cellptr = Map[cell];
	if (cellptr.Overlay == OVERLAY_VEINS && cellptr.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
		return(true);
	}
	auto const under = Under().find(packed);
	return(under != Under().end() && under->second == Pack_Cell(monster->CellID));
}


// Cells next to which a vein was cut, waiting to be checked: the packed cell and the frame of the cut.
static std::vector<std::pair<int, int>> & Pending_Cuts(void)
{
	static std::vector<std::pair<int, int>> pending;
	return(pending);
}


// A cut is only looked at after this delay: the veins beyond it live on for a while anyway, and many cuts in a row
// are checked together.
static constexpr int SEVER_DELAY = TICKS_PER_SECOND * 5;


// Cut cells and the frame until which they stay bare.
static std::unordered_map<int, int> & Scars(void)
{
	static std::unordered_map<int, int> scars;
	return(scars);
}


void Veinhole_Vein_Reduced(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (Severed().count(Pack_Cell(cell)) != 0) {
		return;
	}
	if (General.CutScarTime > 0) {
		Scars()[Pack_Cell(cell)] = Frame + General.CutScarTime * TICKS_PER_SECOND;
	}
	Pending_Cuts().push_back({Pack_Cell(cell), Frame});
}


// Removes a thin vein from its cell and lets its monster grow there again later.
static void Clear_Thin_Vein(Cell const & cell, VeinholeMonsterClass * owner)
{
	CellClass & cellptr = Map[cell];
	int const index = Map_Cell_Index(cell);
	cellptr.Overlay = OVERLAY_NONE;
	cellptr.OverlayData = 0;
	cellptr.Recalc_Attributes();
	if (owner != nullptr && index >= 0 && index < Map_Cell_Count() && owner->GrowthState != nullptr) {
		owner->GrowthState[index] = false;
	}
	Veinhole_Release_Cell(cell);
	Dirty_Cell(cell);
}


// Cells a sonic wave crushed: when, whether veins lay there and the color scheme of the Tiberium it shattered (-1 for none).
struct CrushData {
	int Frame;
	bool Veins;
	int Scheme;
};


static std::unordered_map<int, CrushData> & Crushed(void)
{
	static std::unordered_map<int, CrushData> crushed;
	return(crushed);
}


// Crushed veins lie as grit for twenty seconds; the dust hangs on a while after the wave itself fades.
static constexpr int CRUSH_TIME = TICKS_PER_SECOND * 20;
static constexpr int CRUSH_DUST = TICKS_PER_SECOND * 12;


// The straight scar a sonic wave leaves: the wave that cuts it, its line and the frame it last cut.
struct ScarData {
	void const * Wave;
	Coord Start;
	Coord End;
	int Frame;
};


static std::vector<ScarData> & SonicScars(void)
{
	static std::vector<ScarData> scars;
	return(scars);
}


// Half the width of a scar in pixels, and how far its ragged edge wanders.
static constexpr double SCAR_HALF = 19.0;
static constexpr double SCAR_RAG = 4.0;


// A point of the map in flat map pixels, the same at any scroll.
static void Map_Pixel(Coord const & coord, double & x, double & y)
{
	x = (coord.X - coord.Y) * double(ISO_TILE_PIXEL_W / 2) / CELL_LEPTON_W;
	y = (coord.X + coord.Y) * double(ISO_TILE_PIXEL_H / 2) / CELL_LEPTON_H;
}


// How deep a map pixel lies inside a scar: above 0 inside, at most 1 on its line; the edge is ragged along its length.
static double Scar_Depth(ScarData const & scar, double x, double y)
{
	double ax, ay, bx, by;
	Map_Pixel(scar.Start, ax, ay);
	Map_Pixel(scar.End, bx, by);
	double const vx = bx - ax;
	double const vy = by - ay;
	double const length = std::max(1.0, std::hypot(vx, vy));
	double const along = ((x - ax) * vx + (y - ay) * vy) / length;
	if (along < -6 || along > length + 6) {
		return(0);
	}
	double const side = ((x - ax) * vy - (y - ay) * vx) / length;
	int const step = int(std::floor(along / 3.0));
	double const t = along / 3.0 - step;
	int const which = side < 0 ? 0 : 1;
	double const rag = SCAR_RAG * (Hash_Fraction(57, step, which, 0) * (1 - t) + Hash_Fraction(57, step + 1, which, 0) * t);
	double const edge = SCAR_HALF - rag;
	return(std::abs(side) < edge ? 1.0 - std::abs(side) / edge : 0.0);
}


// The deepest an active scar reaches a map pixel.
static double Scar_At(double x, double y)
{
	double depth = 0;
	for (ScarData const & scar : SonicScars()) {
		if (Frame - scar.Frame <= CRUSH_TIME) {
			depth = std::max(depth, Scar_Depth(scar, x, y));
		}
	}
	return(depth);
}


// The map pixel of the middle of a cell, where a view puts the cell's coordinate.
static void Cell_Map_Pixel(Cell const & cell, double & x, double & y)
{
	Map_Pixel(Coord(cell, 0), x, y);
}


void Veinhole_Sonic_Scar(void const * wave, Coord const & start, Coord const & end)
{
	if (!Veinhole_Extension()) {
		return;
	}
	ScarData * scar = nullptr;
	for (ScarData & each : SonicScars()) {
		if (each.Wave == wave && each.Start.X == start.X && each.Start.Y == start.Y && Frame - each.Frame <= 2) {
			scar = &each;
		}
	}
	if (scar == nullptr) {
		SonicScars().push_back({wave, start, end, Frame});
		scar = &SonicScars().back();
		DebugString("VEINHOLE scar %d,%d -> %d,%d\n", start.As_Cell().X, start.As_Cell().Y, end.As_Cell().X, end.As_Cell().Y);
	}
	scar->End = end;
	scar->Frame = Frame;
	// Every cell whose middle lies in the scar is shattered, so the scar is cut clean along its line.
	Cell const a = start.As_Cell();
	Cell const b = end.As_Cell();
	for (int y = std::min(a.Y, b.Y) - 2; y <= std::max(a.Y, b.Y) + 2; y++) {
		for (int x = std::min(a.X, b.X) - 2; x <= std::max(a.X, b.X) + 2; x++) {
			Cell const cell{short(x), short(y)};
			double mx, my;
			Cell_Map_Pixel(cell, mx, my);
			if (Map.In_Radar(cell) && Scar_Depth(*scar, mx, my) > 0) {
				Veinhole_Sonic_Clear(cell);
			}
		}
	}
}


// Pixels kept while a cell is drawn, so the part inside a scar (or outside it) can be put back.
static std::vector<std::pair<unsigned short *, unsigned short>> & Kept_Pixels(void)
{
	static std::vector<std::pair<unsigned short *, unsigned short>> kept;
	return(kept);
}


// Keeps the pixels around a cell that a scar decides; inside picks those in the scar, otherwise those outside it.
static bool Keep_Scar_Pixels(CellClass const & cell, Rect const & cliprect, bool inside)
{
	Kept_Pixels().clear();
	if (SonicScars().empty() || TacticalMap == nullptr || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2) {
		return(false);
	}
	double cx, cy;
	Cell_Map_Pixel(cell.CellID, cx, cy);
	bool nearby = false;
	for (ScarData const & scar : SonicScars()) {
		double ax, ay, bx, by;
		Map_Pixel(scar.Start, ax, ay);
		Map_Pixel(scar.End, bx, by);
		double const vx = bx - ax;
		double const vy = by - ay;
		double const length = std::max(1.0, std::hypot(vx, vy));
		double const along = ((cx - ax) * vx + (cy - ay) * vy) / length;
		double const side = std::abs(((cx - ax) * vy - (cy - ay) * vx) / length);
		nearby = nearby || (Frame - scar.Frame <= CRUSH_TIME && along > -60 && along < length + 60 && side < SCAR_HALF + 60);
	}
	if (!nearby) {
		return(false);
	}
	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		return(false);
	}
	center += TacticalRect.Top_Left();
	Rect const area = Intersect(Intersect(Rect(center.X - 50, center.Y - 64, 100, 100), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return(false);
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return(false);
	}
	int const stride = LogicalSurface->Stride();
	for (int y = area.Y; y < area.Y + area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + y * stride);
		for (int x = area.X; x < area.X + area.Width; x++) {
			bool const in = Scar_At(cx + (x - center.X), cy + (y - center.Y)) > 0;
			if (in == inside) {
				Kept_Pixels().push_back({row + x, row[x]});
			}
		}
	}
	LogicalSurface->Unlock();
	return(!Kept_Pixels().empty());
}


static void Restore_Kept_Pixels(void)
{
	if (Kept_Pixels().empty() || LogicalSurface->Lock(Point2D(0, 0)) == nullptr) {
		return;
	}
	for (auto const & entry : Kept_Pixels()) {
		*entry.first = entry.second;
	}
	LogicalSurface->Unlock();
	Kept_Pixels().clear();
}


bool Veinhole_Scar_Cut_Begin(CellClass const & cell, Rect const & cliprect)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(Keep_Scar_Pixels(cell, cliprect, true));
}


void Veinhole_Scar_Cut_End(void)
{
	if (!Veinhole_Extension()) {
		return;
	}
	Restore_Kept_Pixels();
}


void Veinhole_Sonic_Clear(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return;
	}
	CellClass & cellptr = Map[cell];
	// A wave shatters only the cells of its straight scar, so the cleared ground runs along the shot.
	bool scarred = false;
	bool active = false;
	double mx, my;
	Cell_Map_Pixel(cell, mx, my);
	for (ScarData const & scar : SonicScars()) {
		if (scar.Frame == Frame) {
			active = true;
			scarred = scarred || Scar_Depth(scar, mx, my) > 0;
		}
	}
	if (active && !scarred) {
		return;
	}
	bool const veins = cellptr.Overlay == OVERLAY_VEINS || Under().count(Pack_Cell(cell)) != 0;
	TiberiumType const type = cellptr.Tiberium_Type_Here();
	bool const crystals = General.SonicCrushTiberium && type != TIBERIUM_NONE;
	if (!veins && !crystals) {
		return;
	}
	Veinhole_Cut_Veins(cell);
	// Cutting a solid vein leaves a thin link behind; the sonic wave shatters that too, leaving bare ground.
	if (cellptr.Overlay == OVERLAY_VEINS && cellptr.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN) {
		Clear_Thin_Vein(cell, VeinholeMonsterClass::Get_Vein_Owner_At(cell));
		Veinhole_Vein_Reduced(cell);
	}
	if (crystals && cellptr.Tiberium_Type_Here() == type) {
		cellptr.Reduce_Tiberium(cellptr.OverlayData + 1);
	}
	if (Crushed().count(Pack_Cell(cell)) == 0) {
		DebugString("VEINHOLE crushed %d,%d veins=%d tiberium=%d\n", cell.X, cell.Y, veins, crystals);
	}
	CrushData & crushed = Crushed()[Pack_Cell(cell)];
	auto const old = crushed;
	crushed.Frame = Frame;
	crushed.Veins = veins || (old.Frame > 0 && old.Veins && Frame - old.Frame < CRUSH_TIME);
	crushed.Scheme = crystals ? Tiberiums[type]->Color : (old.Frame > 0 && Frame - old.Frame < CRUSH_TIME ? old.Scheme : -1);
	Dirty_Cell(cell);
}


bool Veinhole_Any_Crushed(void)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(!Crushed().empty());
}


bool Veinhole_Vein_Cliffs(void)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	return(General.VeinCliffs);
}


void Veinhole_Cliff_Collapsed(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return;
	}
	// The original game never regrows next to veins that matured before the cliff fell.
	VeinholeMonsterClass::Reopen_Growth(cell, 7);
}


static bool Solid_Veins(CellClass const & cell)
{
	return(cell.Overlay == OVERLAY_VEINS && cell.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN);
}


// Vein colors of the flat vein art from dark to bright; edges and the mass at the foot are darker tones of them.
static unsigned char const CLIFF_VEIN[13][3] = {
	{137, 24, 0}, {153, 40, 0}, {165, 56, 0}, {182, 72, 0}, {170, 85, 0}, {198, 97, 0}, {214, 121, 16},
	{178, 141, 56}, {190, 145, 60}, {230, 149, 48}, {238, 174, 72}, {246, 182, 80}, {255, 194, 89}
};
static int const CLIFF_VEINS = 13;
static int const CLIFF_BRIGHT = 6;
static unsigned char const CLIFF_EDGE[6][3] = { {75, 13, 0}, {84, 22, 0}, {90, 30, 0}, {100, 39, 0}, {93, 46, 0}, {108, 53, 0} };
static unsigned char const CLIFF_MASS[3][3] = { {47, 8, 0}, {61, 10, 0}, {75, 13, 0} };


// The rock of a cliff is grey; ground, veins and Tiberium are not.
static bool Cliff_Rock(int r, int g, int b)
{
	return(std::max(r, std::max(g, b)) - std::min(r, std::min(g, b)) < 40 && r - b < 30);
}


// Vein pixels already on screen; a dirt cliff face is every other pixel of the wall.
static bool Cliff_Vein_Color(int r, int g, int b)
{
	return(r > 120 && r - b > 80 && g < r);
}


// A small seeded generator, so that every redraw grows the same vines.
struct CliffRandom
{
	unsigned int State;
	explicit CliffRandom(unsigned int seed) : State(seed * 2654435761u + 12345u) {}
	double Next(void) { State = State * 1664525u + 1013904223u; return((State >> 8) / 16777216.0); }
	double Range(double low, double high) { return(low + (high - low) * Next()); }
	int Int(int low, int high) { return(low + int(Next() * (high - low + 1)) % (high - low + 1)); }
};


// Smooth noise along a wall, so thickness and waves change gently rather than every pixel.
static double Cliff_Smooth(int x, int seed, double scale)
{
	double const a = x / scale;
	int const k = int(std::floor(a));
	double f = a - k;
	double const v0 = Hash_Fraction(seed, k, 7, 0);
	double const v1 = Hash_Fraction(seed, k + 1, 7, 0);
	f = f * f * (3 - 2 * f);
	return(v0 + (v1 - v0) * f);
}


// Is the screen pixel inside the cell covered by the top of a higher cell in front of it?
static bool Cliff_Hidden(CellClass const & cell, Point2D const & center, int x, int y)
{
	for (int dy = 0; dy <= 5; dy++) {
		for (int dx = 0; dx <= 5; dx++) {
			Cell const front = cell.CellID + Cell(dx, dy);
			if ((dx == 0 && dy == 0) || !Map.In_Radar(front) || Map[front].Height <= cell.Height) {
				continue;
			}
			int const cx = center.X + (dx - dy) * 24;
			int const cy = center.Y + (dx + dy) * 12 - (Map[front].Height - cell.Height) * LEVEL_PIXEL_H_1;
			if (std::abs(x - cx) / 24.0 + std::abs(y - cy) / 12.0 <= 1.0) {
				return(true);
			}
		}
	}
	return(false);
}


// One stretch of cliff wall on screen, measured column by column from the rock pixels already drawn.
class CliffWall
{
	public:
		CliffWall(unsigned char * bits, int stride, Rect const & surface, Rect const & clip) : Bits(bits), Stride(stride), Surface(surface), Clip(clip) {}

		// Measures the wall over the screen columns from x0 to x1, whose lower edge line runs at the given height.
		void Measure(int x0, int x1, int ex0, int ey0, int ex1, int ey1)
		{
			Dirt = false;
			First = x0;
			Foot.assign(x1 - x0 + 1, -1);
			Height.assign(x1 - x0 + 1, 0);
			for (int x = x0; x <= x1; x++) {
				int const edge = ex1 == ex0 ? ey0 : ey0 + (ey1 - ey0) * (x - ex0) / (ex1 - ex0);
				// Foot: lowest rock with at least 5 rock pixels in the 6 above it, below that only pebbles.
				int foot = -1;
				for (int y = edge + 20; y > edge - 130 && foot < 0; y--) {
					if (Rock(x, y)) {
						int count = 0;
						for (int k = 0; k < 6; k++) {
							count += Rock(x, y - k) ? 1 : 0;
						}
						if (count >= 5) {
							foot = y;
						}
					}
				}
				if (foot < 0) {
					continue;
				}
				int top = foot;
				int gap = 0;
				for (int y = foot; y > foot - 130; y--) {
					if (Rock(x, y)) {
						top = y;
						gap = 0;
					} else if (++gap > 12) {
						break;
					}
				}
				if (foot - top > 20) {
					Foot[x - x0] = foot;
					Height[x - x0] = std::min(foot - top, 60);
				}
			}
		}

		// Takes a dirt wall as tall as its drop in levels, since its brown face cannot be told from the ground by color.
		void Measure_Dirt(int x0, int x1, int ex0, int ey0, int ex1, int ey1, int height)
		{
			Dirt = true;
			First = x0;
			Foot.assign(x1 - x0 + 1, -1);
			Height.assign(x1 - x0 + 1, std::min(height, 60));
			for (int x = x0; x <= x1; x++) {
				Foot[x - x0] = ex1 == ex0 ? ey0 : ey0 + (ey1 - ey0) * (x - ex0) / (ex1 - ex0);
			}
		}

		// Pixels covered by higher ground in front of the cell are left alone.
		void Set_Cell(CellClass const * cell, Point2D const & center) { Owner = cell; OwnerCenter = center; }

		// Vines of the last level turn red in pieces that stay put on the map as the view scrolls.
		void Set_Last_Level(bool last, Point2D const & origin) { LastLevel = last; Origin = origin; }

		bool Has(int x) const { return(x >= First && x < First + (int)Foot.size() && Foot[x - First] >= 0); }
		int Foot_At(int x) const { return(Foot[x - First]); }
		int Height_At(int x) const { return(Height[x - First]); }

		bool Rock(int x, int y) const
		{
			if (!Inside(Surface, x, y)) {
				return(false);
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(Original(x, y));
			if (Dirt) {
				return(!Cliff_Vein_Color(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue()));
			}
			return(Cliff_Rock(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue()));
		}

		// Sets a pixel in one of the vein colors, lit by the rock under it as the rock itself is lit.
		void Paint(int x, int y, unsigned char const * color, double base, double gain)
		{
			if (!Inside(Clip, x, y) || !Inside(Surface, x, y) || Hidden(x, y)) {
				return;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(Original(x, y));
			double const light = (0.3 * rgb.Get_Red() + 0.59 * rgb.Get_Green() + 0.11 * rgb.Get_Blue()) / 255.0;
			double const shade = base + gain * light;
			Set(x, y, std::min(255, int(color[0] * shade)), std::min(255, int(color[1] * shade)), std::min(255, int(color[2] * shade)));
		}

		void Paint_Flat(int x, int y, unsigned char const * color)
		{
			if (Inside(Clip, x, y) && Inside(Surface, x, y) && !Hidden(x, y)) {
				Set(x, y, color[0], color[1], color[2]);
			}
		}

		// Puts back every changed pixel with fewer than two changed neighbors, so no lone dots stay.
		void Tidy(void)
		{
			for (int pass = 0; pass < 2; pass++) {
				std::vector<std::pair<int, int>> lone;
				for (auto const & entry : Changed) {
					int const x = entry.first & 0xFFFF;
					int const y = entry.first >> 16;
					int neighbors = 0;
					for (int dy = -1; dy <= 1; dy++) {
						for (int dx = -1; dx <= 1; dx++) {
							if ((dx != 0 || dy != 0) && Changed.count(Key(x + dx, y + dy)) != 0) {
								neighbors++;
							}
						}
					}
					if (neighbors < 2) {
						lone.push_back({x, y});
					}
				}
				for (auto const & spot : lone) {
					auto const found = Changed.find(Key(spot.first, spot.second));
					Pixel(spot.first, spot.second) = found->second;
					Changed.erase(found);
				}
			}
		}

		bool Hidden(int x, int y) const { return(Owner != nullptr && Cliff_Hidden(*Owner, OwnerCenter, x, y)); }

	private:
		static bool Inside(Rect const & rect, int x, int y) { return(x >= rect.X && y >= rect.Y && x < rect.X + rect.Width && y < rect.Y + rect.Height); }
		static int Key(int x, int y) { return((x & 0xFFFF) | (y << 16)); }
		unsigned short & Pixel(int x, int y) const { return(((unsigned short *)(Bits + y * Stride))[x]); }

		// The rock is judged and lit by the pixels as they were before any vine was painted.
		unsigned short Original(int x, int y) const
		{
			auto const found = Changed.find(Key(x, y));
			return(found != Changed.end() ? found->second : Pixel(x, y));
		}

		void Set(int x, int y, int r, int g, int b)
		{
			unsigned short & pixel = Pixel(x, y);
			Changed.emplace(Key(x, y), pixel);
			if (LastLevel && Last_Level_Piece(x - Origin.X, y - Origin.Y)) {
				pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(Last_Level_Red(r, g, b));
				return;
			}
			pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(r, g, b);
		}

		unsigned char * Bits;
		int Stride;
		Rect Surface;
		Rect Clip;
		int First = 0;
		bool Dirt = false;
		CellClass const * Owner = nullptr;
		Point2D OwnerCenter;
		bool LastLevel = false;
		Point2D Origin;
		std::vector<int> Foot;
		std::vector<int> Height;
		std::unordered_map<int, unsigned short> Changed;
};


// One vine from the foot up, with side branches; follows the makeup of the accepted mockup.
// The frame each cliff cell was first drawn with veins below or above it. Only the look depends on it, so it is not saved.
static std::unordered_map<int, int> & Cliff_Growth(void)
{
	static std::unordered_map<int, int> table;
	return(table);
}


// How far the vines on a cliff cell have grown, from 0 when veins reach the wall to 1 some twenty seconds later.
// Vines seen in the first frames drawn, after a start or a load, are fully grown at once.
static double Cliff_Grown(Cell const & cell)
{
	static int first = -1;
	static int last = -1;
	if (first < 0 || Frame < last) {
		first = Frame;
		Cliff_Growth().clear();
	}
	last = Frame;
	int const time = TICKS_PER_SECOND * 20;
	auto const found = Cliff_Growth().emplace(Pack_Cell(cell), Frame - first < 2 ? Frame - time : Frame).first;
	return(std::clamp(double(Frame - found->second) / time, 0.0, 1.0));
}


static void Cliff_Vine(CliffWall & wall, CliffRandom & random, int x, int y0, double length, double reach, int depth, std::vector<std::vector<std::pair<int, int>>> & vines)
{
	std::vector<std::pair<int, int>> points;
	double fx = x;
	double turn = depth == 0 ? random.Range(-0.5, 0.5) : (random.Next() < 0.5 ? -1 : 1) * random.Range(0.7, 1.2);
	int y = y0;
	for (int i = 0; i < int(length); i++) {
		turn = std::clamp(turn + random.Range(-0.4, 0.4), -1.3, 1.3);
		fx += turn;
		int const xi = int(std::lround(fx));
		if (!wall.Has(xi) || y < wall.Foot_At(xi) - wall.Height_At(xi) * reach) {
			break;
		}
		points.push_back({xi, y});
		// A branch runs more sideways than up, so the vines make a net rather than upright strokes.
		if (depth > 0 && std::abs(turn) > 0.8 && random.Next() < 0.5) {
			continue;
		}
		y--;
	}
	int const count = (int)points.size();
	vines.push_back(points);
	if (depth < 2) {
		for (int j = 2; j < count - 2; j += 3) {
			if (random.Next() < 0.35) {
				Cliff_Vine(wall, random, points[j].first + (random.Next() < 0.5 ? -1 : 1), points[j].second, (count - j) * random.Range(0.4, 0.8), reach, depth + 1, vines);
			}
		}
	}
}


// Veins from below climb up to half of the wall: a low dark mass at the foot, and vines over the rock only.
// A light growth, on a dirt cliff that may still be blown up, has no mass and only a few short, thin vines.
static void Cliff_Climb(CliffWall & wall, int x0, int x1, unsigned int seed, bool light, double grown)
{
	// A wall whose foot is hidden behind higher ground gets no vines, as they would rise from nowhere.
	for (int x = x0; x <= x1 && !light; x++) {
		if (!wall.Has(x) || wall.Hidden(x, wall.Foot_At(x))) {
			continue;
		}
		int const foot = wall.Foot_At(x);
		double const v = Cliff_Smooth(x, 31, 8.0);
		int const mass = int(wall.Height_At(x) * 0.5 * (0.05 + 0.08 * v) * std::min(1.0, grown * 2.0));
		for (int y = foot - mass; y <= foot; y++) {
			if (wall.Rock(x, y)) {
				wall.Paint(x, y, CLIFF_MASS[(x + y) % 3], 0.75, 0.5);
			}
		}
	}
	CliffRandom random(seed);
	std::vector<std::vector<std::pair<int, int>>> vines;
	double const reach = (light ? 0.42 : 0.5) * grown;
	for (int x = x0 + random.Int(0, 3); x <= x1; x += light ? random.Int(8, 13) : random.Int(4, 7)) {
		if (wall.Has(x) && !wall.Hidden(x, wall.Foot_At(x))) {
			Cliff_Vine(wall, random, x, wall.Foot_At(x), wall.Height_At(x) * reach * random.Range(0.7, 1.0), reach, 0, vines);
		}
	}
	for (auto const & points : vines) {
		int const count = (int)points.size();
		for (int i = 0; i < count; i++) {
			int const x = points[i].first;
			int const y = points[i].second;
			if (!wall.Rock(x - 1, y) && !wall.Rock(x, y) && !wall.Rock(x + 1, y)) {
				break;
			}
			double const t = double(i) / std::max(1, count);
			unsigned char const * core = ((i + x) % 5 == 0 && t < 0.7) ? CLIFF_VEIN[CLIFF_VEINS - 1 - (x & 1)] : CLIFF_VEIN[std::clamp(int(CLIFF_VEINS * (0.6 - 0.2 * t)) + ((x + y) & 1), 0, CLIFF_VEINS - 1)];
			int const width = t < (light ? 0.3 : 0.35) ? 2 : 1;
			for (int dx = 0; dx < width; dx++) {
				wall.Paint(x + dx, y, core, 0.8, 0.4);
			}
			if (t < 0.5 && wall.Rock(x + width, y)) {
				wall.Paint_Flat(x + width, y, CLIFF_EDGE[(x + y) % 6]);
			}
		}
	}
}


// Veins from above stop at the edge: a band along the top of the wall and short vines hanging a quarter down.
static void Cliff_Hang(CliffWall & wall, int x0, int x1, unsigned int seed, bool light, double grown)
{
	for (int x = x0; x <= x1 && !light && grown > 0.15; x++) {
		if (!wall.Has(x)) {
			continue;
		}
		int const top = wall.Foot_At(x) - wall.Height_At(x);
		int const band = int(3 + 3 * Cliff_Smooth(x, 41, 9.0));
		int const mass = int(1 + 1.5 * Cliff_Smooth(x, 42, 9.0));
		for (int y = top - mass; y < top + 2; y++) {
			wall.Paint(x, y, CLIFF_MASS[y > top - band + 1 ? 1 : 0], 0.8, 0.4);
		}
		static int const shift[3] = { -1, -3, -5 };
		static double const swing[3] = { 1.5, 2.0, 1.5 };
		for (int n = 0; n < 3; n++) {
			if (-shift[n] > band) {
				continue;
			}
			int const y = int(std::lround(top + shift[n] + swing[n] * std::sin(x / (4.0 + n) + n * 2.1)));
			unsigned char const * color = (x / 3 + n) % 4 == 0 ? CLIFF_VEIN[CLIFF_VEINS - 1 - n] : CLIFF_VEIN[CLIFF_VEINS / 2 + n];
			wall.Paint(x, y, color, 0.8, 0.4);
			if (n == 0) {
				wall.Paint_Flat(x, y + 1, CLIFF_EDGE[n]);
			}
		}
	}
	CliffRandom random(seed);
	for (int x = x0 + random.Int(0, 3); x <= x1; x += light ? random.Int(9, 15) : random.Int(3, 6)) {
		if (!wall.Has(x)) {
			continue;
		}
		int const top = wall.Foot_At(x) - wall.Height_At(x);
		double const length = wall.Height_At(x) * (light ? 0.18 : 0.25) * random.Range(0.5, 1.0) * grown;
		double fx = x;
		double turn = random.Range(-0.3, 0.3);
		for (int j = 0; j < int(length); j++) {
			turn = std::clamp(turn + random.Range(-0.3, 0.3), -0.6, 0.6);
			fx += turn;
			int const xi = int(std::lround(fx));
			if (!wall.Has(xi) || top + j > wall.Foot_At(xi) - wall.Height_At(xi) * 3 / 4) {
				break;
			}
			int const y = top + j;
			if (!wall.Rock(xi, y)) {
				continue;
			}
			double const t = j / std::max(1.0, length);
			unsigned char const * color = (j % 4 == 1 && t < 0.6) ? CLIFF_VEIN[CLIFF_VEINS - 1] : CLIFF_VEIN[std::max(0, int(CLIFF_VEINS * (0.6 - 0.2 * t)))];
			int const width = t < 0.4 ? 2 : 1;
			for (int dx = 0; dx < width; dx++) {
				wall.Paint(xi + dx, y, color, 0.8, 0.4);
			}
			if (t < 0.5) {
				wall.Paint_Flat(xi + width, y, CLIFF_EDGE[(xi + y) % 6]);
			}
		}
	}
}


void Veinhole_Draw_Cliff_Veins(CellClass const & cell, Point2D const & xpoint, Rect const & cliprect)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (!Veinhole_Vein_Cliffs() || cell.IsFogged || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2 || TacticalMap == nullptr) {
		return;
	}
	// Sides 0 and 1 are the walls behind a lower cell; 2 and 3 the walls below the front edges of a higher one.
	static Cell const other_cell[4] = { Cell(-1, 0), Cell(0, -1), Cell(1, 0), Cell(0, 1) };
	int drops[4] = { 0, 0, 0, 0 };
	bool any = false;
	for (int side = 0; side < 4; side++) {
		Cell const other = cell.CellID + other_cell[side];
		if (!Map.In_Radar(other)) {
			continue;
		}
		int const drop = side < 2 ? Map[other].Height - cell.Height : cell.Height - Map[other].Height;
		// Only a real cliff has a wall to cover; a bare height step has none.
		if (drop >= 2 && (cell.Is_Tile_Cliff() || Map[other].Is_Tile_Cliff())) {
			drops[side] = drop;
			any = true;
		}
	}
	if (!any) {
		return;
	}

	bool const veins = Solid_Veins(cell);
	// A cliff cell takes no veins, but shows the ones within two cells on the same level; in stairs and corners
	// the cells along a wall touch only other cliff cells.
	bool foot = false;
	Cell grower = cell.CellID;
	if (!veins && cell.Land_Type() != LAND_WATER && cell.Ramp == RAMP_NONE) {
		for (int dy = -2; dy <= 2 && !foot; dy++) {
			for (int dx = -2; dx <= 2 && !foot; dx++) {
				Cell const spot = cell.CellID + Cell(dx, dy);
				foot = Map.In_Radar(spot) && Solid_Veins(Map[spot]) && Map[spot].Height == cell.Height;
				if (foot) {
					grower = spot;
				}
			}
		}
	}
	if (!veins && !foot) {
		Cliff_Growth().erase(Pack_Cell(cell.CellID));
		return;
	}
	double const grown = Cliff_Grown(cell.CellID);
	if (grown <= 0.0) {
		return;
	}
	bool const last_level = Last_Level_Owner(VeinholeMonsterClass::Get_Vein_Owner_At(grower));

	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		return;
	}
	center += TacticalRect.Top_Left();

	// A foot cell shows the ground veins of its neighbors, but only where no rock stands, as the mockup did.
	// The rubble at the foot of a destroyable cliff is part of the cliff tile and keeps its look.
	if (foot && !cell.Is_Tile_Destroyable_Cliff()) {
		ShapeSet const * ground = (ShapeSet const *)OverlayTypes[OVERLAY_VEINS]->Get_Image_Data();
		if (ground != nullptr) {
			Rect const area = Intersect(Intersect(Rect(center.X - 26, center.Y - 14, 52, 28), cliprect), LogicalSurface->Get_Rect());
			std::vector<std::pair<int, unsigned short>> rock;
			unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
			if (bits != nullptr && area.Is_Valid()) {
				int const stride = LogicalSurface->Stride();
				for (int y = area.Y; y < area.Y + area.Height; y++) {
					unsigned short * row = (unsigned short *)(bits + y * stride);
					for (int x = area.X; x < area.X + area.Width; x++) {
						RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
						if (Cliff_Rock(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue()) || std::abs(x - center.X) / 24.0 + std::abs(y - center.Y) / 12.0 > 1.0 || Cliff_Hidden(cell, center, x, y)) {
							rock.push_back({y * stride + x * 2, row[x]});
						}
					}
				}
			}
			if (bits != nullptr) {
				LogicalSurface->Unlock();
			}
			if (area.Is_Valid()) {
				int const yoffset = LEVEL_PIXEL_H_1 * cell.Height;
				// The shape position is relative to the clip area handed to Draw_Shape.
				Point2D const point = Point2D(ISO_TILE_PIXEL_W / 2, ISO_TILE_PIXEL_H / 2 - 12 + TacticalRect.Y - yoffset) + xpoint - area.Top_Left();
				Draw_Shape(*LogicalSurface, *ColorSchemes[PlayerPtr->Scheme]->Converter, ground, OVERLAYDATA_FIRST_SOLID_VEIN + (cell.CellID.X + cell.CellID.Y) % 3, point, area, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA), 0, -2 - yoffset, ZGRAD_GROUND, cell.TileBrightness);
				bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
				if (bits != nullptr) {
					if (last_level) {
						int const stride = LogicalSurface->Stride();
						Point2D const origin = center - Point2D((cell.CellID.X - cell.CellID.Y) * 24, (cell.CellID.X + cell.CellID.Y) * 12);
						for (int y = area.Y; y < area.Y + area.Height; y++) {
							unsigned short * row = (unsigned short *)(bits + y * stride);
							for (int x = area.X; x < area.X + area.Width; x++) {
								RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
								if (Is_Vein_Orange(rgb, false) && Last_Level_Piece(x - origin.X, y - origin.Y)) {
									row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(Last_Level_Red(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue()));
								}
							}
						}
					}
					for (auto const & entry : rock) {
						*(unsigned short *)(bits + entry.first) = entry.second;
					}
					LogicalSurface->Unlock();
				}
			}
		}
	}

	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	CliffWall wall(bits, LogicalSurface->Stride(), LogicalSurface->Get_Rect(), cliprect);
	wall.Set_Cell(&cell, center);
	Point2D const origin = center - Point2D((cell.CellID.X - cell.CellID.Y) * 24, (cell.CellID.X + cell.CellID.Y) * 12);
	wall.Set_Last_Level(last_level, origin);
	for (int side = 0; side < 4; side++) {
		if (drops[side] == 0) {
			continue;
		}
		// The edge line of the wall's foot, on screen at the level of the lower cell.
		int const low = side < 2 ? 0 : drops[side] * LEVEL_PIXEL_H_1;
		int ex0, ey0, ex1, ey1;
		switch (side) {
			case 0: ex0 = center.X - 24; ey0 = center.Y; ex1 = center.X; ey1 = center.Y - 12; break;
			case 1: ex0 = center.X; ey0 = center.Y - 12; ex1 = center.X + 24; ey1 = center.Y; break;
			case 2: ex0 = center.X; ey0 = center.Y + 12 + low; ex1 = center.X + 24; ey1 = center.Y + low; break;
			default: ex0 = center.X - 24; ey0 = center.Y + low; ex1 = center.X; ey1 = center.Y + 12 + low; break;
		}
		// A destroyable cliff keeps its own look; it only takes light growth until it is blown into a slope.
		bool const dirt = cell.Is_Tile_Destroyable_Cliff() || Map[cell.CellID + other_cell[side]].Is_Tile_Destroyable_Cliff();
		// Measured a little wider than the cell, so vines from next to it may lean over the border.
		if (dirt) {
			wall.Measure_Dirt(ex0 - 6, ex1 + 6, ex0, ey0, ex1, ey1, drops[side] * LEVEL_PIXEL_H_1);
		} else {
			wall.Measure(ex0 - 6, ex1 + 6, ex0, ey0, ex1, ey1);
		}
		unsigned int const seed = (unsigned int)(cell.CellID.X * 7919 + cell.CellID.Y * 104729 + side * 13);
		if (side < 2) {
			Cliff_Climb(wall, ex0, ex1, seed, dirt, grown);
		} else {
			Cliff_Hang(wall, ex0, ex1, seed, dirt, grown);
		}
	}
	wall.Tidy();
	LogicalSurface->Unlock();
}


void Veinhole_Draw_Crushed(CellClass const & cell, Point2D const & xpoint, Rect const & cliprect, bool top)
{
	if (!Veinhole_Extension()) {
		return;
	}
	auto const found = Crushed().find(Pack_Cell(cell.CellID));
	if (found == Crushed().end() || cell.IsFogged || cell.Cell_Building() != nullptr || LogicalSurface == nullptr) {
		return;
	}
	CrushData const & crush = found->second;
	int const age = Frame - crush.Frame;
	if (age < 0 || age > CRUSH_TIME) {
		return;
	}
	int const yoffset = LEVEL_PIXEL_H_1 * cell.Height;
	Point2D const point = Point2D(ISO_TILE_PIXEL_W / 2, ISO_TILE_PIXEL_H / 2 - 12 + TacticalRect.Y - yoffset) + xpoint - cliprect.Top_Left();
	ConvertClass * dirt = ColorSchemes[PlayerPtr->Scheme]->Converter;
	ConvertClass * crystal = crush.Scheme >= 0 && crush.Scheme < ColorSchemes.Count() ? ColorSchemes[crush.Scheme]->Converter : nullptr;
	ShapeFlags_Type const flat = ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA);
	if (!top) {
		// A thin link the monster pushes back at once does not hide the grit; a regrown vein or new crystals do.
		bool const thin = cell.Overlay == OVERLAY_VEINS && cell.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN;
		if (crush.Veins && CrushShape != nullptr && (cell.Overlay == OVERLAY_NONE || thin)) {
			int const stage = std::min(3, age * 4 / CRUSH_TIME);
			bool const clip = Keep_Scar_Pixels(cell, cliprect, false);
			Draw_Shape(*LogicalSurface, *dirt, (ShapeSet const *)CrushShape, stage * 3 + (cell.CellID.X + cell.CellID.Y) % 3, point, cliprect, flat, 0, -2 - yoffset, ZGRAD_GROUND, cell.TileBrightness);
			if (clip) {
				Restore_Kept_Pixels();
			}
		}
		return;
	}
	// The crystals burst and fall for a second and a half, then their glittering dust fades on the ground.
	int const burst = TICKS_PER_SECOND * 3 / 2;
	int const glitter = TICKS_PER_SECOND * 10;
	if (crystal != nullptr && ShatterShape != nullptr && age < glitter) {
		int const frame = age < burst ? age * 8 / burst : 8 + std::min(3, (age - burst) * 4 / (glitter - burst));
		Draw_Shape(*LogicalSurface, *crystal, (ShapeSet const *)ShatterShape, frame, point, cliprect, flat, 0, -2 - yoffset, ZGRAD_GROUND, cell.TileBrightness);
	}
	if (DustShape != nullptr && age < CRUSH_DUST) {
		int const frame = age * 10 / CRUSH_DUST;
		// The cloud's art sits high in its frame; lowered, the dust hangs over the scar itself and stays inside it.
		Point2D const above = point + Point2D(0, 14);
		ShapeFlags_Type const haze = ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_TRANSLUCENT50);
		bool const clip = Keep_Scar_Pixels(cell, cliprect, false);
		if (crush.Veins) {
			Draw_Shape(*LogicalSurface, *dirt, (ShapeSet const *)DustShape, frame, above, cliprect, haze, 0, 0, ZGRAD_GROUND, cell.TileBrightness);
		}
		if (crystal != nullptr) {
			Draw_Shape(*LogicalSurface, *crystal, (ShapeSet const *)DustShape, 10 + frame, above, cliprect, haze, 0, 0, ZGRAD_GROUND, cell.TileBrightness);
		}
		if (clip) {
			Restore_Kept_Pixels();
		}
	}
}


static void Update_Crushed(void)
{
	SonicScars().erase(std::remove_if(SonicScars().begin(), SonicScars().end(), [](ScarData const & scar) {
		return(Frame - scar.Frame > CRUSH_TIME + 1 || Frame < scar.Frame);
	}), SonicScars().end());
	for (auto entry = Crushed().begin(); entry != Crushed().end();) {
		int const age = Frame - entry->second.Frame;
		// Dust drifts every other frame; the settled grit fades a little every second.
		if (age <= CRUSH_TIME + 1 && (age <= CRUSH_DUST + 1 ? Frame % 2 == 0 : Frame % TICKS_PER_SECOND == 0)) {
			Dirty_Cell(Unpack_Cell(entry->first));
		}
		entry = age > CRUSH_TIME + 1 || age < 0 ? Crushed().erase(entry) : std::next(entry);
	}
}


// The monster a vein cell belongs to, either on the ground or under Tiberium.
static VeinholeMonsterClass * Vein_Owner(int packed)
{
	auto const under = Under().find(packed);
	if (under != Under().end()) {
		return(Under_Owner(under->second));
	}
	return(VeinholeMonsterClass::Get_Vein_Owner_At(Unpack_Cell(packed)));
}


// Walks the veins of one monster from a cell, heading for its mouth first. Reaching the mouth means the piece is
// still linked and its cells are freed from any cut off mark; otherwise every cell walked is cut off. The walk
// covers only the piece around the cut, never the whole map.
static void Check_Piece(VeinholeMonsterClass const * monster, int start)
{
	if (monster == nullptr || monster->IsDead || !Conducts(monster, start)) {
		return;
	}
	Cell const mouth = monster->CellID;
	auto const away = [&](int packed) {
		Cell const cell = Unpack_Cell(packed);
		return(std::max(abs(cell.X - mouth.X), abs(cell.Y - mouth.Y)));
	};
	std::unordered_set<int> seen;
	std::vector<std::pair<int, int>> open;
	seen.insert(start);
	open.push_back({away(start), start});
	bool linked = false;
	while (!open.empty() && !linked) {
		std::pop_heap(open.begin(), open.end(), std::greater<>());
		int const packed = open.back().second;
		open.pop_back();
		Cell const cell = Unpack_Cell(packed);
		for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
			Cell const next = ::Adjacent_Cell(cell, (FacingType)facing);
			int const beside = Pack_Cell(next);
			if (abs(next.X - mouth.X) <= 1 && abs(next.Y - mouth.Y) <= 1) {
				linked = true;
				break;
			}
			if (Map.In_Radar(next) && seen.count(beside) == 0 && Conducts(monster, beside)) {
				seen.insert(beside);
				open.push_back({away(beside), beside});
				std::push_heap(open.begin(), open.end(), std::greater<>());
			}
		}
	}
	for (int packed : seen) {
		if (linked) {
			if (Severed().erase(packed) != 0) {
				Dirty_Cell(Unpack_Cell(packed));
			}
		} else if (Severed().count(packed) == 0) {
			Severed()[packed] = Frame;
		}
	}
}


// Thin veins of the monster that only touch cut off cells are cut off too.
static void Sever_Thin_Edges(void)
{
	std::vector<int> thin;
	for (auto const & entry : Severed()) {
		Cell const cell = Unpack_Cell(entry.first);
		for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
			Cell const next = ::Adjacent_Cell(cell, (FacingType)facing);
			CellClass const & cellptr = Map[next];
			int const beside = Pack_Cell(next);
			if (Map.In_Radar(next) && cellptr.Overlay == OVERLAY_VEINS && cellptr.OverlayData < OVERLAYDATA_FIRST_SOLID_VEIN && Severed().count(beside) == 0) {
				bool alive = false;
				for (int around = FACING_FIRST; around < FACING_COUNT && !alive; around += FACING_90) {
					Cell const other = ::Adjacent_Cell(next, (FacingType)around);
					CellClass const & otherptr = Map[other];
					int const packed = Pack_Cell(other);
					alive = Severed().count(packed) == 0 && ((otherptr.Overlay == OVERLAY_VEINS && otherptr.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) || Under().count(packed) != 0);
				}
				if (!alive) {
					thin.push_back(beside);
				}
			}
		}
	}
	for (int packed : thin) {
		Severed().emplace(packed, Frame);
	}
}


// Checks the cuts that waited long enough, then lets cut off veins wither and fall away.
static void Update_Severed(void)
{
	if (Frame % (TICKS_PER_SECOND * 10) == 0) {
		for (auto entry = Scars().begin(); entry != Scars().end();) {
			entry = Frame >= entry->second ? Scars().erase(entry) : std::next(entry);
		}
	}
	std::vector<std::pair<int, int>> & pending = Pending_Cuts();
	if (!pending.empty() && Frame - pending.front().second >= SEVER_DELAY) {
		std::vector<std::pair<int, int>> later;
		std::unordered_set<int> done;
		for (auto const & cut : pending) {
			if (Frame - cut.second < SEVER_DELAY) {
				later.push_back(cut);
				continue;
			}
			Cell const cell = Unpack_Cell(cut.first);
			for (int facing = -1; facing < FACING_COUNT; facing += (facing < 0 ? 1 : FACING_90)) {
				Cell const next = facing < 0 ? cell : ::Adjacent_Cell(cell, (FacingType)facing);
				int const packed = Pack_Cell(next);
				if (!Map.In_Radar(next) || !done.insert(packed).second) {
					continue;
				}
				Check_Piece(Vein_Owner(packed), packed);
			}
		}
		pending.swap(later);
		Sever_Thin_Edges();
	}
	if (Severed().empty() || Frame % TICKS_PER_SECOND != 0) {
		return;
	}
	// At most a few cells a second, so falling away never costs a frame.
	int dropped = 0;
	// Veins cut off long enough fall away, a few stages at a time; a cell of a dead monster is left to its own end.
	for (auto entry = Severed().begin(); entry != Severed().end();) {
		Cell const cell = Unpack_Cell(entry->first);
		CellClass & cellptr = Map[cell];
		VeinholeMonsterClass * owner = Vein_Owner(entry->first);
		bool const under = Under().count(entry->first) != 0;
		if ((cellptr.Overlay != OVERLAY_VEINS && !under) || owner == nullptr || owner->IsDead) {
			Dirty_Cell(cell);
			entry = Severed().erase(entry);
			continue;
		}
		if (dropped < 10 && Frame - entry->second >= SEVER_WITHER && Hash_Fraction(51, entry->first, Frame, 0) < 0.2) {
			dropped++;
			if (under) {
				Veinhole_Cut_Veins(cell);
			} else if (cellptr.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
				owner->Reduce_Veins_At(&cellptr);
			} else {
				Clear_Thin_Vein(cell, owner);
			}
			Dirty_Cell(cell);
		}
		++entry;
	}
}


void Veinhole_Vein_Grew(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (Severed().empty()) {
		return;
	}
	// A vein grown beside cut off veins may link them back: check that piece again.
	for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
		int const beside = Pack_Cell(::Adjacent_Cell(cell, (FacingType)facing));
		if (Severed().count(beside) != 0) {
			Check_Piece(Vein_Owner(beside), beside);
		}
	}
}


bool Veinhole_May_Grow_At(VeinholeMonsterClass const * monster, Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(true);
	}
	if (Severed().empty() && Pending_Cuts().empty() && Scars().empty()) {
		return(true);
	}
	int const packed = Pack_Cell(cell);
	if (Severed().count(packed) != 0) {
		return(false);
	}
	auto const scar = Scars().find(packed);
	if (scar != Scars().end()) {
		if (Frame < scar->second) {
			return(false);
		}
		Scars().erase(scar);
	}
	if (abs(cell.X - monster->CellID.X) <= 2 && abs(cell.Y - monster->CellID.Y) <= 2) {
		return(true);
	}
	// A cell grows only from a living vein of the same monster beside it, never out of bare ground.
	for (int facing = FACING_FIRST; facing < FACING_COUNT; facing += FACING_90) {
		Cell const next = ::Adjacent_Cell(cell, (FacingType)facing);
		int const beside = Pack_Cell(next);
		if (Map.In_Radar(next) && Severed().count(beside) == 0 && Conducts(monster, beside)) {
			return(true);
		}
	}
	return(false);
}


static void Dirty_Feeding(void)
{
	if (Frame % TICKS_PER_SECOND == 0) {
		for (auto const & entry : Charred()) {
			Dirty_Cell(Unpack_Cell(entry.first));
		}
		for (auto const & entry : Severed()) {
			Dirty_Cell(Unpack_Cell(entry.first));
		}
	}
	Monsters().For_Each([](AbstractClass * object, VeinholeData & data) {
		VeinholeMonsterClass const * monster = (VeinholeMonsterClass const *)object;
		if (!monster->IsDead && Frame <= data.ClosedUntil + 1) {
			Point2D c;
			TacticalMap->Coord_To_Pixel(monster->Center_Coord(), c);
			TacticalMap->Register_Dirty_Area(Rect(c.X - 84, c.Y - 76, 168, 120) - TacticalRect.Top_Left());
		}
		if (monster->IsDead || ((data.Fields.empty() || !Rules_For(Veinhole_Level(monster)).EatsTiberium) && data.Silos.empty())) {
			return;
		}
		Point2D b;
		TacticalMap->Coord_To_Pixel(Coord(monster->CellID, Map.Get_Height_GL(Coord(monster->CellID, 0))), b);
		std::vector<std::array<int, 3>> all = data.Fields;
		all.insert(all.end(), data.Silos.begin(), data.Silos.end());
		for (std::array<int, 3> const & field : all) {
			Cell const from(short(field[0] / 16), short(field[1] / 16));
			Point2D a;
			TacticalMap->Coord_To_Pixel(Coord(from, Map.Get_Height_GL(Coord(from, 0))), a);
			Rect area(std::min(a.X, b.X) - CELL_PIXEL_W * 2, std::min(a.Y, b.Y) - CELL_PIXEL_W * 2,
				abs(a.X - b.X) + CELL_PIXEL_W * 4, abs(a.Y - b.Y) + CELL_PIXEL_W * 4);
			TacticalMap->Register_Dirty_Area(area - TacticalRect.Top_Left());
		}
	});
}


// A monster whose veins entwine a fuel building (Ext.VeinholeFuel=) sucks its store the way it sucks a silo.
static void Feed_On_Fuel(BuildingClass * building, int full)
{
	auto const type = Fuel_Types().find(std::string((char const *)building->Class->IniName));
	if (type == Fuel_Types().end() || General.FuelBite <= 0) {
		return;
	}
	EntwineData const * entwine = Entwined().Find(building);
	if (entwine == nullptr || entwine->Progress < full) {
		return;
	}
	FuelData & fuel = Fuel_Left().Fetch(building);
	if (fuel.Left < 0) {
		fuel.Left = type->second;
	}
	if (fuel.Left <= 0) {
		return;
	}
	VeinholeMonsterClass * owner = nullptr;
	Cell const origin = building->Get_Cell();
	for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL && owner == nullptr; list++) {
		if (Is_Entwining_Vein(origin + *list)) {
			owner = VeinholeMonsterClass::Get_Vein_Owner_At(origin + *list);
		}
	}
	if (owner == nullptr || owner->IsDead || Is_Closed(owner)) {
		return;
	}
	VeinholeData & data = Monsters().Fetch(owner);
	bool const sucks = Rules_For(data.Level).EatsTiberium;
	if (sucks) {
		Coord const center = building->Center_Coord();
		data.Silos.push_back({int(center.X * 16 / CELL_LEPTON_W), int(center.Y * 16 / CELL_LEPTON_H), FUEL_FOOD});
	}
	if (Frame % General.FeedRate >= ENTWINE_STEP) {
		return;
	}
	int const value = std::min(General.FuelBite, fuel.Left);
	fuel.Left -= value;
	if (sucks) {
		data.Food += value;
	}
	data.Grown += value;
	DebugString("VEINHOLE %d,%d %s %d of the fuel of %s, %d left\n", owner->CellID.X, owner->CellID.Y, sucks ? "ate" : "rotted", value, (char const *)building->Class->IniName, fuel.Left);
}


// A monster whose veins hold a silo or refinery sucks the Tiberium stored in it, which feeds it as a field would.
static void Feed_On_Store(BuildingClass * building, int full)
{
	EntwineData const * entwine = Entwined().Find(building);
	if (entwine == nullptr || entwine->Progress < full || General.SiloBite <= 0 || building->Storage.Get_Total_Amount() <= 0) {
		return;
	}
	VeinholeMonsterClass * owner = nullptr;
	Cell const origin = building->Get_Cell();
	for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL && owner == nullptr; list++) {
		if (Is_Entwining_Vein(origin + *list)) {
			owner = VeinholeMonsterClass::Get_Vein_Owner_At(origin + *list);
		}
	}
	if (owner == nullptr || owner->IsDead || Is_Closed(owner)) {
		return;
	}
	int const slot = building->Storage.First_Used_Slot();
	if (slot < 0 || slot >= Tiberiums.Count()) {
		return;
	}
	VeinholeData & data = Monsters().Fetch(owner);
	// The lower levels suck the store to the mouth; the last one lets it rot red where it lies, which feeds it all the same.
	bool const sucks = Rules_For(data.Level).EatsTiberium;
	if (sucks) {
		Coord const center = building->Center_Coord();
		data.Silos.push_back({int(center.X * 16 / CELL_LEPTON_W), int(center.Y * 16 / CELL_LEPTON_H), slot});
	}
	if (Frame % General.FeedRate >= ENTWINE_STEP) {
		return;
	}
	HouseClass * house = building->House;
	int const amount = building->Storage.Decrease_Amount(General.SiloBite, slot);
	house->Tiberium.Decrease_Amount(amount, slot);
	// The silo shows how full it is, so it is drawn again.
	building->Mark(MARK_CHANGE);
	int const value = amount * Tiberiums[slot]->CreditValue;
	if (sucks) {
		data.Food += value;
	}
	data.Grown += value;
	DebugString("VEINHOLE %d,%d %s %d of the store of %s\n", owner->CellID.X, owner->CellID.Y, sucks ? "ate" : "rotted", value, (char const *)building->Class->IniName);
	if (house == PlayerPtr && value > 0 && Frame - Store_Warned() > TICKS_PER_MINUTE) {
		Store_Warned() = Frame;
		Session.Messages.Add_Message(NULL, 0, "Tiberium stores draining.", PlayerPtr->Scheme,
			TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), 1200);
		Submit_Radar_Event(RADAREVENT_ENEMY_SENSED, building->Get_Cell());
	}
}


static void Update_Eggs(void);


void Veinhole_Update_Buildings(void)
{
	if (!Veinhole_Extension()) {
		return;
	}
	Update_Crate_Drops();
	if (TacticalMap != nullptr) {
		Dirty_Feeding();
	}
	if (Frame % ENTWINE_STEP != 0) {
		return;
	}
	Update_Under();
	Spread_Under();
	Update_Train_Stands();
	Find_Fields();
	Update_Firestorm();
	Update_Crushed();
	Update_Severed();
	Update_Red_Tiberium();
	Update_Eggs();
	int const full = Entwine_Full();
	Monsters().For_Each([](AbstractClass *, VeinholeData & data) {
		data.Silos.clear();
	});
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (building->IsInLimbo || building->Strength <= 0 || building->Class->IsWall || building->Class->IsFirestormWall || building->Class->IsInvisibleInGame || Is_Monster_Part(building)) {
			continue;
		}
		Feed_On_Store(building, full);
		Feed_On_Fuel(building, full);
		int total = 0;
		int covered = 0;
		Cell const origin = building->Get_Cell();
		for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
			total++;
			covered += Is_Entwining_Vein(origin + *list);
		}
		bool const growing = TestHold || (total > 0 && covered * 100 >= total * General.EntwineShare);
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
			building->IsRepairing = false;
			if (entwine.Bypass > 0) {
				entwine.Bypass = std::max(0, entwine.Bypass - ENTWINE_STEP);
				building->Mark(MARK_CHANGE);
				if (entwine.Bypass == 0) {
					building->Power_Off();
					DebugString("VEINHOLE bypass of %s ended\n", (char const *)building->Class->IniName);
				}
			}
			if (entwine.Bypass == 0) {
				// The stun is renewed while the veins hold the building, so it is off as after an EMP, and wakes once they go.
				building->StunDuration = std::max(building->StunDuration, ENTWINE_STEP + 5);
				// An entwined building stands still: every one of its animations is frozen, powered or not.
				for (int banim = 0; banim < BANIM_COUNT; banim++) {
					if (building->Anims[banim] != nullptr) {
						building->Anims[banim]->Disable();
					}
				}
			}
		} else if (before >= full) {
			entwine.Bypass = 0;
			for (int banim = 0; banim < BANIM_COUNT; banim++) {
				if (building->Anims[banim] != nullptr && (!building->Class->AnimData[banim].Powered || building->Is_Powered_On())) {
					building->Anims[banim]->Enable();
				}
			}
			// The stun is renewed while the veins stay; once they are cut it runs out and the building powers on.
			building->StunDuration = std::max(building->StunDuration, ENTWINE_STEP + 5);
		}
		if (entwine.Progress == 0) {
			Entwined().Remove(building);
		}
	}
}


void Veinhole_Test_Entwine(int percent)
{
	TestHold = percent >= 100;
	for (int index = 0; index < Buildings.Count(); index++) {
		Entwined().Fetch(Buildings[index]).Progress = Entwine_Full() * std::clamp(percent, 0, 100) / 100;
	}
}


int Veinhole_Test_Fill(Cell const & center, int count)
{
	int placed = 0;
	for (int ring = 1; ring < 256 && placed < count; ring++) {
		for (int dy = -ring; dy <= ring && placed < count; dy++) {
			for (int dx = -ring; dx <= ring && placed < count; dx++) {
				if (std::max(abs(dx), abs(dy)) != ring) {
					continue;
				}
				Cell const cell(short(center.X + dx), short(center.Y + dy));
				if (!Map.In_Local_Radar(cell)) {
					continue;
				}
				CellClass & cellptr = Map[cell];
				if (cellptr.Overlay != OVERLAY_NONE || cellptr.Cell_Building() != nullptr || cellptr.Cell_Terrain() != nullptr || !cellptr.Can_Place_Veins()) {
					continue;
				}
				cellptr.Place_Veins();
				placed += cellptr.Overlay == OVERLAY_VEINS;
			}
		}
	}
	VeinholeMonsterClass::Init_Vein_Growth_System(true);
	return(placed);
}


int Veinhole_Test_Cover(BuildingClass const * building)
{
	int total = 0;
	int covered = 0;
	Cell const origin = building->Get_Cell();
	for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
		total++;
		covered += Is_Entwining_Vein(origin + *list);
	}
	return(total > 0 ? covered * 100 / total : 0);
}


bool Veinhole_Test_Feed(Cell const & cell, int food, int percent)
{
	VeinholeMonsterClass * monster = VeinholeMonsterClass::Get_Monster_At(cell);
	if (monster == nullptr || monster->IsDead) {
		return(false);
	}
	Monsters().Fetch(monster).Food += food;
	if (percent >= 0) {
		monster->Strength = std::max(1, Veinhole_Type(monster)->MaxStrength * percent / 100);
	}
	return(true);
}


void Veinhole_Test_Report(void)
{
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[index];
		VeinholeData const * data = Monsters().Find(monster);
		DebugString("VEINHOLE report %d,%d level=%d food=%d grown=%d veins=%d limit=%d silos=%d land=%d held=%d age=%d\n", monster->CellID.X, monster->CellID.Y,
			Veinhole_Level(monster), data != nullptr ? data->Food : 0, data != nullptr ? data->Grown : 0, monster->VeinCount, Vein_Limit(monster),
			data != nullptr ? (int)data->Silos.size() : 0, Land_Cells(),
			data != nullptr && data->VeinsFrame >= 0 ? Frame - data->VeinsFrame : -1, data != nullptr ? Frame - data->LevelFrame : 0);
	}
}


int Veinhole_Entwine_Percent(BuildingClass const * building)
{
	if (!Veinhole_Extension()) {
		return(0);
	}
	EntwineData const * data = Entwined().Find(building);
	return(data == nullptr ? 0 : data->Progress * 100 / Entwine_Full());
}


bool Veinhole_Building_Held(BuildingClass const * building)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	EntwineData const * data = Entwined().Find(building);
	return(data != nullptr && data->Progress >= Entwine_Full());
}


bool Veinhole_Building_Disabled(BuildingClass const * building)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	EntwineData const * data = Entwined().Find(building);
	return(data != nullptr && data->Progress >= Entwine_Full() && data->Bypass == 0);
}


int Veinhole_Bypass_Left(BuildingClass const * building)
{
	if (!Veinhole_Extension()) {
		return(0);
	}
	EntwineData const * data = Entwined().Find(building);
	return(data == nullptr ? 0 : data->Bypass);
}


bool Veinhole_Factory_Held(HouseClass const * house, TechnoTypeClass const * type)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (type == nullptr) {
		return(false);
	}
	bool held = false;
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass const * building = Buildings[index];
		if (building->House != house || building->IsInLimbo || building->Strength <= 0 || !building->Class->Serves_Queue(type->Production_Queue())) {
			continue;
		}
		if (!Veinhole_Building_Disabled(building)) {
			return(false);
		}
		held = true;
	}
	return(held);
}


bool Veinhole_Engineer_Bypass(BuildingClass * building)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (!Veinhole_Building_Disabled(building)) {
		return(false);
	}
	// Veins whose monster is dead no longer grow back: the engineer tears them from under the building for good.
	bool dead_only = true;
	Cell const origin = building->Get_Cell();
	for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
		VeinholeMonsterClass const * owner = VeinholeMonsterClass::Get_Vein_Owner_At(origin + *list);
		if (Is_Entwining_Vein(origin + *list) && owner != nullptr && !owner->IsDead) {
			dead_only = false;
		}
	}
	if (dead_only) {
		for (Cell const * list = building->Class->Occupy_List(); *list != REFRESH_EOL; list++) {
			CellClass & cellptr = Map[origin + *list];
			if (cellptr.Overlay == OVERLAY_VEINS) {
				cellptr.Overlay = OVERLAY_NONE;
				cellptr.OverlayData = 0;
				cellptr.Recalc_Attributes();
			}
		}
		Entwined().Remove(building);
		building->StunDuration = 1;
		for (int banim = 0; banim < BANIM_COUNT; banim++) {
			if (building->Anims[banim] != nullptr && (!building->Class->AnimData[banim].Powered || building->Is_Powered_On())) {
				building->Anims[banim]->Enable();
			}
		}
		building->Mark(MARK_CHANGE);
		DebugString("VEINHOLE engineer freed %s from dead veins\n", (char const *)building->Class->IniName);
		return(true);
	}
	Entwined().Fetch(building).Bypass = General.BypassTime * TICKS_PER_SECOND;
	// The stun runs out on the next tick, which powers the building on again.
	building->StunDuration = 1;
	for (int banim = 0; banim < BANIM_COUNT; banim++) {
		if (building->Anims[banim] != nullptr && (!building->Class->AnimData[banim].Powered || building->Is_Powered_On())) {
			building->Anims[banim]->Enable();
		}
	}
	DebugString("VEINHOLE engineer bypassed the veins of %s\n", (char const *)building->Class->IniName);
	return(true);
}


int Veinhole_Building_Light(BuildingClass const * building)
{
	if (!Veinhole_Extension()) {
		return(0);
	}
	return(-Veinhole_Entwine_Percent(building) * 4);
}


BuildingClass const * Veinhole_Anim_Building(AnimClass const * anim)
{
	if (!Veinhole_Extension()) {
		return(nullptr);
	}
	BuildingClass const * found = nullptr;
	Entwined().For_Each([anim, &found](AbstractClass * object, EntwineData & data) {
		BuildingClass const * building = (BuildingClass const *)object;
		for (int i = 0; i < BANIM_COUNT && found == nullptr && data.Progress > 0; i++) {
			if (building->Anims[i] == anim) {
				found = building;
			}
		}
	});
	return(found);
}


static void Egg_Object_Gone(AbstractClass const * object);
static void Egg_Destroyed(std::vector<VeinholeEgg>::iterator entry);


static std::unordered_set<void const *> & Super_Bullets(void);


void Veinhole_Object_Destroyed(AbstractClass const * object)
{
	Super_Bullets().erase(object);
	std::erase_if(Pulled(), [object](auto const & entry) {
		return(static_cast<AbstractClass const *>(entry.first) == object);
	});
	Egg_Object_Gone(object);
	Entwined().Remove(object);
	Fuel_Left().Remove(object);
	Train_Stands().Remove(object);
	Monsters().For_Each([object](AbstractClass *, VeinholeData & data) {
		for (VeinholeGrab & grab : data.Grabs) {
			if (grab.Victim == object) {
				grab = VeinholeGrab();
			}
		}
		for (VeinholeCrush & crush : data.Crushes) {
			if (crush.Victim == object) {
				crush = VeinholeCrush();
			}
		}
		for (int index = 0; index < MAX_GRABS; index++) {
			VeinholeStab & stab = data.Stabs[index];
			if (stab.Body == object) {
				// Shot off: the prey goes free and the tentacle grows back after a while.
				stab = VeinholeStab();
				data.StabRegrow[index] = Frame + General.StabRegrowSeconds * TICKS_PER_SECOND;
				DebugString("VEINHOLE f=%d red tentacle %d shot off\n", Frame, index);
			} else if (stab.Victim == object) {
				stab.Victim = nullptr;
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


//---------------------------------------------------------------------------------------------
// Crates left by killed monsters, keyed by cell.

// Where monsters died: the packed cell and the frame of death.
static std::vector<std::pair<int, int>> & Pits(void)
{
	static std::vector<std::pair<int, int>> pits;
	return(pits);
}


static std::vector<std::pair<int, int>> & Crates(void)
{
	static std::vector<std::pair<int, int>> crates;
	return(crates);
}


bool Veinhole_Dead_Pit_Vein(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	for (auto const & pit : Pits()) {
		Cell const center = Unpack_Cell(pit.first);
		if (abs(cell.X - center.X) <= 2 && abs(cell.Y - center.Y) <= 2) {
			return(true);
		}
	}
	return(false);
}


// Crates still to fall into the pits of dead monsters: the pit cell with the money, and the frame each falls.
static std::vector<std::pair<int, int>> & Crate_Drops(void)
{
	static std::vector<std::pair<int, int>> drops;
	return(drops);
}


static std::vector<std::pair<int, int>> & Crate_Drop_Frames(void)
{
	static std::vector<std::pair<int, int>> frames;
	return(frames);
}


// Ticks after the body is gone before its crate lies on the floor of the pit.
static int const CRATE_DELAY = 22;


// Lays the crate on the floor of the pit once the body is gone; a unit standing there holds it back a while.
static void Update_Crate_Drops(void)
{
	for (std::size_t i = 0; i < Crate_Drops().size() && i < Crate_Drop_Frames().size();) {
		Cell const cell = Unpack(Crate_Drops()[i].first);
		int const money = Crate_Drops()[i].second;
		if (Frame < Crate_Drop_Frames()[i].second || Map[cell].Cell_Object() != nullptr || Rule->WoodCrateImg == nullptr) {
			i++;
			continue;
		}
		Crate_Drops().erase(Crate_Drops().begin() + i);
		Crate_Drop_Frames().erase(Crate_Drop_Frames().begin() + i);
		Map[cell].Overlay = OVERLAY_NONE;
		Map[cell].OverlayData = 0;
		ScenarioInit++;
		new OverlayClass(Rule->WoodCrateImg, cell);
		ScenarioInit--;
		Map[cell].Recalc_Attributes();
		if (Map[cell].Overlay != OVERLAY_NONE && OverlayTypes[Map[cell].Overlay] == Rule->WoodCrateImg) {
			Crates().push_back({Pack(cell), money});
			DebugString("VEINHOLE crate %d at %d,%d\n", money, cell.X, cell.Y);
		}
	}
}


//---------------------------------------------------------------------------------------------
// Eggs
//---------------------------------------------------------------------------------------------

// Eggs belong to the passive Neutral house, or to the first passive house a map has.
static HouseClass * Egg_House(void)
{
	HouseClass * passive = nullptr;
	for (int index = 0; index < Houses.Count(); index++) {
		HouseClass * house = Houses[index];
		if (house == nullptr || !house->Class->IsMultiplayPassive) {
			continue;
		}
		if (stricmp(house->Class->IniName, "Neutral") == 0) {
			return(house);
		}
		if (passive == nullptr) {
			passive = house;
		}
	}
	return(passive);
}


// The root of a red tentacle: on the edge of the 5x5 field round the head, or of the 3x3 field round a guarded egg,
// on the side of the prey. A cell the building cannot stand on leaves the tentacle without one.
static BuildingClass * Raise_Stab_Body(VeinholeMonsterClass const * monster, TechnoClass const * target, int egg)
{
	StructType const kind = BuildingTypeClass::From_Name(General.StabBodyName.c_str());
	HouseClass * house = Egg_House();
	if (kind == STRUCT_NONE || house == nullptr) {
		return(nullptr);
	}
	Cell const origin = egg >= 0 ? Unpack_Cell(egg) : monster->CellID;
	int const ring = egg >= 0 ? 1 : 2;
	Cell const at = target->Get_Cell();
	int const dx = at.X - origin.X;
	int const dy = at.Y - origin.Y;
	int const most = std::max(1, std::max(abs(dx), abs(dy)));
	Cell const root(short(origin.X + (int)std::lround(double(dx) * ring / most)), short(origin.Y + (int)std::lround(double(dy) * ring / most)));
	if (!Map.In_Radar(root) || Map[root].Cell_Building() != nullptr) {
		return(nullptr);
	}
	BuildingClass * body = (BuildingClass *)BuildingTypes[kind]->Create_One_Of(house);
	if (body == nullptr) {
		return(nullptr);
	}
	if (!body->Unlimbo(root)) {
		delete body;
		return(nullptr);
	}
	return(body);
}


static bool Is_Red_Cell(Cell const & cell)
{
	return(Map.In_Radar(cell) && Red_Tiberium() != TIBERIUM_NONE && Map[cell].Tiberium_Type_Here() == Red_Tiberium());
}


// A free middle of a full 3x3 field of red Tiberium over the monster's veins, far enough from other monsters and eggs.
static bool Egg_Field_At(Cell const & center, VeinholeMonsterClass const * mother)
{
	auto const under = Under().find(Pack_Cell(center));
	if (under == Under().end() || Under_Owner(under->second) != mother) {
		return(false);
	}
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			if (!Is_Red_Cell(Cell(short(center.X + dx), short(center.Y + dy)))) {
				return(false);
			}
		}
	}
	CellClass const & cellptr = Map[center];
	if (cellptr.Cell_Object() != nullptr || cellptr.Cell_Building() != nullptr || cellptr.Cell_Terrain() != nullptr) {
		return(false);
	}
	int const spacing = General.EggSpacing * General.EggSpacing;
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[index];
		int const dx = monster->CellID.X - center.X;
		int const dy = monster->CellID.Y - center.Y;
		if (!monster->IsDead && dx * dx + dy * dy < spacing) {
			return(false);
		}
	}
	for (VeinholeEgg const & egg : Eggs()) {
		Cell const other = Unpack_Cell(egg.Center);
		int const dx = other.X - center.X;
		int const dy = other.Y - center.Y;
		if (dx * dx + dy * dy < spacing) {
			return(false);
		}
	}
	return(true);
}


// Clears what grows on a cell the egg takes: the overlay, a vein waiting under crystals and red growth. A solid
// vein leaves its monster's count.
static void Clear_Egg_Cell(Cell const & cell)
{
	CellClass & cellptr = Map[cell];
	if (cellptr.Overlay == OVERLAY_VEINS && cellptr.OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
		VeinholeMonsterClass * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
		if (owner != nullptr && owner->VeinCount > 0) {
			owner->VeinCount--;
		}
	}
	cellptr.Overlay = OVERLAY_NONE;
	cellptr.OverlayData = 0;
	Under().erase(Pack_Cell(cell));
	Red_Progress().erase(Pack_Cell(cell));
	cellptr.Recalc_Attributes();
}


static bool Lay_Egg(VeinholeMonsterClass * mother, Cell const & cell)
{
	StructType const kind = BuildingTypeClass::From_Name(General.EggTypeName.c_str());
	HouseClass * house = Egg_House();
	if (kind == STRUCT_NONE || house == nullptr) {
		return(false);
	}
	BuildingClass * object = (BuildingClass *)BuildingTypes[kind]->Create_One_Of(house);
	if (object == nullptr) {
		return(false);
	}
	// The egg takes the crystal of its own cell first.
	Clear_Egg_Cell(cell);
	Dirty_Cell(cell);
	if (!object->Unlimbo(cell)) {
		delete object;
		return(false);
	}
	VeinholeEgg egg;
	egg.Object = object;
	egg.Center = Pack_Cell(cell);
	egg.Mother = mother;
	egg.Born = Frame;
	egg.Left = General.EggHatchSeconds * TICKS_PER_SECOND;
	egg.NextBite = Frame + General.EggBiteSeconds * TICKS_PER_SECOND;
	Eggs().push_back(egg);
	DebugString("VEINHOLE f=%d %d,%d lays an egg at %d,%d\n", Frame, mother->CellID.X, mother->CellID.Y, cell.X, cell.Y);
	return(true);
}


static void Lay_Eggs(void)
{
	if (Red_Tiberium() == TIBERIUM_NONE) {
		return;
	}
	int population = (int)Eggs().size();
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		population += !VeinholeMonsterClass::VeinholeMonsters[index]->IsDead;
	}
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		VeinholeMonsterClass * monster = VeinholeMonsterClass::VeinholeMonsters[index];
		VeinholeData * data = Monsters().Find(monster);
		if (data == nullptr) {
			continue;
		}
		// Only a living monster of the laying level lays, never while a pulse keeps it closed.
		if (monster->IsDead || Dying_Ticks(monster) >= 0 || Is_Closed(monster) || !Rules_For(data->Level).LaysEggs) {
			data->EggFields.clear();
			continue;
		}
		std::unordered_map<int, int> fields;
		for (auto const & entry : Under()) {
			if (Under_Owner(entry.second) != monster || !Egg_Field_At(Unpack_Cell(entry.first), monster)) {
				continue;
			}
			auto const seen = data->EggFields.find(entry.first);
			fields[entry.first] = seen != data->EggFields.end() ? seen->second : Frame;
		}
		data->EggFields.swap(fields);
		int const age = Frame - data->LevelFrame;
		int allowed = 0;
		for (int minutes : General.EggMinutes) {
			allowed += minutes >= 0 && age >= minutes * 60 * TICKS_PER_SECOND;
		}
		int laid = 0;
		for (VeinholeEgg const & egg : Eggs()) {
			laid += egg.Mother == monster;
		}
		if (laid >= allowed || Frame < data->EggPause || population >= General.EggMonsterLimit) {
			continue;
		}
		// The field that lasted longest, and the place of a lost egg only when no other field is ready.
		int best = -1;
		int best_seen = 0;
		bool best_last = true;
		for (auto const & field : data->EggFields) {
			if (Frame - field.second < General.EggFieldSeconds * TICKS_PER_SECOND) {
				continue;
			}
			bool const last = field.first == data->LastEgg;
			if (best < 0 || (best_last && !last) || (last == best_last && field.second < best_seen)) {
				best = field.first;
				best_seen = field.second;
				best_last = last;
			}
		}
		if (best >= 0 && Lay_Egg(monster, Unpack_Cell(best))) {
			population++;
			data->EggFields.clear();
		}
	}
}


// An egg sucks red crystals within reach one bite at a time; while it has red to suck its hatching clock runs,
// and every cell eaten bare takes more off the clock, though never past the least time.
static void Feed_Eggs(void)
{
	for (VeinholeEgg & egg : Eggs()) {
		Cell const center = Unpack_Cell(egg.Center);
		Cell fullest = center;
		int most = -1;
		int const reach = General.EggReach;
		for (int dy = -reach; dy <= reach; dy++) {
			for (int dx = -reach; dx <= reach; dx++) {
				Cell const cell(short(center.X + dx), short(center.Y + dy));
				if ((dx == 0 && dy == 0) || dx * dx + dy * dy > reach * reach + reach || !Is_Red_Cell(cell)) {
					continue;
				}
				if (most < 0 || Map[cell].OverlayData < most) {
					most = Map[cell].OverlayData;
					fullest = cell;
				}
			}
		}
		if (most < 0) {
			continue;
		}
		egg.Left -= ENTWINE_STEP;
		if (Frame >= egg.NextBite) {
			egg.NextBite = Frame + General.EggBiteSeconds * TICKS_PER_SECOND;
			Map[fullest].Reduce_Tiberium(1);
			Dirty_Cell(fullest);
			if (Map[fullest].Tiberium_Type_Here() == TIBERIUM_NONE) {
				egg.Eaten++;
				egg.Left -= General.EggCellSeconds * TICKS_PER_SECOND;
				DebugString("VEINHOLE f=%d egg %d,%d ate %d,%d, left %d\n", Frame, center.X, center.Y, fullest.X, fullest.Y, egg.Left);
			}
		}
		egg.Left = std::max(egg.Left, General.EggLeastSeconds * TICKS_PER_SECOND - (Frame - egg.Born));
		egg.Left = std::max(egg.Left, 0);
	}
}


// No soldier or vehicle stands on the 3x3 field the new monster needs.
static bool Egg_Field_Clear(Cell const & center)
{
	auto on_field = [&center](FootClass const * foot) {
		if (foot->IsInLimbo) {
			return(false);
		}
		Cell const cell = foot->Get_Cell();
		return(abs(cell.X - center.X) <= 1 && abs(cell.Y - center.Y) <= 1);
	};
	for (int index = 0; index < Infantry.Count(); index++) {
		if (on_field(Infantry[index])) {
			return(false);
		}
	}
	for (int index = 0; index < Units.Count(); index++) {
		if (on_field(Units[index])) {
			return(false);
		}
	}
	return(true);
}


// The egg is gone and a new monster of the first level sits in a pit in its place, its veins growing from nothing.
static void Hatch_Egg(VeinholeEgg & egg)
{
	Cell const cell = Unpack_Cell(egg.Center);
	BuildingClass * object = egg.Object;
	egg.Object = nullptr;
	if (object != nullptr) {
		object->Limbo();
		delete object;
	}
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			Cell const field(short(cell.X + dx), short(cell.Y + dy));
			if (Map.In_Radar(field)) {
				Clear_Egg_Cell(field);
			}
		}
	}
	ScenarioInit++;
	Dig_Pit(cell);
	Place_Monster(cell);
	ScenarioInit--;
	VeinholeMonsterClass * monster = VeinholeMonsterClass::Get_Monster_At(cell);
	if (monster == nullptr) {
		DebugString("VEINHOLE f=%d egg at %d,%d found no room to hatch\n", Frame, cell.X, cell.Y);
		return;
	}
	if (monster->GrowthState != nullptr) {
		memset(monster->GrowthState, 0, Map_Cell_Count());
	}
	Veinhole_Set_Level(monster, 1);
	monster->Strength = Veinhole_Type(monster)->MaxStrength;
	int queued = 0;
	for (int dy = -2; dy <= 2; dy++) {
		for (int dx = -2; dx <= 2; dx++) {
			Cell const ring(short(cell.X + dx), short(cell.Y + dy));
			if (std::max(abs(dx), abs(dy)) == 2 && Map.In_Radar(ring)) {
				queued += monster->Requeue_Growth_At(ring);
			}
		}
	}
	for (int dy = -3; dy <= 3; dy++) {
		for (int dx = -3; dx <= 3; dx++) {
			Dirty_Cell(Cell(short(cell.X + dx), short(cell.Y + dy)));
		}
	}
	DebugString("VEINHOLE f=%d egg at %d,%d hatched a monster, %d veins queued\n", Frame, cell.X, cell.Y, queued);
}


static void Update_Eggs(void)
{
	// A destroyed egg leaves the map before it is deleted, so it is counted as destroyed as soon as it is gone,
	// and before it could hatch.
	for (auto entry = Eggs().begin(); entry != Eggs().end();) {
		if (entry->Object == nullptr || entry->Object->IsInLimbo || entry->Object->Strength <= 0) {
			Egg_Destroyed(entry);
			entry = Eggs().begin();
			continue;
		}
		++entry;
	}
	for (size_t index = 0; index < Eggs().size();) {
		VeinholeEgg & egg = Eggs()[index];
		Cell const center = Unpack_Cell(egg.Center);
		// A ripe egg waits until nothing stands on its field, then cracks.
		if (egg.Object != nullptr && egg.Left <= 0 && egg.Hatch < 0 && Egg_Field_Clear(center)) {
			egg.Hatch = Frame;
			DebugString("VEINHOLE f=%d egg at %d,%d hatches, %d cells eaten\n", Frame, center.X, center.Y, egg.Eaten);
		}
		// Something that walked onto the field while the egg cracked holds the monster back until it leaves.
		if (egg.Hatch >= 0 && Frame - egg.Hatch >= HATCH_FRAMES && Egg_Field_Clear(center)) {
			VeinholeEgg hatched = egg;
			Eggs().erase(Eggs().begin() + index);
			Hatch_Egg(hatched);
			continue;
		}
		index++;
	}
	for (VeinholeEgg & egg : Eggs()) {
		if (egg.Object != nullptr) {
			if (egg.Strength >= 0 && egg.Object->Strength < egg.Strength) {
				egg.Alarm = Frame;
			}
			egg.Strength = egg.Object->Strength;
		}
	}
	Lay_Eggs();
	Feed_Eggs();
}


// A destroyed egg leaves a crate, and its monster waits before it lays the next one; a dead monster leaves its
// eggs to hatch unguarded.
static void Egg_Object_Gone(AbstractClass const * object)
{
	for (VeinholeEgg & egg : Eggs()) {
		if (egg.Mother == object) {
			egg.Mother = nullptr;
		}
	}
	for (auto entry = Eggs().begin(); entry != Eggs().end(); ++entry) {
		if (entry->Object != object) {
			continue;
		}
		Egg_Destroyed(entry);
		return;
	}
}


// A destroyed egg drops its crate, makes its mother wait and leaves the list.
static void Egg_Destroyed(std::vector<VeinholeEgg>::iterator entry)
{
	{
		Cell const cell = Unpack_Cell(entry->Center);
		if (General.EggCrateMoney > 0 && Rule->WoodCrateImg != nullptr) {
			Crate_Drops().push_back({Pack(cell), General.EggCrateMoney});
			Crate_Drop_Frames().push_back({Pack(cell), Frame + CRATE_DELAY});
		}
		if (entry->Mother != nullptr) {
			VeinholeData & data = Monsters().Fetch(entry->Mother);
			data.EggPause = Frame + General.EggPauseSeconds * TICKS_PER_SECOND;
			data.LastEgg = entry->Center;
		}
		DebugString("VEINHOLE f=%d egg at %d,%d destroyed\n", Frame, cell.X, cell.Y);
		Eggs().erase(entry);
	}
}


static void Drop_Crate(VeinholeMonsterClass const * monster)
{
	int const money = Rules_For(Veinhole_Level(monster)).CrateMoney;
	if (money <= 0 || Rule->WoodCrateImg == nullptr) {
		return;
	}
	if (Map.In_Radar(monster->CellID)) {
		Crate_Drops().push_back({Pack(monster->CellID), money});
		Crate_Drop_Frames().push_back({Pack(monster->CellID), Frame + CRATE_DELAY});
		return;
	}
	for (int ring = 2; ring <= 4; ring++) {
		for (int y = -ring; y <= ring; y++) {
			for (int x = -ring; x <= ring; x++) {
				Cell const cell = monster->CellID + Cell(x, y);
				if (std::max(abs(x), abs(y)) != ring || !Map.In_Radar(cell) || (Map[cell].Overlay != OVERLAY_NONE && Map[cell].Overlay != OVERLAY_VEINS)) {
					continue;
				}
				if (Map[cell].Cell_Object() != nullptr) {
					continue;
				}
				// The crate replaces the veins left around the dead monster, which stop growing into its cell.
				Map[cell].Overlay = OVERLAY_NONE;
				Map[cell].OverlayData = 0;
				ScenarioInit++;
				new OverlayClass(Rule->WoodCrateImg, cell);
				ScenarioInit--;
				Map[cell].Recalc_Attributes();
				if (Map[cell].Overlay == OVERLAY_NONE || OverlayTypes[Map[cell].Overlay] != Rule->WoodCrateImg) {
					continue;
				}
				Crates().push_back({Pack(cell), money});
				DebugString("VEINHOLE crate %d at %d,%d\n", money, cell.X, cell.Y);
				return;
			}
		}
	}
}


int Veinhole_Crate_Money(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(0);
	}
	for (auto entry = Crates().begin(); entry != Crates().end(); ++entry) {
		if (entry->first == Pack(cell)) {
			int const money = entry->second;
			Crates().erase(entry);
			return(money);
		}
	}
	return(0);
}


void Veinhole_Harvester_Spill(UnitClass const * unit)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (!General.HarvesterSpill || unit == nullptr || !unit->Class->IsToHarvest || unit->IsInLimbo) {
		return;
	}
	int const total = unit->Storage.Get_Total_Amount();
	if (total <= 0) {
		return;
	}
	int type = 0;
	for (int slot = 1; slot < Tiberiums.Count(); slot++) {
		if (unit->Storage.Get_Amount(slot) > unit->Storage.Get_Amount(type)) {
			type = slot;
		}
	}
	// The load falls as a cross of five cells round the wreck, thicker the fuller the harvester was.
	TiberiumClass const * tiberium = Tiberiums[type];
	int const amount = std::clamp(total / 3, 1, tiberium->FrameCount - 1);
	Cell const center = unit->Get_Cell();
	Cell const cross[] = {Cell(0, 0), Cell(1, 0), Cell(-1, 0), Cell(0, 1), Cell(0, -1)};
	for (Cell const & offset : cross) {
		Cell const cell = center + offset;
		if (!Map.In_Radar(cell)) {
			continue;
		}
		CellClass & cellptr = Map[cell];
		if (cellptr.Overlay != OVERLAY_VEINS) {
			cellptr.Place_Tiberium((TiberiumType)type, amount);
			continue;
		}
		// Tiberium cannot sprout on a vein, so the vein goes under the spilt crystals.
		VeinholeMonsterClass * owner = VeinholeMonsterClass::Get_Vein_Owner_At(cell);
		unsigned char const data = cellptr.OverlayData;
		cellptr.Overlay = OVERLAY_NONE;
		cellptr.OverlayData = 0;
		cellptr.Recalc_Attributes();
		if (!cellptr.Place_Tiberium((TiberiumType)type, amount)) {
			cellptr.Overlay = OVERLAY_VEINS;
			cellptr.OverlayData = data;
			cellptr.Recalc_Attributes();
			continue;
		}
		cellptr.Recalc_Attributes();
		if (owner != nullptr && Veinhole_Grow_Under(owner, cell) && data >= OVERLAYDATA_FIRST_SOLID_VEIN) {
			owner->VeinCount--;
		}
	}
	DebugString("VEINHOLE harvester spill %d of type %d at %d,%d\n", total, type, center.X, center.Y);
}


// The living monsters whose veins touch the dead one's take over its veins, each the part nearest its own; only
// the cells round the dead body fall back into the pit.
static void Hand_Over_Veins(VeinholeMonsterClass * dead)
{
	auto & monsters = VeinholeMonsterClass::VeinholeMonsters;
	int const cells = Map_Cell_Count();
	if (dead->GrowthState == nullptr) {
		return;
	}
	std::vector<VeinholeMonsterClass *> heir(cells, nullptr);
	std::vector<Cell> wave;
	auto is_left = [dead](Cell const & cell, int index) {
		return(Map[cell].Overlay == OVERLAY_VEINS && dead->GrowthState[index] &&
			(abs(cell.X - dead->CellID.X) > 2 || abs(cell.Y - dead->CellID.Y) > 2));
	};
	Map.Reset_Iterator();
	for (CellClass * cellptr = Map.Iterate(); cellptr != nullptr; cellptr = Map.Iterate()) {
		int const index = Map_Cell_Index(cellptr->CellID);
		if (index < 0 || index >= cells || !is_left(cellptr->CellID, index)) {
			continue;
		}
		for (FacingType facing = FACING_FIRST; facing < FACING_COUNT; facing = (FacingType)(facing + FACING_90)) {
			Cell const beside = Adjacent_Cell(cellptr->CellID, facing);
			int const other = Map_Cell_Index(beside);
			if (other < 0 || other >= cells || Map[beside].Overlay != OVERLAY_VEINS) {
				continue;
			}
			for (int i = 0; i < monsters.Count() && heir[index] == nullptr; i++) {
				VeinholeMonsterClass * monster = monsters[i];
				if (monster != dead && !monster->IsDead && monster->GrowthState != nullptr && monster->GrowthState[other]) {
					heir[index] = monster;
					wave.push_back(cellptr->CellID);
				}
			}
			if (heir[index] != nullptr) {
				break;
			}
		}
	}
	// Spreads out from the border cells through the dead monster's veins, so each heir takes the part nearest it.
	for (std::size_t next = 0; next < wave.size(); next++) {
		Cell const cell = wave[next];
		VeinholeMonsterClass * monster = heir[Map_Cell_Index(cell)];
		for (FacingType facing = FACING_FIRST; facing < FACING_COUNT; facing = (FacingType)(facing + FACING_90)) {
			Cell const beside = Adjacent_Cell(cell, facing);
			int const other = Map_Cell_Index(beside);
			if (other >= 0 && other < cells && heir[other] == nullptr && Map.In_Radar(beside) && is_left(beside, other)) {
				heir[other] = monster;
				wave.push_back(beside);
			}
		}
	}
	int taken = 0;
	for (Cell const & cell : wave) {
		int const index = Map_Cell_Index(cell);
		VeinholeMonsterClass * monster = heir[index];
		dead->GrowthState[index] = false;
		monster->GrowthState[index] = true;
		if (Map[cell].OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN) {
			monster->VeinCount++;
		}
		taken++;
	}
	if (taken > 0) {
		DebugString("VEINHOLE %d,%d veins taken over: %d cells\n", dead->CellID.X, dead->CellID.Y, taken);
	}
}


void Veinhole_Monster_Died(VeinholeMonsterClass * monster)
{
	if (!Veinhole_Extension()) {
		return;
	}
	// The cells of the body keep living veins, also where the crater ground stops veins from growing.
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			Cell const cell = monster->CellID + Cell(x, y);
			int const index = Map_Cell_Index(cell);
			if (index < 0 || index >= Map_Cell_Count() || Map[cell].Cell_Object() != nullptr || Map[cell].Ramp > Veinhole_Vein_Ramp_Limit() ||
				(Map[cell].Overlay != OVERLAY_NONE && Map[cell].Overlay != OVERLAY_VEINS)) {
				continue;
			}
			Map[cell].Overlay = OVERLAY_VEINS;
			if (Map[cell].Ramp == RAMP_NONE || Veinhole_Vein_Slopes()) {
				Map[cell].OverlayData = OVERLAYDATA_FIRST_SOLID_VEIN + abs(x + y * 3) % 3;
			} else {
				Map[cell].OverlayData = 2 * Map[cell].Ramp + abs(x + y) % 2 + OVERLAYDATA_FIRST_RAMP_VEIN;
			}
			Map[cell].Recalc_Attributes();
			monster->GrowthState[index] = true;
		}
	}
	Hand_Over_Veins(monster);
	Pits().push_back({Pack_Cell(monster->CellID), Frame});
	Drop_Crate(monster);
	VeinholeData * data = Monsters().Find(monster);
	if (data != nullptr) {
		for (VeinholeGrab & grab : data->Grabs) {
			Release(grab);
		}
		for (VeinholeCrush & crush : data->Crushes) {
			crush = VeinholeCrush();
		}
		for (VeinholeStab & stab : data->Stabs) {
			End_Stab(stab);
		}
	}
	if (data == nullptr || !data->DeathGasOut) {
		Veinhole_Death_Gas(monster);
	}
}


int Veinhole_Grab_Count(VeinholeMonsterClass const * monster)
{
	if (!Veinhole_Extension()) {
		return(0);
	}
	VeinholeData const * data = Monsters().Find(monster);
	int count = 0;
	for (int index = 0; data != nullptr && index < MAX_GRABS; index++) {
		count += data->Grabs[index].Victim != nullptr;
		count += data->Crushes[index].Victim != nullptr;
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
		for (VeinholeCrush & crush : data.Crushes) {
			if (crush.Victim == target) {
				crush = VeinholeCrush();
			}
		}
		for (int index = 0; index < MAX_GRABS; index++) {
			VeinholeStab & stab = data.Stabs[index];
			if (stab.Body == target) {
				// Shot off: the prey goes free and the tentacle grows back after a while.
				stab = VeinholeStab();
				data.StabRegrow[index] = Frame + General.StabRegrowSeconds * TICKS_PER_SECOND;
				DebugString("VEINHOLE f=%d red tentacle %d shot off\n", Frame, index);
			} else if (stab.Victim == target) {
				stab.Victim = nullptr;
			}
		}
	});
}


//---------------------------------------------------------------------------------------------
// Drawing of tentacles and cocoons, over everything else on the tactical view.

static double Smooth(double t)
{
	t = std::clamp(t, 0.0, 1.0);
	return(t * t * (3 - 2 * t));
}


// Flesh ramp taken from the monster's own art, dark to light.
static RGBClass const Flesh[8] = {
	RGBClass(36, 2, 0), RGBClass(60, 6, 0), RGBClass(88, 14, 4), RGBClass(115, 24, 16),
	RGBClass(139, 28, 6), RGBClass(164, 52, 6), RGBClass(196, 92, 30), RGBClass(232, 150, 60)
};


// Dark red ramp of the tentacles that rise from the red ground.
static RGBClass const RedFlesh[8] = {
	RGBClass(30, 2, 2), RGBClass(54, 4, 6), RGBClass(82, 8, 10), RGBClass(112, 14, 16),
	RGBClass(140, 20, 22), RGBClass(172, 32, 30), RGBClass(206, 56, 48), RGBClass(236, 100, 86)
};

// The ramp the next tentacle is drawn with.
static RGBClass const * FleshRamp = Flesh;


// Ramp color for a light level, dithered between neighbors so the curve shades like the game's art.
static RGBClass Flesh_Color(double light, int x, int y)
{
	static int const bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	double const v = std::clamp(light, 0.0, 0.999) * 7;
	int index = int(v);
	if (v - index > bayer[y & 3][x & 3] / 16.0) {
		index++;
	}
	return(FleshRamp[std::min(index, 7)]);
}


// A locked view of the screen within the tactical clip, addressed in tactical pixels.
class TentacleCanvas
{
public:
	TentacleCanvas(Rect const & cliprect) : Clip(cliprect)
	{
		Area = Intersect(cliprect, LogicalSurface->Get_Rect());
		if (Area.Is_Valid() && LogicalSurface->Bytes_Per_Pixel() == 2) {
			Bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
			Stride = LogicalSurface->Stride();
		}
	}
	~TentacleCanvas()
	{
		if (Bits != nullptr) {
			LogicalSurface->Unlock();
		}
	}
	unsigned short * At(int x, int y)
	{
		x += Clip.X;
		y += Clip.Y;
		if (Bits == nullptr || x < Area.X || y < Area.Y || x >= Area.X + Area.Width || y >= Area.Y + Area.Height) {
			return(nullptr);
		}
		return((unsigned short *)(Bits + y * Stride) + x);
	}
	void Put(int x, int y, RGBClass const & rgb)
	{
		unsigned short * pixel = At(x, y);
		if (pixel != nullptr) {
			*pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(rgb);
		}
	}
	void Blend(int x, int y, int red, int green, int blue, int alpha)
	{
		unsigned short * pixel = At(x, y);
		if (pixel != nullptr) {
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(*pixel);
			int const r = rgb.Get_Red() + (red - rgb.Get_Red()) * alpha / 255;
			int const g = rgb.Get_Green() + (green - rgb.Get_Green()) * alpha / 255;
			int const b = rgb.Get_Blue() + (blue - rgb.Get_Blue()) * alpha / 255;
			*pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(RGBClass((unsigned char)r, (unsigned char)g, (unsigned char)b));
		}
	}
	void Darken(int x, int y)
	{
		unsigned short * pixel = At(x, y);
		if (pixel != nullptr) {
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(*pixel);
			*pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(RGBClass((unsigned char)(rgb.Get_Red() * 55 / 100), (unsigned char)(rgb.Get_Green() * 55 / 100), (unsigned char)(rgb.Get_Blue() * 55 / 100)));
		}
	}

private:
	Rect Clip;
	Rect Area;
	unsigned char * Bits = nullptr;
	int Stride = 0;
};


// A point along a tube: where it is drawn, the ground under it, and its radius there.
struct TubePoint
{
	double X;
	double Y;
	double GroundY;
	double Radius;
};


// Draws a ringed tube of flesh through the points: shaded as a cylinder lit from above, with a dark rim,
// grooves between the rings and, if wanted, a shadow on the ground below it.
static void Draw_Tube(TentacleCanvas & canvas, std::vector<TubePoint> const & points, bool shadow, double phase)
{
	if (points.size() < 2) {
		return;
	}
	double minx = 1e9, miny = 1e9, maxx = -1e9, maxy = -1e9, maxr = 0;
	for (TubePoint const & point : points) {
		minx = std::min(minx, point.X);
		maxx = std::max(maxx, point.X);
		miny = std::min(miny, std::min(point.Y, point.GroundY));
		maxy = std::max(maxy, std::max(point.Y, point.GroundY));
		maxr = std::max(maxr, point.Radius);
	}
	int const x0 = int(std::floor(minx - maxr - 2));
	int const y0 = int(std::floor(miny - maxr - 2));
	int const width = int(maxx - minx + maxr * 2 + 8);
	int const height = int(maxy - miny + maxr * 2 + 8);
	if (width <= 0 || height <= 0 || width * height > 200000) {
		return;
	}
	int const count = width * height;
	std::vector<float> best(count, 1e9f);
	std::vector<float> along(count, 0.0f);
	std::vector<float> side(count, 0.0f);
	std::vector<unsigned char> shade(count, 0);
	double total = 0;
	std::vector<double> lengths(points.size(), 0.0);
	for (std::size_t k = 1; k < points.size(); k++) {
		total += std::hypot(points[k].X - points[k - 1].X, points[k].Y - points[k - 1].Y);
		lengths[k] = total;
	}
	total = std::max(total, 1.0);
	for (std::size_t k = 0; k + 1 < points.size(); k++) {
		TubePoint const & a = points[k];
		TubePoint const & b = points[k + 1];
		double const dx = b.X - a.X;
		double const dy = b.Y - a.Y;
		double const len2 = std::max(dx * dx + dy * dy, 1e-6);
		double const len = std::sqrt(len2);
		// The normal that points up the screen, so the upper side of the tube is the lit one.
		double nx = -dy / len;
		double ny = dx / len;
		if (ny > 0) {
			nx = -nx;
			ny = -ny;
		}
		double const r = std::max(a.Radius, b.Radius);
		int const sx0 = std::max(0, int(std::min(a.X, b.X) - r - 1) - x0);
		int const sx1 = std::min(width - 1, int(std::max(a.X, b.X) + r + 1) - x0);
		int const sy0 = std::max(0, int(std::min(a.Y, b.Y) - r - 1) - y0);
		int const sy1 = std::min(height - 1, int(std::max(a.Y, b.Y) + r + 1) - y0);
		for (int y = sy0; y <= sy1; y++) {
			for (int x = sx0; x <= sx1; x++) {
				double const px = x + x0 + 0.5 - a.X;
				double const py = y + y0 + 0.5 - a.Y;
				double const u = std::clamp((px * dx + py * dy) / len2, 0.0, 1.0);
				double const ex = px - dx * u;
				double const ey = py - dy * u;
				double const d2 = ex * ex + ey * ey;
				double const t = (lengths[k] + len * u) / total;
				double radius = a.Radius + (b.Radius - a.Radius) * u;
				radius *= 0.88 + 0.12 * std::fabs(std::sin(t * total * 0.55 + phase));
				int const cell = y * width + x;
				if (d2 < radius * radius && d2 < best[cell]) {
					best[cell] = (float)d2;
					along[cell] = (float)t;
					side[cell] = (float)((ex * nx + ey * ny) / std::max(radius, 0.6));
				}
			}
		}
		if (shadow) {
			// The shadow falls a little to the lower right, as the game's sun casts it.
			double const gay = a.GroundY + 1;
			double const gby = b.GroundY + 1;
			double const gdy = gby - gay;
			double const glen2 = std::max(dx * dx + gdy * gdy, 1e-6);
			int const gy0 = std::max(0, int(std::min(gay, gby) - r - 1) - y0);
			int const gy1 = std::min(height - 1, int(std::max(gay, gby) + r + 1) - y0);
			int const gx1 = std::min(width - 1, sx1 + 2);
			for (int y = gy0; y <= gy1; y++) {
				for (int x = sx0; x <= gx1; x++) {
					double const px = x + x0 + 0.5 - a.X - 2;
					double const py = y + y0 + 0.5 - gay;
					double const u = std::clamp((px * dx + py * gdy) / glen2, 0.0, 1.0);
					double const ex = px - dx * u;
					double const ey = py - gdy * u;
					double const radius = (a.Radius + (b.Radius - a.Radius) * u) * 0.8;
					if (ex * ex + ey * ey < radius * radius) {
						shade[y * width + x] = 1;
					}
				}
			}
		}
	}
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			int const cell = y * width + x;
			int const sx = x + x0;
			int const sy = y + y0;
			if (best[cell] < 1e8f) {
				double const n = std::clamp((double)side[cell], -1.0, 1.0);
				double const nz = std::sqrt(std::max(0.0, 1 - n * n));
				double const t = along[cell];
				double light = 0.14 + 0.5 * nz + 0.28 * n - 0.15 * std::max(0.0, 0.15 - t) / 0.15;
				if (n > 0.35 && n < 0.7) {
					light += 0.22;
				}
				double ring = (t * total * 0.55 + phase) / 3.14159265;
				if (ring - std::floor(ring) < 0.18) {
					light -= 0.25;
				}
				if (std::fabs(n) > 0.78) {
					light = n < 0 ? 0.0 : 0.12;
				}
				canvas.Put(sx, sy, Flesh_Color(light, sx, sy));
			} else if (shade[cell]) {
				canvas.Darken(sx, sy);
			}
		}
	}
}


// Points of a tentacle that rises from the root in an arch and comes down onto the tip, thinning toward it.
static std::vector<TubePoint> Tentacle_Points(double rx, double ry, double tx, double ty, double arch, double tip)
{
	std::vector<TubePoint> points;
	int const steps = 24;
	for (int step = 0; step <= steps; step++) {
		double const t = double(step) / steps;
		double const gx = rx + (tx - rx) * t;
		double const gy = ry + (ty - ry) * t;
		double const lift = arch * std::pow(std::sin(3.14159265 * t), 0.8) * (1 - 0.3 * t);
		points.push_back({gx, gy - lift, gy, 3.4 + (tip - 3.4) * t});
	}
	return(points);
}


// Draws a tentacle from its root at the mouth to the tip on the ground.
static void Draw_Tentacle(Rect const & cliprect, double rx, double ry, double tx, double ty, double tip = 1.2, double thick = 1.0)
{
	TentacleCanvas canvas(cliprect);
	double const reach = std::hypot(tx - rx, (ty - ry) * 2);
	std::vector<TubePoint> points = Tentacle_Points(rx, ry, tx, ty, std::min(9.0, reach / 5) * std::sqrt(thick), tip);
	for (TubePoint & point : points) {
		point.Radius *= thick;
	}
	Draw_Tube(canvas, points, true, Frame * 0.15);
}


// Draws the tentacles a monster thrusts up out of its open mouth while it attacks, in place of the gas spout.
static void Draw_Mouth_Tentacles(Rect const & cliprect, VeinholeMonsterClass const * monster, Point2D const & center)
{
	int const frame = monster->ShapeFrame;
	if (frame < SPOUT_FIRST || frame > SPOUT_LAST || !Rules_For(Veinhole_Level(monster)).MouthTentacles
		|| Dying_Ticks(monster) >= 0 || monster->CurrentState == VeinholeMonsterClass::DYING || Map.Is_Fogged(monster->Center_Coord())) {
		return;
	}
	static double const rise[SPOUT_LAST - SPOUT_FIRST + 1] = {0.35, 0.65, 0.9, 1.0};
	// Roots in the mouth; the one at the back is drawn first so the front ones cover it.
	static double const roots[3][2] = {{0, -4}, {-9, 2}, {8, 1}};
	double const mx = center.X - 3;
	double const my = center.Y - 3;
	double const phase = Frame * 0.15;
	VeinholeLevelRules const & rules = Rules_For(Veinhole_Level(monster));
	double const thick = rules.TentacleScale;
	TentacleCanvas canvas(cliprect);
	for (int k = 0; k < rules.MouthTentacleCount; k++) {
		double const height = 30 * rise[frame - SPOUT_FIRST] * (0.8 + 0.1 * ((k + 2) % 3)) * std::sqrt(thick);
		double const bx = mx + roots[k][0];
		double const by = my + roots[k][1];
		std::vector<TubePoint> points;
		for (int step = 0; step <= 24; step++) {
			double const t = step / 24.0;
			double const x = bx + 4 * std::sin(t * 2.2 + phase + k * 2.1) * t + roots[k][0] * 0.5 * t;
			double const y = by - height * t;
			points.push_back({x, y, y, (4.6 + (1.8 - 4.6) * t) * thick});
		}
		Draw_Tube(canvas, points, false, phase * 3);
	}
}


// Draws the tentacle's end coiled into a knot round a seized soldier. Each loop winds in turn as the share
// grows from 0 to 1, and the knot shrinks to nothing as the scale falls.
static void Draw_Knot(Rect const & cliprect, double cx, double cy, double share, double scale, int phase)
{
	if (scale <= 0.05) {
		return;
	}
	static double const loops[4][3] = {{-3, 1, 0.0}, {2, -2, 1.3}, {1, 3, 2.6}, {-1, -4, 3.9}};
	TentacleCanvas canvas(cliprect);
	double const size = 6 * scale;
	double const writhe = phase * 0.05;
	for (int loop = 0; loop < 4; loop++) {
		double const part = std::clamp(share * 4 - loop, 0.0, 1.0);
		if (part <= 0) {
			break;
		}
		std::vector<TubePoint> points;
		int const steps = std::max(3, int(40 * part));
		for (int step = 0; step <= steps; step++) {
			double const th = loops[loop][2] + writhe + double(step) / 40 * 2 * 3.14159265 * 0.85;
			double const x = cx + loops[loop][0] * scale + size * std::cos(th);
			double const y = cy + loops[loop][1] * scale + size * 0.6 * std::sin(th) - 2 * scale;
			points.push_back({x, y, y + 2 * scale, (2.3 - 0.3 * step / 40.0) * std::max(scale, 0.5)});
		}
		Draw_Tube(canvas, points, loop == 0, phase * 0.1);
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


ColorScheme * Veinhole_Tiberium_Scheme(CellClass const & cell, ColorScheme * original)
{
	if (!Veinhole_Extension()) {
		return(original);
	}
	(void)cell;
	return(original);
}


// Seeded hash of a few integers, giving a fraction between 0 and 1.
static double Hash_Fraction(int a, int b, int c, int d)
{
	unsigned value = Hash((unsigned)a * 73856093u ^ (unsigned)b * 19349663u ^ (unsigned)c * 83492791u ^ (unsigned)d * 2654435761u);
	return((value & 0xFFFFFF) / double(0x1000000));
}


// Whether a screen pixel is the bright orange of a vein.
static bool Is_Vein_Orange(RGBClass const & rgb, bool mouth)
{
	int const r = rgb.Get_Red();
	int const g = rgb.Get_Green();
	int const b = rgb.Get_Blue();
	// At the mouth the darker red of the tentacles takes the color as well.
	if (mouth) {
		return(r > 90 && r - b > 50 && r > g + 30);
	}
	return(r > 120 && r - b > 70 && r > g + 25);
}


// Pale ramp of a Tiberium's color for the fed veins, from light to dark, as in the approved mock-up.
static int Ramp_Family(ColorScheme const * scheme)
{
	if (scheme == nullptr) {
		scheme = Fetch_Scheme_By_Name("DarkRed", NUM_INTENSITY_LEVELS);
	}
	char const * name = scheme != nullptr && scheme->Name != nullptr ? scheme->Name : "Red";
	return(strstr(name, "Blue") != nullptr ? 1 : (strstr(name, "Red") != nullptr || strstr(name, "Burgandy") != nullptr) ? 2 : 0);
}


// Ramp of one family: 0 green, 1 blue, 2 red Tiberium, 3 radiation of a fuel store.
static RGBClass Feed_Ramp_Of(int family, int index)
{
	static int const ramps[4][2][3] = {
		{{190, 255, 150}, {6, 40, 6}},
		{{170, 225, 255}, {4, 18, 60}},
		{{255, 70, 50}, {45, 0, 0}},
		{{255, 235, 30}, {100, 70, 0}},
	};
	family = std::clamp(family, 0, 3);
	int const step = std::clamp(index - 16, 0, 15);
	int rgb[3];
	for (int k = 0; k < 3; k++) {
		rgb[k] = ramps[family][0][k] + (ramps[family][1][k] - ramps[family][0][k]) * step / 15;
	}
	return(RGBClass((unsigned char)rgb[0], (unsigned char)rgb[1], (unsigned char)rgb[2]));
}


static RGBClass Feed_Ramp(ColorScheme const * scheme, int index)
{
	return(Feed_Ramp_Of(Ramp_Family(scheme), index));
}


// Recolors the veins along the way from the field a monster eats to its mouth. Only the existing veins change
// color, in chosen pieces that are denser along the middle of the way, using the pale ramp of the Tiberium's color
// with the brightness of the vein kept. A brighter wave flows from the field to the mouth.
static void Draw_Corridor(Rect const & cliprect, VeinholeMonsterClass const * monster, Point2D const & field, int type, double strength, double width)
{
	int const family = type == FUEL_FOOD ? 3 : Ramp_Family(ColorSchemes[Tiberiums[type]->Color]);
	Point2D mouth;
	if (!TacticalMap->Coord_To_Pixel(monster->Center_Coord(), mouth)) {
		return;
	}
	mouth.Y += 6;
	double const ax = field.X;
	double const ay = field.Y;
	double const length = std::hypot(mouth.X - ax, (mouth.Y - ay) * 2.0);
	if (length < 8) {
		return;
	}
	double const ux = (mouth.X - ax) / length;
	double const uy = (mouth.Y - ay) * 2.0 / length;
	double const phase = (Frame % 40) / 40.0;

	// Pixels are hashed relative to the mouth, so the pieces stay put when the view scrolls.
	Rect const surface_rect = LogicalSurface->Get_Rect();
	Rect area(std::min(field.X, mouth.X) - 34, std::min(field.Y, mouth.Y) - 20, abs(field.X - mouth.X) + 68, abs(field.Y - mouth.Y) + 40);
	area.X += cliprect.X;
	area.Y += cliprect.Y;
	area = Intersect(Intersect(area, cliprect), surface_rect);
	if (!area.Is_Valid() || LogicalSurface->Bytes_Per_Pixel() != 2) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (int y = area.Y; y < area.Y + area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + y * stride);
		for (int x = area.X; x < area.X + area.Width; x++) {
			int const lx = x - cliprect.X;
			int const ly = y - cliprect.Y;
			double const px = lx - ax;
			double const py = (ly - ay) * 2.0;
			double const t = (px * ux + py * uy) / length;
			if (t < -0.05 || t > 1.0) {
				continue;
			}
			double const reach = width * (1 - 0.35 * t);
			double const off = std::fabs(px * uy - py * ux);
			if (off > reach) {
				continue;
			}
			double const middle = 1 - off / reach;
			double wave = t * 3 - phase;
			wave -= std::floor(wave);
			bool const bright = wave < 0.3;
			int const hx = lx - mouth.X;
			int const hy = ly - mouth.Y;
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
			if (Is_Vein_Orange(rgb, t > 0.8)) {
				// Game veins have fewer bright pixels than the art, so pieces are picked a little more often.
				if (Hash_Fraction(1, hx / 5, hy / 5, type) < strength * middle + (bright ? 0.15 : 0) && Hash_Fraction(2, hx, hy, 0) < 0.85) {
					int const shade = (rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue()) / 3;
					// The game draws the veins darker than the art palette, so the shade is lifted to match the crystals.
					int index = 16 + int(std::lround((1 - std::min(255.0, shade * 1.6) / 255) * 15));
					index = std::clamp(index - (bright ? 2 : 0), 16, 29);
					row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(Feed_Ramp_Of(family, index));
				}
			} else if (rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue() < 200 && rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue() > 0) {
				// A faint glow under the veins: rare dark sparks of the Tiberium's color.
				if (Hash_Fraction(3, hx, hy, Frame / 8) < 0.05 * middle) {
					row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(Feed_Ramp_Of(family, bright ? 26 : 28));
				}
			}
		}
	}
	LogicalSurface->Unlock();
}


// Whether a monster is sucking Tiberium now: it eats at its level, is open and has veins under a field.
static bool Is_Sucking(VeinholeMonsterClass const * monster, VeinholeData const & data)
{
	return(!monster->IsDead && !Is_Closed(monster) && ((Rules_For(Veinhole_Level(monster)).EatsTiberium && !data.Fields.empty()) || !data.Silos.empty()));
}


// Draws a corridor of recolored veins from every field the monster sucks from to its mouth, all at once.
static void Draw_Feeding(Rect const & cliprect, VeinholeMonsterClass const * monster, VeinholeData const & data)
{
	if (!Is_Sucking(monster, data)) {
		return;
	}
	std::vector<std::array<int, 3>> all = Rules_For(Veinhole_Level(monster)).EatsTiberium ? data.Fields : std::vector<std::array<int, 3>>();
	all.insert(all.end(), data.Silos.begin(), data.Silos.end());
	for (std::array<int, 3> const & field : all) {
		Cell const cell(short(field[0] / 16), short(field[1] / 16));
		Point2D pixel;
		if ((field[2] != FUEL_FOOD && (field[2] < 0 || field[2] >= Tiberiums.Count())) || !TacticalMap->Coord_To_Pixel(Coord(cell, Map.Get_Height_GL(Coord(cell, 0))), pixel)) {
			continue;
		}
		// The middle may fall between cells, so the pixel is moved by the fraction left over.
		double const fx = (field[0] % 16) / 16.0 - 0.5;
		double const fy = (field[1] % 16) / 16.0 - 0.5;
		pixel.X += int(24 * (fx - fy));
		pixel.Y += int(12 * (fx + fy));
		Draw_Corridor(cliprect, monster, pixel, field[2], 0.65, 26);
	}
}


// Turns the orange of the veins in a cell to the dry grey brown of withered veins.
static void Wither_Vein_Since(CellClass const & cell, Rect const & cliprect, int since);


static void Wither_Vein_Fade(CellClass const & cell, Rect const & cliprect, double fade);


// Right after the veins lose their monster they are a dull dark orange; over half a minute they fade to grey brown.
static void Wither_Vein_Since(CellClass const & cell, Rect const & cliprect, int since)
{
	Wither_Vein_Fade(cell, cliprect, std::clamp((Frame - since) / double(TICKS_PER_SECOND * 30), 0.0, 1.0));
}


// How far from its center the farthest vein a dead monster still has lies, worked out once a frame.
static double Drying_Front(VeinholeMonsterClass const * dead)
{
	static std::map<VeinholeMonsterClass const *, std::pair<int, double>> fronts;
	auto & entry = fronts[dead];
	if (entry.first == Frame && Frame != 0) {
		return(entry.second);
	}
	double front = 0;
	int const reach = 30;
	for (int y = -reach; y <= reach; y++) {
		for (int x = -reach; x <= reach; x++) {
			Cell const cell = dead->CellID + Cell(x, y);
			int const index = Map_Cell_Index(cell);
			if (index >= 0 && index < Map_Cell_Count() && dead->GrowthState[index] && Map[cell].Overlay == OVERLAY_VEINS) {
				front = std::max(front, std::hypot(double(x), double(y)));
			}
		}
	}
	entry = {Frame, front};
	return(front);
}


// The veins of a dead monster dry from the edge in: the outermost cells are withered, the ring inside them turns dull,
// and the rest keeps its living look. Returns how withered the cell is, or a negative value when it is not.
static double Drying(VeinholeMonsterClass const * dead, Cell const & cell)
{
	double const distance = std::hypot(double(cell.X - dead->CellID.X), double(cell.Y - dead->CellID.Y));
	double const start = Drying_Front(dead) - 1.0;
	if (distance < start) {
		return(-1);
	}
	return(std::clamp(distance - start, 0.0, 1.0));
}


static void Wither_Vein_Fade(CellClass const & cell, Rect const & cliprect, double fade)
{
	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		return;
	}
	center += TacticalRect.Top_Left();
	Rect area = Intersect(Intersect(Rect(center.X - 25, center.Y - 13, 50, 26), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (int y = area.Y; y < area.Y + area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + y * stride);
		for (int x = area.X; x < area.X + area.Width; x++) {
			if (abs(x - center.X) / 24.0 + abs(y - center.Y) / 12.0 > 1.0) {
				continue;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
			int const r = rgb.Get_Red();
			int const g = rgb.Get_Green();
			int const b = rgb.Get_Blue();
			if (r < 90 || r - b < 50 || r < g + 20) {
				continue;
			}
			int const shade = (r + g + b) / 3;
			double const dr = r * 0.6 + 5;
			double const dg = g * 0.75 + 5;
			double const db = b * 0.5 + 25;
			row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(
				int(dr + (shade * 0.55 + 45 - dr) * fade),
				int(dg + (shade * 0.5 + 40 - dg) * fade),
				int(db + (shade * 0.42 + 32 - db) * fade));
		}
	}
	LogicalSurface->Unlock();
}


// Charred veins: the orange turns to charcoal near the wall and darkens to a scorched brown further away.
static void Char_Vein(CellClass const & cell, Rect const & cliprect, int walls, double level)
{
	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		return;
	}
	center += TacticalRect.Top_Left();
	Rect const area = Intersect(Intersect(Rect(center.X - 25, center.Y - 13, 50, 26), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (int y = area.Y; y < area.Y + area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + y * stride);
		for (int x = area.X; x < area.X + area.Width; x++) {
			int const dx = x - center.X;
			int const dy = y - center.Y;
			if (abs(dx) / 24.0 + abs(dy) / 12.0 > 1.0) {
				continue;
			}
			bool const wall = (walls & (1 << 4)) != 0;
			double const heat = wall ? level : level * Char_Heat(walls, dx / 48.0 + dy / 24.0, dy / 24.0 - dx / 48.0);
			if (heat <= 0.02) {
				continue;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
			int const red = rgb.Get_Red();
			bool const vein = Is_Vein_Orange(rgb, true) || (wall && red > 100 && red - rgb.Get_Blue() > 60 && red - rgb.Get_Green() > 25);
			if (!vein) {
				continue;
			}
			int const mx = cell.CellID.X * 24 - cell.CellID.Y * 24 + dx;
			int const my = cell.CellID.X * 12 + cell.CellID.Y * 12 + dy;
			int const shade = (rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue()) / 3;
			if (wall || Hash_Fraction(10, mx >> 2, my >> 2, 0) < heat * 1.3 - 0.15) {
				int const coal = 18 + shade / 5 + int(Hash_Fraction(12, mx, my, 1) * 10);
				row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(coal + 4, coal + 1, coal);
			} else {
				double const dark = 1.0 - 0.55 * heat;
				row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(int(rgb.Get_Red() * dark), int(rgb.Get_Green() * dark * dark), int(rgb.Get_Blue() * dark * dark));
			}
		}
	}
	LogicalSurface->Unlock();
}


// One piece of a red strand of the last level: from one point to the next in cell units, narrowing on the way.
struct GlowSegment {
	double X1, Y1, X2, Y2, Width1, Width2;
};


// Grows a strand from a point: it winds a little at every step and now and then forks into a thinner branch.
static void Grow_Strand(std::vector<GlowSegment> & segments, int seed, int & draw, double x, double y, double angle, double width, int steps, int depth)
{
	for (int step = 0; step < steps; step++) {
		angle += (Hash_Fraction(seed, draw++, 1, 0) - 0.5) * 1.1;
		double const length = 0.32 + Hash_Fraction(seed, draw++, 2, 0) * 0.18;
		double const nx = x + std::cos(angle) * length;
		double const ny = y + std::sin(angle) * length;
		double const next = width * 0.86;
		segments.push_back({x, y, nx, ny, width, next});
		if (depth < 2 && step > 0 && Hash_Fraction(seed, draw++, 3, 0) < 0.28) {
			double const side = Hash_Fraction(seed, draw++, 4, 0) < 0.5 ? -1.0 : 1.0;
			Grow_Strand(segments, seed, draw, nx, ny, angle + side * (0.6 + Hash_Fraction(seed, draw++, 5, 0) * 0.5), next * 0.75, steps - step - 1, depth + 1);
		}
		x = nx;
		y = ny;
		width = next;
	}
}


// The strands of a monster, the same every time for the same cell.
static std::vector<GlowSegment> const & Glow_Strands(Cell const & cell)
{
	static std::unordered_map<int, std::vector<GlowSegment>> strands;
	int const packed = Pack_Cell(cell);
	auto found = strands.find(packed);
	if (found != strands.end()) {
		return(found->second);
	}
	std::vector<GlowSegment> & segments = strands[packed];
	int draw = 0;
	int const count = 6 + int(Hash_Fraction(packed, draw++, 6, 0) * 3);
	double const base = Hash_Fraction(packed, draw++, 7, 0) * 6.2832;
	for (int strand = 0; strand < count; strand++) {
		double const angle = base + strand * 6.2832 / count + (Hash_Fraction(packed, draw++, 8, 0) - 0.5) * 0.7;
		int const steps = 5 + int(Hash_Fraction(packed, draw++, 9, 0) * 4);
		Grow_Strand(segments, packed, draw, std::cos(angle) * 0.5, std::sin(angle) * 0.5, angle, 0.45, steps, 0);
	}
	return(segments);
}


// The red of the last level spreads like veins over the veins: a small core at the mouth and winding strands that
// branch out in every direction and thin away, each with a soft glow around it.
// The strands are grown to reach about three cells; the reach scales them to the level's own reach.
static double Red_Reach(VeinholeMonsterClass const * monster)
{
	VeinholeLevelRules const & rules = Rules_For(Veinhole_Level(monster));
	return(rules.RedReach > 0 ? rules.RedReach : rules.ZoneRadius);
}


// No red haze round the body (the author's decision); only its veins turn red, out to its red vein reach.
static double Red_Core(VeinholeMonsterClass const * monster, double gx, double gy)
{
	double const reach = Rules_For(Veinhole_Level(monster)).RedVeinReach;
	if (reach <= 0) {
		return(0);
	}
	return(std::clamp((reach - std::sqrt(gx * gx + gy * gy)) / 0.5, 0.0, 1.0));
}


// Tints a bare ground pixel red: evenly all over round the body, in fine grains along the strands further out.
static bool Red_Ground(unsigned short & pixel, RGBClass const & rgb, double zone, double core, double mouth, int mx, int my)
{
	int const r = rgb.Get_Red();
	int const g = rgb.Get_Green();
	int const b = rgb.Get_Blue();
	int const lit = (r + g + b) / 3;
	// Teeth in the mouth and the flesh of the body drawn on the cell keep their own colours.
	if ((lit > 150 && mouth < 1.2) || std::max({r, g, b}) - std::min({r, g, b}) > 70) {
		return(false);
	}
	if (core > 0) {
		double const a = 0.85 * core;
		double const grain = 0.85 + 0.3 * Hash_Fraction(7, mx, my, 0);
		int const tr = std::min(255, int((60 + lit * 0.9) * grain));
		int const tg = int(lit * 0.28 * grain);
		int const tb = int(lit * 0.22 * grain);
		pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(int(r + (tr - r) * a), int(g + (tg - g) * a), int(b + (tb - b) * a));
		return(true);
	}
	if (zone <= 0 || lit < 28 || lit > 150 || std::max({r, g, b}) - std::min({r, g, b}) > 60) {
		return(false);
	}
	if (Hash_Fraction(7, mx, my, 0) < 0.5 * zone) {
		pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(std::min(255, 70 + lit), lit / 3, lit / 4);
	} else {
		double const a = 0.45 * zone;
		pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(int(r + (170 - r) * a), int(g * (1 - a)), int(b * (1 - a)));
	}
	return(true);
}


static double Glow_Zone(Cell const & monster, double gx, double gy, double reach)
{
	double zone = 0;
	gx *= 3.0 / reach;
	gy *= 3.0 / reach;
	for (GlowSegment const & segment : Glow_Strands(monster)) {
		double const vx = segment.X2 - segment.X1;
		double const vy = segment.Y2 - segment.Y1;
		double const margin = std::max(segment.Width1, segment.Width2) * 2.2;
		if (gx < std::min(segment.X1, segment.X2) - margin || gx > std::max(segment.X1, segment.X2) + margin ||
			gy < std::min(segment.Y1, segment.Y2) - margin || gy > std::max(segment.Y1, segment.Y2) + margin) {
			continue;
		}
		double const t = std::clamp(((gx - segment.X1) * vx + (gy - segment.Y1) * vy) / (vx * vx + vy * vy), 0.0, 1.0);
		double const distance = std::hypot(gx - (segment.X1 + t * vx), gy - (segment.Y1 + t * vy));
		double const width = segment.Width1 + (segment.Width2 - segment.Width1) * t;
		double const strand = std::clamp((width - distance) / (width * 0.7), 0.0, 1.0);
		double const halo = 0.35 * std::clamp((width * 2.2 - distance) / (width * 1.5), 0.0, 1.0);
		zone = std::max(zone, std::max(strand, halo));
	}
	return(zone);
}


static void Tint_Vein(CellClass const & cell, Rect const & cliprect)
{
	if (TacticalMap != nullptr && LogicalSurface != nullptr && LogicalSurface->Bytes_Per_Pixel() == 2 && !Charred().empty()) {
		auto const found = Charred().find(Pack_Cell(cell.CellID));
		double const level = Char_Level(cell.CellID);
		if (found != Charred().end() && level > 0) {
			Char_Vein(cell, cliprect, found->second.first, level);
		}
	}
	if (TacticalMap == nullptr || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2 || VeinholeMonsterClass::VeinholeMonsters.Count() == 0) {
		return;
	}
	int const index = Map_Cell_Index(cell.CellID);
	VeinholeMonsterClass const * owner = nullptr;
	for (int i = 0; i < VeinholeMonsterClass::VeinholeMonsters.Count() && index >= 0 && index < Map_Cell_Count(); i++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[i];
		if (!monster->IsDead && monster->GrowthState != nullptr && monster->GrowthState[index]) {
			owner = monster;
			break;
		}
	}
	VeinholeMonsterClass const * dead_owner = nullptr;
	for (int i = 0; owner == nullptr && i < VeinholeMonsterClass::VeinholeMonsters.Count() && index >= 0 && index < Map_Cell_Count(); i++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[i];
		if (monster->IsDead && monster->GrowthState != nullptr && monster->GrowthState[index]) {
			dead_owner = monster;
		}
	}
	// From the second level the veins on the monster's own 3x3 cells redden, fully at the mouth and fading to the edge.
	VeinholeMonsterClass const * hole = nullptr;
	for (int i = 0; i < VeinholeMonsterClass::VeinholeMonsters.Count(); i++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[i];
		if (!monster->IsDead && Veinhole_Level(monster) >= 2 && abs(monster->CellID.X - cell.CellID.X) <= 1 && abs(monster->CellID.Y - cell.CellID.Y) <= 1) {
			hole = monster;
		}
	}
	if (owner == nullptr && dead_owner == nullptr && hole == nullptr) {
		return;
	}
	if (owner == nullptr && hole == nullptr) {
		double const dry = Drying(dead_owner, cell.CellID);
		if (dry >= 0) {
			Wither_Vein_Fade(cell, cliprect, dry);
			return;
		}
		owner = dead_owner;
	}
	if (owner == nullptr) {
		owner = hole;
	}
	if (!Severed().empty() && hole == nullptr) {
		auto const severed = Severed().find(Pack_Cell(cell.CellID));
		if (severed != Severed().end()) {
			Wither_Vein_Since(cell, cliprect, severed->second);
			return;
		}
	}
	VeinholeData const * data = Monsters().Find(owner);
	bool const under = Veinhole_Vein_Under(cell);
	TiberiumType const type = cell.Tiberium_Type_Here();
	// A field being sucked shows its color in the veins under the crystals; the last level shows red all over.
	bool const sucking = under && type != TIBERIUM_NONE && data != nullptr && Is_Sucking(owner, *data);
	bool red = !sucking && (Rules_For(Veinhole_Level(owner)).RedLook || hole != nullptr);
	// A red-looking level glows red in strands out to its red reach, strongest near the body and fading at the edge.
	VeinholeMonsterClass const * glow = nullptr;
	for (int i = 0; i < VeinholeMonsterClass::VeinholeMonsters.Count() && !sucking; i++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[i];
		if (!monster->IsDead && Rules_For(Veinhole_Level(monster)).RedLook && !Is_Closed(monster) &&
			abs(monster->CellID.X - cell.CellID.X) <= int(Red_Reach(monster) * 1.6) + 1 && abs(monster->CellID.Y - cell.CellID.Y) <= int(Red_Reach(monster) * 1.6) + 1) {
			glow = monster;
		}
	}
	// Joined networks: a vein another monster owns still turns red round a red-looking one.
	red = red || glow != nullptr;
	if (!sucking && !red) {
		return;
	}
	Point2D body;
	if (glow != nullptr) {
		TacticalMap->Coord_To_Pixel(glow->Center_Coord(), body);
		body += TacticalRect.Top_Left() - Point2D(0, 16);
	}
	Point2D mouth;
	if (hole != nullptr && !sucking) {
		TacticalMap->Coord_To_Pixel(hole->Center_Coord(), mouth);
		// The artwork sits higher than the floor of the crater: the middle of its mouth is about 16 pixels up.
		mouth += TacticalRect.Top_Left() - Point2D(0, 16);
	}
	ColorScheme const * scheme = sucking ? ColorSchemes[Tiberiums[type]->Color] : nullptr;
	double const strength = sucking ? 0.7 : 0.3;
	double const lift = sucking ? 1.6 : 1.7;
	int const darkest = sucking ? 29 : 28;

	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		return;
	}
	center += TacticalRect.Top_Left();
	Rect area = Intersect(Intersect(Rect(center.X - 25, center.Y - 13, 50, 26), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (int y = area.Y; y < area.Y + area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + y * stride);
		for (int x = area.X; x < area.X + area.Width; x++) {
			int const dx = x - center.X;
			int const dy = y - center.Y;
			if (abs(dx) / 24.0 + abs(dy) / 12.0 > 1.0) {
				continue;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
			// Pieces are hashed in map pixels, so they stay put when the view scrolls.
			int const mx = cell.CellID.X * 24 - cell.CellID.Y * 24 + dx;
			int const my = cell.CellID.X * 12 + cell.CellID.Y * 12 + dy;
			double zone = 0;
			double core = 0;
			if (glow != nullptr) {
				double const gx = (x - body.X) / 48.0 + (y - body.Y) / 24.0;
				double const gy = (y - body.Y) / 24.0 - (x - body.X) / 48.0;
				zone = Glow_Zone(glow->CellID, gx, gy, Red_Reach(glow));
				core = Red_Core(glow, gx, gy);
			}
			if (!Is_Vein_Orange(rgb, hole != nullptr && !sucking && !Rules_For(Veinhole_Level(hole)).RedLook)) {
				Red_Ground(row[x], rgb, zone, 0, glow != nullptr ? std::hypot((x - body.X) / 48.0, (y - body.Y + 16) / 24.0) : 9.0, mx, my);
				continue;
			}
			double chance = Rules_For(Veinhole_Level(owner)).RedLook || sucking ? strength : 0.0;
			chance = std::max(chance, std::max(strength + 0.45 * zone, core));
			if (hole != nullptr && !sucking) {
				double const d = abs(x - mouth.X) / 72.0 + abs(y - mouth.Y) / 36.0;
				chance = std::max(chance, std::min(1.0, 2.0 * (1.0 - d)));
			}
			if (core < 0.5 && (Hash_Fraction(sucking ? 4 : 5, mx >> 2, my >> 2, 0) >= chance || (Hash_Fraction(6, mx, my, 0) >= 0.8 && core < 0.3))) {
				continue;
			}
			int const shade = (rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue()) / 3;
			int const color = std::clamp(16 + int(std::lround((1 - std::min(255.0, shade * lift) / 255) * 15)), 16, darkest);
			row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(Feed_Ramp(scheme, color));
		}
	}
	LogicalSurface->Unlock();
}


void Veinhole_Tint_Vein(CellClass const & cell, Rect const & cliprect)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (Drawn_Terrain().empty() || TacticalMap == nullptr || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2) {
		Tint_Vein(cell, cliprect);
		return;
	}
	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		Tint_Vein(cell, cliprect);
		return;
	}
	center += TacticalRect.Top_Left();
	Rect const around(center.X - 32, center.Y - 20, 64, 40);
	std::vector<std::pair<unsigned short *, unsigned short>> kept;
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (DrawnTerrain const & drawn : Drawn_Terrain()) {
		Rect const overlap = Intersect(drawn.Area, around);
		if (!overlap.Is_Valid()) {
			continue;
		}
		for (int y = overlap.Y; y < overlap.Y + overlap.Height; y++) {
			for (int x = overlap.X; x < overlap.X + overlap.Width; x++) {
				if (drawn.Mask[size_t(y - drawn.Area.Y) * drawn.Area.Width + (x - drawn.Area.X)] != 0) {
					unsigned short * pixel = (unsigned short *)(bits + y * stride) + x;
					kept.push_back({pixel, *pixel});
				}
			}
		}
	}
	LogicalSurface->Unlock();
	Tint_Vein(cell, cliprect);
	if (!kept.empty()) {
		LogicalSurface->Lock(Point2D(0, 0));
		for (auto const & entry : kept) {
			*entry.first = entry.second;
		}
		LogicalSurface->Unlock();
	}
}


// A thin soot on the ground of a charred cell, only on the side of the wall.
static void Draw_Soot(Rect const & cliprect)
{
	if (Charred().empty()) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (auto const & entry : Charred()) {
		Cell const cell = Unpack_Cell(entry.first);
		double const level = Char_Level(cell);
		CellClass const & cellptr = Map[cell];
		if (level < 0.5 || cellptr.IsFogged || cellptr.Cell_Building() != nullptr) {
			continue;
		}
		Point2D center;
		if (!TacticalMap->Coord_To_Pixel(Coord(cell, Map.Get_Height_GL(Coord(cell, 0))), center)) {
			continue;
		}
		center += TacticalRect.Top_Left();
		Rect const area = Intersect(Intersect(Rect(center.X - 25, center.Y - 13, 50, 26), cliprect), LogicalSurface->Get_Rect());
		if (!area.Is_Valid()) {
			continue;
		}
		for (int y = area.Y; y < area.Y + area.Height; y++) {
			unsigned short * row = (unsigned short *)(bits + y * stride);
			for (int x = area.X; x < area.X + area.Width; x++) {
				int const dx = x - center.X;
				int const dy = y - center.Y;
				if (abs(dx) / 24.0 + abs(dy) / 12.0 > 1.0) {
					continue;
				}
				double const heat = level * Char_Heat(entry.second.first, dx / 48.0 + dy / 24.0, dy / 24.0 - dx / 48.0);
				int const mx = cell.X * 24 - cell.Y * 24 + dx;
				int const my = cell.X * 12 + cell.Y * 12 + dy;
				if (Hash_Fraction(13, mx, my, 0) >= (heat - 0.55) * 1.4) {
					continue;
				}
				RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
				int const shade = (rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue()) / 3;
				int const soot = 16 + shade / 5;
				row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(soot + 3, soot + 1, soot);
			}
		}
	}
	LogicalSurface->Unlock();
}


// Artwork of an egg: frames of its pulse in RGBA, with the point of the ground under it.
struct EggArt
{
	int Width = 0;
	int Height = 0;
	int Frames = 0;
	int X = 0;
	int Y = 0;
	unsigned char const * Pixels = nullptr;
};


static void Load_Egg_Art(char const * name, EggArt & art)
{
	unsigned char const * data = (unsigned char const *)Load_Shape(name);
	if (data != nullptr && memcmp(data, "VEGG", 4) == 0) {
		auto word = [data](int index) { return(int(data[4 + index * 2]) | (int(data[5 + index * 2]) << 8)); };
		art.Width = word(0);
		art.Height = word(1);
		art.Frames = word(2);
		art.X = word(3);
		art.Y = word(4);
		art.Pixels = data + 14;
	}
}


static EggArt const & Hatch_Art(void)
{
	static EggArt art;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		Load_Egg_Art("VEINHATCH.RGB", art);
	}
	return(art);
}


static EggArt const & Egg_Art(void)
{
	static EggArt art;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		unsigned char const * data = (unsigned char const *)Load_Shape("VEINEGG.RGB");
		if (data != nullptr && memcmp(data, "VEGG", 4) == 0) {
			auto word = [data](int index) { return(int(data[4 + index * 2]) | (int(data[5 + index * 2]) << 8)); };
			art.Width = word(0);
			art.Height = word(1);
			art.Frames = word(2);
			art.X = word(3);
			art.Y = word(4);
			art.Pixels = data + 14;
		}
	}
	return(art);
}


// Thin dark red veins from the egg to the red crystals round it, with drops flowing to the egg.
static void Draw_Egg_Veins(TentacleCanvas & canvas, Cell const & center, Point2D const & base)
{
	std::vector<std::pair<double, Cell>> found;
	for (int dy = -3; dy <= 3; dy++) {
		for (int dx = -3; dx <= 3; dx++) {
			int const distance = dx * dx + dy * dy;
			Cell const cell(short(center.X + dx), short(center.Y + dy));
			if (distance < 4 || distance > 10 || !Is_Red_Cell(cell)) {
				continue;
			}
			found.push_back({std::atan2(double(dx + dy), double(dx - dy) * 2.0), cell});
		}
	}
	std::vector<Cell> chosen;
	for (int k = 0; k < 5 && !found.empty(); k++) {
		double const wanted = -3.14159265 + k * 2 * 3.14159265 / 5 + 0.4;
		auto best = found.begin();
		double best_gap = 10;
		for (auto entry = found.begin(); entry != found.end(); ++entry) {
			double const gap = std::fabs(std::atan2(std::sin(entry->first - wanted), std::cos(entry->first - wanted)));
			if (gap < best_gap) {
				best_gap = gap;
				best = entry;
			}
		}
		chosen.push_back(best->second);
		found.erase(best);
	}
	for (size_t j = 0; j < chosen.size(); j++) {
		Point2D target;
		Coord const coord = Coord_Whole(chosen[j]);
		if (!TacticalMap->Coord_To_Pixel(Coord(coord.X, coord.Y, Map.Get_Height_GL(coord)), target)) {
			continue;
		}
		unsigned int seed = (unsigned int)Pack_Cell(chosen[j]) * 2654435761u + 4;
		double x = base.X;
		double y = base.Y + 2;
		for (int i = 0; i < 80 && std::hypot(target.X - x, target.Y - y) > 1.2; i++) {
			seed = seed * 1103515245u + 12345u;
			double const jitter = (double((seed >> 16) & 0x7FFF) / 32767.0 - 0.5) * 0.9;
			double const angle = std::atan2(target.Y - y, target.X - x) + jitter;
			x += std::cos(angle);
			y += std::sin(angle);
			int const px = (int)std::lround(x);
			int const py = (int)std::lround(y);
			canvas.Blend(px, py + 1, 60, 18, 6, 153);
			if ((i + Frame / 2 + int(j) * 3) % 7 == 0) {
				canvas.Put(px, py, RGBClass(255, 90, 70));
			} else {
				canvas.Put(px, py, RGBClass(170, 36, 22));
			}
		}
		for (int dy = -1; dy <= 1; dy++) {
			for (int dx = -1; dx <= 1; dx++) {
				if (abs(dx) + abs(dy) <= 1) {
					canvas.Blend(target.X + dx, target.Y + dy, 196, 80, 28, 128);
				}
			}
		}
	}
}


// Eggs pulse once in two seconds, four times as fast in the last ten seconds before they hatch.
static void Draw_Eggs(Rect const & cliprect)
{
	EggArt const & art = Egg_Art();
	if (Eggs().empty() || art.Pixels == nullptr || art.Frames <= 0) {
		return;
	}
	TentacleCanvas canvas(cliprect);
	for (VeinholeEgg const & egg : Eggs()) {
		if (egg.Object == nullptr || egg.Object->IsInLimbo) {
			continue;
		}
		Cell const cell = Unpack_Cell(egg.Center);
		Coord const whole = Coord_Whole(cell);
		Coord const coord(whole.X, whole.Y, Map.Get_Height_GL(whole));
		Point2D base;
		if (Map.Is_Fogged(coord) || !TacticalMap->Coord_To_Pixel(coord, base)) {
			continue;
		}
		EggArt const * drawn = &art;
		int frame = 0;
		if (egg.Hatch >= 0 && Hatch_Art().Pixels != nullptr && Hatch_Art().Frames > 0) {
			// Hatching: the egg cracks from the top, the tentacles part and sink, the egg sinks into a pit.
			drawn = &Hatch_Art();
			frame = std::clamp((Frame - egg.Hatch) * drawn->Frames / HATCH_FRAMES, 0, drawn->Frames - 1);
		} else {
			Draw_Egg_Veins(canvas, cell, base);
			int const period = egg.Left <= 10 * TICKS_PER_SECOND ? TICKS_PER_SECOND / 2 : TICKS_PER_SECOND * 2;
			frame = std::clamp((Frame % period) * art.Frames / period, 0, art.Frames - 1);
		}
		unsigned char const * pixels = drawn->Pixels + frame * drawn->Width * drawn->Height * 4;
		for (int y = 0; y < drawn->Height; y++) {
			for (int x = 0; x < drawn->Width; x++) {
				unsigned char const * p = pixels + (y * drawn->Width + x) * 4;
				if (p[3] != 0) {
					canvas.Blend(base.X - drawn->X + x, base.Y - drawn->Y + y, p[0], p[1], p[2], p[3]);
				}
			}
		}
	}
}


void Veinhole_Draw_Soot(Rect const & cliprect)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (TacticalMap == nullptr || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2) {
		return;
	}
	Draw_Soot(cliprect);
	Draw_Eggs(cliprect);
}


// A closed monster takes a bluish violet tint, and a bar above it shows how long it stays closed.
// A bar with a word and the seconds left over it, centered on the given screen point: the EMP bar over a closed monster
// and the bypass bar over a building an engineer keeps working. In the last ten seconds it turns orange and blinks.
static void Draw_Timer_Bar(Rect const & cliprect, Point2D const & middle, int left, int total, char const * label, bool green)
{
	if (total <= 0 || left <= 0) {
		return;
	}
	int const width = 90;
	int const filled = width * std::min(left, total) / total;
	Point2D const top(middle.X - width / 2 - cliprect.X, middle.Y - cliprect.Y);
	bool const ending = left <= 10 * TICKS_PER_SECOND;
	bool const lit = !ending || (Frame % 10) < 7;
	for (int line = 0; line < 6; line++) {
		LogicalSurface->Draw_Line(cliprect, top + Point2D(-1, line), top + Point2D(width, line), DSurface::Build_Hicolor_Pixel(28, 26, 40));
	}
	for (int line = 1; line < 5; line++) {
		if (filled > 0 && lit) {
			int const color = ending
				? DSurface::Build_Hicolor_Pixel(255, line == 1 ? 200 : 150, line == 1 ? 120 : 60)
				: green
				? DSurface::Build_Hicolor_Pixel(line == 1 ? 170 : 110, 255, line == 1 ? 150 : 90)
				: DSurface::Build_Hicolor_Pixel(line == 1 ? 190 : 150, line == 1 ? 180 : 140, 255);
			LogicalSurface->Draw_Line(cliprect, top + Point2D(0, line), top + Point2D(filled - 1, line), color);
		}
	}
	// Above the bar the word and the seconds left.
	static ColorScheme * const blue = Fetch_Scheme_By_Name("LightBlue");
	static ColorScheme * const light_green = Fetch_Scheme_By_Name("LightGreen") != nullptr ? Fetch_Scheme_By_Name("LightGreen") : Fetch_Scheme_By_Name("Green");
	static ColorScheme * const orange = Fetch_Scheme_By_Name("LightOrange") != nullptr ? Fetch_Scheme_By_Name("LightOrange") : Fetch_Scheme_By_Name("Yellow");
	static ColorScheme * const black = Fetch_Scheme_By_Name("Black");
	ColorScheme * const scheme = ending ? orange : green ? light_green : blue;
	if (scheme != nullptr) {
		char text[40];
		std::snprintf(text, sizeof(text), "%s %d s", label, (left + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND);
		Point2D const at = top + Point2D(width / 2, -12);
		// A dark outline keeps the words readable over the orange veins.
		if (black != nullptr) {
			static Point2D const around[] = { Point2D(-1, 0), Point2D(1, 0), Point2D(0, -1), Point2D(0, 1), Point2D(1, 1) };
			for (Point2D const & offset : around) {
				Fancy_Text_Print(text, *LogicalSurface, cliprect, at + offset, black, TBLACK, TextPrintType(TPF_6PT_GRAD | TPF_CENTER | TPF_NOSHADOW));
			}
		}
		Fancy_Text_Print(text, *LogicalSurface, cliprect, at, scheme, TBLACK, TextPrintType(TPF_6PT_GRAD | TPF_CENTER | TPF_NOSHADOW));
	}
}


static void Draw_Closed(Rect const & cliprect, VeinholeMonsterClass const * monster, VeinholeData const & data)
{
	if (Frame >= data.ClosedUntil || data.ClosedFrames <= 0) {
		return;
	}
	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(monster->Center_Coord(), center)) {
		return;
	}
	center += cliprect.Top_Left();
	Rect const area = Intersect(Intersect(Rect(center.X - 80, center.Y - 60, 160, 100), cliprect), LogicalSurface->Get_Rect());
	if (area.Is_Valid() && LogicalSurface->Bytes_Per_Pixel() == 2) {
		unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
		if (bits != nullptr) {
			int const stride = LogicalSurface->Stride();
			for (int y = area.Y; y < area.Y + area.Height; y++) {
				unsigned short * row = (unsigned short *)(bits + y * stride);
				for (int x = area.X; x < area.X + area.Width; x++) {
					double const d = std::hypot((x - center.X) / 78.0, (y - center.Y + 12) / 46.0);
					if (d > 1.0) {
						continue;
					}
					double const mix = 0.45 * (1 - d * d);
					RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
					row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(
						int(rgb.Get_Red() * (1 - mix) + 150 * mix),
						int(rgb.Get_Green() * (1 - mix) + 110 * mix),
						int(rgb.Get_Blue() * (1 - mix) + 235 * mix));
				}
			}
			LogicalSurface->Unlock();
		}
	}
	int const left = std::max(0, data.ClosedUntil - Frame);
	Draw_Timer_Bar(cliprect, Point2D(center.X, center.Y - 66), left, data.ClosedFrames, "EMP", false);
}


// Reddens the ground the body's own artwork brings round it, as the cells round it are reddened, since the body is
// drawn over them.
// The 3x3 plate of the body's artwork takes the red of the cells round it: its orange veins redden and the red strands
// run on over its ground up to the flesh. The body is drawn after its cells are tinted, so its plate is tinted here.
static void Draw_Red_Plate_Veins(Rect const & cliprect, VeinholeMonsterClass const * monster, Point2D const & center)
{
	TentacleCanvas canvas(cliprect);
	double const reach = Red_Reach(monster);
	for (int dy = -38; dy <= 38; dy++) {
		for (int dx = -74; dx <= 74; dx++) {
			if (abs(dx) / 74.0 + abs(dy) / 38.0 > 1.0) {
				continue;
			}
			unsigned short * pixel = canvas.At(center.X + dx, center.Y - 16 + dy);
			if (pixel == nullptr) {
				continue;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(*pixel);
			double const gx = dx / 48.0 + dy / 24.0;
			double const gy = dy / 24.0 - dx / 48.0;
			double const zone = Glow_Zone(monster->CellID, gx, gy, reach);
			double const core = Red_Core(monster, gx, gy);
			if (!Is_Vein_Orange(rgb, false)) {
				int const mx = monster->CellID.X * 24 - monster->CellID.Y * 24 + dx;
				int const my = monster->CellID.X * 12 + monster->CellID.Y * 12 + dy - 16;
				Red_Ground(*pixel, rgb, zone, 0, std::hypot(dx / 48.0, dy / 24.0), mx, my);
				continue;
			}
			if (std::max(core, zone) < 0.5) {
				continue;
			}
			int const shade = (rgb.Get_Red() + rgb.Get_Green() + rgb.Get_Blue()) / 3;
			int const color = std::clamp(16 + int(std::lround((1 - std::min(255.0, shade * 1.7) / 255) * 15)), 16, 28);
			*pixel = (unsigned short)DSurface::Build_Hicolor_Pixel(Feed_Ramp(nullptr, color));
		}
	}
}


void Veinhole_Draw_Tentacles(Rect const & cliprect)
{
	if (!Veinhole_Extension()) {
		return;
	}
	Drawn_Terrain().clear();
	if (TacticalMap == nullptr || LogicalSurface == nullptr) {
		return;
	}
	for (int index = 0; index < VeinholeMonsterClass::VeinholeMonsters.Count(); index++) {
		VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[index];
		VeinholeData const * data = Monsters().Find(monster);
		if (data == nullptr || monster->IsDead || Map.Is_Fogged(monster->Center_Coord())) {
			continue;
		}
		Draw_Feeding(cliprect, monster, *data);
		Draw_Closed(cliprect, monster, *data);
		Point2D center;
		if (!TacticalMap->Coord_To_Pixel(monster->Center_Coord(), center)) {
			continue;
		}
		if (Rules_For(Veinhole_Level(monster)).RedLook && !Is_Closed(monster) && Dying_Ticks(monster) < 0) {
			Draw_Red_Plate_Veins(cliprect, monster, center);
		}
		Draw_Mouth_Tentacles(cliprect, monster, center);
		// A level with one tentacle sends it from the middle of its mouth, the others from the rim toward the prey.
		VeinholeLevelRules const & tentacles = Rules_For(Veinhole_Level(monster));
		double const thick = tentacles.TentacleScale;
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
			double const rootx = tentacles.TentacleCenter ? center.X - 3.0 : center.X + dx * 26;
			double const rooty = tentacles.TentacleCenter ? center.Y - 3.0 : center.Y + dy * 13;
			double const lipx = tentacles.TentacleCenter ? rootx : center.X + dx * 14;
			double const lipy = tentacles.TentacleCenter ? rooty : center.Y + dy * 7;
			double const gx = dx;
			double const gy = dy / 2;

			int const age = Frame - grab.Start;
			(void)gx;
			(void)gy;
			if (age < GRAB_REACH) {
				double const t = Smooth(double(age) / GRAB_REACH);
				Draw_Tentacle(cliprect, rootx, rooty, rootx + (fx - rootx) * t, rooty + (fy - rooty) * t, 1.2, thick);
			} else if (age < GRAB_LAY) {
				// The end coils round the soldier loop by loop, then holds it.
				double const share = std::min(1.0, double(age - GRAB_REACH) / (GRAB_WRAP - GRAB_REACH));
				Draw_Tentacle(cliprect, rootx, rooty, fx, fy, 2.0, thick);
				Draw_Knot(cliprect, fx, fy, share, std::sqrt(thick), age);
			} else {
				double const t = Smooth(double(age - GRAB_LAY) / (GRAB_DRAG - GRAB_LAY));
				double const bx = fx + (lipx - fx) * t;
				double const by = fy + (lipy - fy) * t;
				double scale = 1.0;
				if (age >= GRAB_DRAG) {
					scale = 1 - std::clamp(double(age - GRAB_DRAG) / (GRAB_END - GRAB_DRAG), 0.0, 1.0);
				}
				Draw_Tentacle(cliprect, rootx, rooty, bx, by, 2.2, thick);
				Draw_Knot(cliprect, bx, by, 1.0, scale * std::sqrt(thick), age);
			}
		}
		for (VeinholeCrush const & crush : data->Crushes) {
			if (crush.Victim == nullptr || crush.Victim->IsInLimbo) {
				continue;
			}
			Point2D hull;
			if (!TacticalMap->Coord_To_Pixel(crush.Victim->Center_Coord(), hull)) {
				continue;
			}
			double dx = hull.X - center.X;
			double dy = (hull.Y - center.Y) * 2;
			double const d = std::max(1.0, std::hypot(dx, dy));
			dx /= d;
			dy /= d;
			double const rootx = tentacles.TentacleCenter ? center.X - 3.0 : center.X + dx * 26;
			double const rooty = tentacles.TentacleCenter ? center.Y - 3.0 : center.Y + dy * 13;
			int const age = Frame - crush.Start;
			if (age < GRAB_REACH) {
				double const t = Smooth(double(age) / GRAB_REACH);
				Draw_Tentacle(cliprect, rootx, rooty, rootx + (hull.X - rootx) * t, rooty + (hull.Y - rooty) * t, 1.2, thick);
				continue;
			}
			// Three coils round the hull, each pulled a little in turn as the tentacle squeezes.
			// (drawn below)
			for (int coil = 0; coil < 3; coil++) {
				double const phase = (age + coil * 5) * 0.35;
				double const ox = std::sin(phase + coil * 2.1) * 9;
				double const oy = (coil - 1) * 5 + std::cos(phase) * 2;
				Draw_Tentacle(cliprect, rootx, rooty, hull.X + ox, hull.Y + oy, 1.2, thick);
			}
		}
		for (VeinholeStab const & stab : data->Stabs) {
			if (stab.Victim == nullptr || stab.Victim->IsInLimbo) {
				continue;
			}
			Point2D body;
			if (!TacticalMap->Coord_To_Pixel(stab.Victim->Center_Coord(), body)) {
				continue;
			}
			// The root sits on the edge of the 5x5 field round the head, on the side of the target.
			// By an egg it rises at the edge of the 3x3 field round the egg instead.
			Point2D origin = center;
			double half_width = 120;
			double half_height = 60;
			if (stab.Egg >= 0) {
				Coord const whole = Coord_Whole(Unpack_Cell(stab.Egg));
				Point2D at;
				if (TacticalMap->Coord_To_Pixel(Coord(whole.X, whole.Y, Map.Get_Height_GL(whole)), at)) {
					origin = at;
					half_width = 72;
					half_height = 36;
				}
			}
			double const dx = body.X - origin.X;
			double const dy = body.Y - origin.Y;
			double const edge = 1.0 / std::max(0.01, std::fabs(dx) / half_width + std::fabs(dy) / half_height);
			double const rootx = origin.X + dx * std::min(1.0, edge);
			double const rooty = origin.Y + dy * std::min(1.0, edge);
			{
				TentacleCanvas canvas(cliprect);
				for (int my = -3; my <= 3; my++) {
					for (int mx = -8; mx <= 8; mx++) {
						if ((mx / 8.0) * (mx / 8.0) + (my / 3.0) * (my / 3.0) <= 1.0) {
							canvas.Darken((int)rootx + mx, (int)rooty + my);
						}
					}
				}
			}
			int const age = Frame - stab.Start;
			double const t = age < GRAB_REACH ? Smooth(double(age) / GRAB_REACH) : 1.0;
			// After the strike the tip jabs up and down into the target once a second.
			double const jab = age < GRAB_REACH ? 0.0 : std::fabs(std::sin((age - GRAB_REACH) * 3.14159265 / TICKS_PER_SECOND)) * 6;
			FleshRamp = RedFlesh;
			Draw_Tentacle(cliprect, rootx, rooty, rootx + (body.X - rootx) * t, rooty + (body.Y - 4 - jab - rooty) * t, 0.6, 1.0);
			FleshRamp = Flesh;
		}
	}
	// Bars over buildings an engineer keeps working, drawn over the buildings like the EMP bars.
	for (auto const & bar : Bypass_Bars()) {
		Draw_Timer_Bar(cliprect, bar.second - Point2D(0, 8), Veinhole_Bypass_Left(bar.first), General.BypassTime * TICKS_PER_SECOND,
			General.BypassLabel.c_str(), General.BypassGreen);
	}
	Bypass_Bars().clear();
}


static void Serialize_Pairs(SaveStreamClass & stream, std::vector<std::pair<int, int>> & pairs)
{
	int count = (int)pairs.size();
	stream.Serialize(count);
	if (stream.Is_Loading()) {
		if (!stream.Fits(count, 8)) {
			return;
		}
		pairs.assign(count, {0, 0});
	}
	for (auto & entry : pairs) {
		stream.Serialize(entry.first);
		stream.Serialize(entry.second);
	}
}


// The settings are read from the rules only when a scenario starts, so a saved game carries them; the pointers
// are found again after the load.
static void Serialize_Settings(SaveStreamClass & stream)
{
	for (VeinholeLevelRules & level : General.Levels) {
		stream.Serialize(level.TypeName);
		stream.Serialize(level.Image);
		stream.Serialize(level.MaxGrowth);
		stream.Serialize(level.VeinDamage);
		stream.Serialize(level.EatsTiberium);
		stream.Serialize(level.EatsOnlyRed);
		stream.Serialize(level.EatsToLimit);
		stream.Serialize(level.RedTime);
		stream.Serialize(level.FeedRate);
		stream.Serialize(level.TentacleCount);
		stream.Serialize(level.TentacleRange);
		stream.Serialize(level.AbsorbDamage);
		stream.Serialize(level.AbsorbEvery);
		stream.Serialize(level.AbsorbFloor);
		stream.Serialize(level.Provokes);
		stream.Serialize(level.MouthTentacles);
		stream.Serialize(level.MouthTentacleCount);
		stream.Serialize(level.RedTentacles);
		stream.Serialize(level.RedTentacleRange);
		stream.Serialize(level.TentacleCenter);
		stream.Serialize(level.TentacleScale);
		stream.Serialize(level.MakesRed);
		stream.Serialize(level.LaysEggs);
		stream.Serialize(level.RedLook);
		stream.Serialize(level.RedReach);
		stream.Serialize(level.RedVeinReach);
		stream.Serialize(level.ZoneDamage);
		stream.Serialize(level.VeinSpeed);
		stream.Serialize(level.HoldSeconds);
		stream.Serialize(level.FreeSeconds);
		stream.Serialize(level.PullSeconds);
		stream.Serialize(level.ZoneRadius);
		stream.Serialize(level.ZoneVehicleDamage);
		stream.Serialize(level.ZoneVehicleSpeed);
		stream.Serialize(level.PoreGas);
		stream.Serialize(level.DeathGas);
		stream.Serialize(level.DeathGasRadius);
		stream.Serialize(level.PromoteFood);
		stream.Serialize(level.PromoteMinutes);
		stream.Serialize(level.PromoteVeins);
		stream.Serialize(level.PromoteVeinsSeconds);
		stream.Serialize(level.PromoteHealth);
		stream.Serialize(level.EMPTime);
		stream.Serialize(level.CrateMoney);
	}
	stream.Serialize(General.VeinsHurtOnlyHeavy);
	stream.Serialize(General.Extension);
	stream.Serialize(General.VeinsTouchTiberium);
	stream.Serialize(General.VeinTracks);
	stream.Serialize(General.VeinTrainSeconds);
	stream.Serialize(General.VeinTrainDamage);
	stream.Serialize(General.VeinCliffs);
	stream.Serialize(General.HarvesterSpill);
	stream.Serialize(General.FeedRate);
	stream.Serialize(General.FoodPerVein);
	stream.Serialize(General.SiloBite);
	stream.Serialize(General.FuelBite);
	stream.Serialize(General.MaxShare);
	stream.Serialize(General.SonicCrushTiberium);
	stream.Serialize(General.OpenMouthDamage);
	stream.Serialize(General.StormBoltShare);
	stream.Serialize(General.SuperWeaponKills);
	stream.Serialize(General.SuperWarheads);
	stream.Serialize(General.SonicTiberiumDamage);
	stream.Serialize(General.HealRate);
	stream.Serialize(General.KillHeal);
	stream.Serialize(General.TentacleRange);
	stream.Serialize(General.TentacleRate);
	stream.Serialize(General.TentacleCount);
	stream.Serialize(General.CrushDamage);
	stream.Serialize(General.EntwineShare);
	stream.Serialize(General.EntwineTime);
	stream.Serialize(General.BypassTime);
	stream.Serialize(General.BypassLabel);
	stream.Serialize(General.BypassGreen);
	stream.Serialize(General.VeinPrice);
	stream.Serialize(General.RedTiberiumName);
	stream.Serialize(General.RedPathCost);
	stream.Serialize(General.RedTiberium);
	stream.Serialize(General.RedTime);
	stream.Serialize(General.RedSpreadTime);
	stream.Serialize(General.SkirmishTopLevel);
	stream.Serialize(General.EggTypeName);
	for (auto & item : General.EggMinutes) {
		stream.Serialize(item);
	}
	stream.Serialize(General.EggSpacing);
	stream.Serialize(General.EggMonsterLimit);
	stream.Serialize(General.EggFieldSeconds);
	stream.Serialize(General.EggPauseSeconds);
	stream.Serialize(General.EggHatchSeconds);
	stream.Serialize(General.EggCellSeconds);
	stream.Serialize(General.EggLeastSeconds);
	stream.Serialize(General.EggBiteSeconds);
	stream.Serialize(General.EggReach);
	stream.Serialize(General.EggCrateMoney);
	stream.Serialize(General.EggGuardRange);
	stream.Serialize(General.EggGuardSeconds);
	stream.Serialize(General.StabBodyName);
	stream.Serialize(General.StabRegrowSeconds);
	stream.Serialize(General.CutScarTime);
	std::vector<std::string> fuel_names;
	std::vector<int> fuel_credits;
	for (auto const & entry : Fuel_Types()) {
		fuel_names.push_back(entry.first);
		fuel_credits.push_back(entry.second);
	}
	stream.Serialize(fuel_names);
	stream.Serialize(fuel_credits);
	if (stream.Is_Loading()) {
		Fuel_Types().clear();
		for (std::size_t index = 0; index < fuel_names.size() && index < fuel_credits.size(); index++) {
			Fuel_Types()[fuel_names[index]] = fuel_credits[index];
		}
		for (VeinholeLevelRules & level : General.Levels) {
			level.Type = nullptr;
			level.Shape = nullptr;
		}
	}
}


void Veinhole_Serialize(SaveStreamClass & stream)
{
	Serialize_Settings(stream);
	Serialize_Pairs(stream, Crates());
	Serialize_Pairs(stream, Crate_Drops());
	Serialize_Pairs(stream, Crate_Drop_Frames());
	Serialize_Pairs(stream, Pits());
	{
		std::vector<std::pair<int, int>> levels;
		std::vector<std::pair<int, int>> frames;
		for (auto const & entry : Charred()) {
			levels.push_back({entry.first, entry.second.first});
			frames.push_back({entry.first, entry.second.second});
		}
		Serialize_Pairs(stream, levels);
		Serialize_Pairs(stream, frames);
		if (stream.Is_Loading()) {
			Charred().clear();
			for (std::size_t i = 0; i < levels.size() && i < frames.size(); i++) {
				Charred()[levels[i].first] = {levels[i].second, frames[i].second};
			}
		}
	}
	{
		std::vector<std::pair<int, int>> under(Under().begin(), Under().end());
		Serialize_Pairs(stream, under);
		std::vector<std::pair<int, int>> red(Red_Progress().begin(), Red_Progress().end());
		Serialize_Pairs(stream, red);
		if (stream.Is_Loading()) {
			Under() = std::unordered_map<int, int>(under.begin(), under.end());
			Red_Progress() = std::unordered_map<int, int>(red.begin(), red.end());
		}
	}
	Serialize_Pairs(stream, Red_Timers());
	{
		std::vector<std::pair<int, int>> severed(Severed().begin(), Severed().end());
		Serialize_Pairs(stream, severed);
		Serialize_Pairs(stream, Pending_Cuts());
		std::vector<std::pair<int, int>> scars(Scars().begin(), Scars().end());
		Serialize_Pairs(stream, scars);
		if (stream.Is_Loading()) {
			Scars() = std::unordered_map<int, int>(scars.begin(), scars.end());
		}
		if (stream.Is_Loading()) {
			Severed() = std::unordered_map<int, int>(severed.begin(), severed.end());
		}
	}
	Entwined().Serialize(stream, [](SaveStreamClass & s, EntwineData & data) {
		s.Serialize(data.Progress);
		s.Serialize(data.Bypass);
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
		for (VeinholeCrush & crush : data.Crushes) {
			s.Serialize(crush.Victim);
			s.Serialize(crush.Start);
		}
		for (VeinholeStab & stab : data.Stabs) {
			s.Serialize(stab.Victim);
			s.Serialize(stab.Start);
			s.Serialize(stab.Egg);
			s.Serialize(stab.Body);
		}
		for (int & regrow : data.StabRegrow) {
			s.Serialize(regrow);
		}
		s.Serialize(data.NextGrab);
		s.Serialize(data.NextStab);
		s.Serialize(data.ClosedUntil);
		s.Serialize(data.ClosedFrames);
		s.Serialize(data.FeedFrom);
		s.Serialize(data.FeedType);
		s.Serialize(data.FeedUntil);
		s.Serialize(data.Food);
		s.Serialize(data.Grown);
		s.Serialize(data.LevelFrame);
		s.Serialize(data.VeinsFrame);
		s.Serialize(data.NextFeed);
		s.Serialize(data.NextHeal);
		s.Serialize(data.Scanned);
		s.Serialize(data.EggPause);
		s.Serialize(data.LastEgg);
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
		s.Serialize(data.DyingSince);
		s.Serialize(data.DeathGasOut);
		std::vector<std::pair<int, int>> fields(data.EggFields.begin(), data.EggFields.end());
		Serialize_Pairs(s, fields);
		if (s.Is_Loading()) {
			data.EggFields = std::unordered_map<int, int>(fields.begin(), fields.end());
		}
	});
	int eggs = (int)Eggs().size();
	stream.Serialize(eggs);
	if (stream.Is_Loading()) {
		Eggs().assign(std::max(0, std::min(eggs, 64)), VeinholeEgg());
	}
	for (VeinholeEgg & egg : Eggs()) {
		stream.Serialize(egg.Object);
		stream.Serialize(egg.Center);
		stream.Serialize(egg.Mother);
		stream.Serialize(egg.Born);
		stream.Serialize(egg.Left);
		stream.Serialize(egg.NextBite);
		stream.Serialize(egg.Eaten);
		stream.Serialize(egg.Strength);
		stream.Serialize(egg.Alarm);
		stream.Serialize(egg.Hatch);
	}
	Fuel_Left().Serialize(stream, [](SaveStreamClass & s, FuelData & data) {
		s.Serialize(data.Left);
	});
	Train_Stands().Serialize(stream, [](SaveStreamClass & s, TrainStandData & data) {
		s.Serialize(data.X);
		s.Serialize(data.Y);
		s.Serialize(data.Since);
	});
}


// Empties every table of the monsters, so a new game or a load starts without the last game's crates, scars
// and other state.
void Veinhole_Clear_Scenario(void)
{
	Entwined().Clear();
	Monsters().Clear();
	Fuel_Left().Clear();
	Train_Stands().Clear();
	Eggs().clear();
	Under().clear();
	Red_Progress().clear();
	Red_Timers().clear();
	Charred().clear();
	Severed().clear();
	Pending_Cuts().clear();
	Scars().clear();
	Crushed().clear();
	SonicScars().clear();
	Pulled().clear();
	Pits().clear();
	Crates().clear();
	Crate_Drops().clear();
	Crate_Drop_Frames().clear();
	Super_Bullets().clear();
	LandCounted = -1;
	Store_Warned() = -100000;
	TestHold = false;
}


void Veinhole_Post_Load(void)
{
	Entwined().Reindex();
	Monsters().Reindex();
	Fuel_Left().Reindex();
	Train_Stands().Reindex();
	for (VeinholeLevelRules & level : General.Levels) {
		TerrainType const type = level.TypeName.empty() ? TERRAIN_NONE : TerrainTypeClass::From_Name(level.TypeName.c_str());
		level.Type = type != TERRAIN_NONE ? TerrainTypes[type] : nullptr;
	}
}


// Crystals over veins of the last level turn red one by one: each first dulls (green to olive, blue to violet),
// then darkens to blood red and at last glows the red of the new Tiberium.
void Veinhole_Tint_Turning(CellClass const & cell, Rect const & cliprect)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (Red_Progress().empty() || TacticalMap == nullptr || LogicalSurface == nullptr || LogicalSurface->Bytes_Per_Pixel() != 2) {
		return;
	}
	auto const found = Red_Progress().find(Pack_Cell(cell.CellID));
	if (found == Red_Progress().end()) {
		return;
	}
	auto const under = Under().find(found->first);
	int const limit = Red_Frames(under != Under().end() ? Under_Owner(under->second) : nullptr);
	double const progress = std::clamp(double(found->second) / limit, 0.0, 1.0);
	Point2D center;
	if (!TacticalMap->Coord_To_Pixel(Coord(cell.CellID, Map.Get_Height_GL(Coord(cell.CellID, 0))), center)) {
		return;
	}
	center += TacticalRect.Top_Left();
	Rect const area = Intersect(Intersect(Rect(center.X - 26, center.Y - 34, 52, 48), cliprect), LogicalSurface->Get_Rect());
	if (!area.Is_Valid()) {
		return;
	}
	unsigned char * bits = (unsigned char *)LogicalSurface->Lock(Point2D(0, 0));
	if (bits == nullptr) {
		return;
	}
	int const stride = LogicalSurface->Stride();
	for (int y = area.Y; y < area.Y + area.Height; y++) {
		unsigned short * row = (unsigned short *)(bits + y * stride);
		for (int x = area.X; x < area.X + area.Width; x++) {
			// Only the crystals standing on this cell: the column of the diamond, up to their height.
			int const dx = x - center.X;
			int const dy = y - center.Y;
			if (abs(dx) / 24.0 + std::max(0, dy) / 12.0 > 1.0 || dy < -34 + abs(dx) / 2) {
				continue;
			}
			RGBClass const rgb = DSurface::Deconstruct_Hicolor_Pixel(row[x]);
			int const r = rgb.Get_Red();
			int const g = rgb.Get_Green();
			int const b = rgb.Get_Blue();
			bool const green = g > r + 18 && g > b + 8;
			bool const blue = b > r + 18 && b + 10 > g;
			if (!green && !blue) {
				continue;
			}
			// Each crystal, a small block of map pixels, has its own moment to turn.
			int const mx = cell.CellID.X * 24 - cell.CellID.Y * 24 + dx;
			int const my = cell.CellID.X * 12 + cell.CellID.Y * 12 + dy;
			double const start = Hash_Fraction(41, mx / 6, my / 5, 0) * 0.65;
			double const stage = std::clamp((progress - start) / 0.35, 0.0, 1.0);
			if (stage <= 0) {
				continue;
			}
			int const lit = std::max({r, g, b});
			int nr, ng, nb;
			if (stage < 0.34) {
				double const t = stage / 0.34;
				int const dr = blue ? int(lit * 0.62 + 18) : int(lit * 0.58 + 10);
				int const dg = blue ? int(lit * 0.36) : int(lit * 0.66 + 6);
				int const db = blue ? int(lit * 0.78 + 12) : int(lit * 0.26);
				nr = int(r + (dr - r) * t);
				ng = int(g + (dg - g) * t);
				nb = int(b + (db - b) * t);
			} else if (stage < 0.7) {
				nr = int(lit * 0.72 + 14);
				ng = int(lit * 0.2);
				nb = int(lit * 0.18);
			} else {
				nr = std::min(255, int(lit * 1.05 + 30));
				ng = int(lit * 0.3);
				nb = int(lit * 0.24);
			}
			row[x] = (unsigned short)DSurface::Build_Hicolor_Pixel(nr, ng, nb);
		}
	}
	LogicalSurface->Unlock();
}


/// <summary>
/// Returns whether the unit fires a sonic wave and the cell holds veins, thin or solid, that the wave would cut.
/// </summary>
// Scales damage by a percent; the fraction left over counts as one more point by chance, so small hits keep the bonus.
static int Scale_Damage(int damage, int percent)
{
	int const total = damage * percent;
	int scaled = total / 100;
	if (total % 100 > 0 && Random_Pick(0, 99) < total % 100) {
		scaled++;
	}
	return(std::max(1, scaled));
}


static bool Fires_Sonic(TechnoClass const * techno, WarheadTypeClass const * warhead)
{
	if (techno == nullptr || warhead == nullptr) {
		return(false);
	}
	for (int index = 0; index < 2; index++) {
		WeaponTypeClass const * weapon = techno->Get_Class_Weapon_Data(index)->Weapon;
		if (weapon != nullptr && weapon->IsSonic && weapon->WarheadPtr == warhead) {
			return(true);
		}
	}
	return(false);
}


static bool Is_Made_Of_Tiberium(ObjectClass const * object)
{
	switch (object->Fetch_RTTI()) {
		case RTTI_VEINHOLEMONSTER:
			return(true);
		case RTTI_TERRAIN:
			return(((TerrainClass const *)object)->Class->IsTiberiumSpawn);
		case RTTI_INFANTRY:
		case RTTI_UNIT:
		case RTTI_AIRCRAFT:
			return(Is_Tiberium_Unit((TechnoClass const *)object));
		default:
			return(false);
	}
}


// Never freed: objects deleted while the program exits still remove themselves from it.
static std::unordered_set<void const *> & Super_Bullets(void)
{
	static auto * const bullets = new std::unordered_set<void const *>;
	return(*bullets);
}


static bool SuperBlast = false;


void Veinhole_Mark_Super_Bullet(BulletClass const * bullet)
{
	if (!Veinhole_Extension()) {
		return;
	}
	if (bullet != nullptr) {
		Super_Bullets().insert(bullet);
	}
}


void Veinhole_Begin_Blast(BulletClass const * bullet)
{
	if (!Veinhole_Extension()) {
		return;
	}
	SuperBlast = Super_Bullets().erase(bullet) > 0;
}


void Veinhole_End_Blast(void)
{
	if (!Veinhole_Extension()) {
		return;
	}
	SuperBlast = false;
}


static bool Is_Super_Weapon_Hit(WarheadTypeClass const * warhead, TechnoClass const * source)
{
	if (SuperBlast) {
		return(true);
	}
	if (source != nullptr && source->TClass != nullptr && source->TClass->IsHunterSeeker) {
		return(true);
	}
	if (warhead == nullptr) {
		return(false);
	}
	if (warhead == Rule->IonCannonWarhead) {
		return(true);
	}
	// The blast of a hunter seeker that blows up beside a monster has no source.
	for (TechnoTypeClass const * hunter : {(TechnoTypeClass const *)Rule->GDIHunterSeeker, (TechnoTypeClass const *)Rule->NodHunterSeeker}) {
		WeaponDataStruct const * slot = hunter != nullptr ? hunter->Get_Weapon(0) : nullptr;
		if (slot != nullptr && slot->Weapon != nullptr && slot->Weapon->WarheadPtr == warhead) {
			return(true);
		}
	}
	// The missiles of the cluster and chemical super weapons share their warheads (HE, Gas) with ordinary weapons;
	// they are known by the mark on the missile instead.
	for (auto const & name : General.SuperWarheads) {
		if (stricmp(name.c_str(), warhead->Name()) == 0) {
			return(true);
		}
	}
	return(false);
}


VeinholeMonsterClass * Veinhole_Super_Weapon_Target(Cell const & cell, WarheadTypeClass const * warhead, TechnoClass const * source)
{
	if (!Veinhole_Extension()) {
		return(nullptr);
	}
	if (!General.SuperWeaponKills || !Is_Super_Weapon_Hit(warhead, source)) {
		return(nullptr);
	}
	for (int i = 0; i < VeinholeMonsterClass::VeinholeMonsters.Count(); i++) {
		VeinholeMonsterClass * monster = VeinholeMonsterClass::VeinholeMonsters[i];
		if (!monster->IsDead && abs(monster->CellID.X - cell.X) <= 1 && abs(monster->CellID.Y - cell.Y) <= 1) {
			return(monster);
		}
	}
	return(nullptr);
}


int Veinhole_Damage_Bonus(ObjectClass const * target, int damage, WarheadTypeClass const * warhead, TechnoClass const * source)
{
	if (!Veinhole_Extension()) {
		return(damage);
	}
	if (target == nullptr || damage < 0) {
		return(damage);
	}
	// One super weapon strike kills a monster of any level, even at the edge of the blast.
	if (General.SuperWeaponKills && target->Fetch_RTTI() == RTTI_VEINHOLEMONSTER && Is_Super_Weapon_Hit(warhead, source)) {
		return(std::max(1, target->Strength));
	}
	if (damage == 0) {
		return(damage);
	}
	if (Fires_Sonic(source, warhead) && Is_Made_Of_Tiberium(target)) {
		damage = Scale_Damage(damage, General.SonicTiberiumDamage);
	}
	if (target->Fetch_RTTI() == RTTI_VEINHOLEMONSTER) {
		VeinholeMonsterClass const * monster = (VeinholeMonsterClass const *)target;
		// Mouth frames 8 to 11 show the throat; there the monster is soft.
		if (!Is_Closed(monster) && monster->ShapeFrame >= 7) {
			damage = Scale_Damage(damage, General.OpenMouthDamage);
		}
		if (warhead != nullptr && warhead == Rule->IonStormWarhead && General.StormBoltShare > 0) {
			damage = std::min(damage, std::max(1, Veinhole_Type(monster)->MaxStrength * General.StormBoltShare / 100));
		}
	}
	return(damage);
}


bool Veinhole_Can_Cut_Veins(TechnoClass const * techno, Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	if (techno == NULL || techno->Get_Class_Weapon_Data(0)->Weapon == NULL || !techno->Get_Class_Weapon_Data(0)->Weapon->IsSonic) {
		return(false);
	}
	return(Map[cell].Overlay == OVERLAY_VEINS || (Veinhole_Is_Vein_Track(Map[cell]) && Under().count(Pack_Cell(cell)) != 0));
}


/// <summary>
/// Returns whether a selected unit would cut the veins in the cell, which shows the cut-veins cursor in place of the attack cursor.
/// </summary>
bool Veinhole_Cut_Cursor(Cell const & cell)
{
	if (!Veinhole_Extension()) {
		return(false);
	}
	for (int index = 0; index < CurrentObject.Count(); index++) {
		ObjectClass const * object = CurrentObject[index];
		if (object != NULL && object->Is_Techno() && Veinhole_Can_Cut_Veins((TechnoClass const *)object, cell)) {
			return(true);
		}
	}
	return(false);
}
