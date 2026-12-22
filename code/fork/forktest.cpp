/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/hover_idle.h"
#include "fork/forktest.h"

#include "_map.h"
#include "_rules.h"
#include "aircraft.h"
#include "airctype.h"
#include "building.h"
#include "builtype.h"
#include "ccfile.h"
#include "ccini.h"
#include "cell.h"
#include "combat.h"
#include "dbgprint.h"
#include "fork/cursors.h"
#include "fork/footprint.h"
#include "fork/immobile.h"
#include "fork/prisoners.h"
#include "fork/trailer.h"
#include "fork/undeploy_click.h"
#include "fork/orbital_drop.h"
#include "fork/veinhole_ext.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "ion.h"
#include "ionblast.h"
#include "queue.h"
#include "rules.h"
#include "saveload.h"
#include "session.h"
#include "scenario.h"
#include "super.h"
#include "suprtype.h"
#include "unit.h"
#include "unittype.h"
#include "vein.h"
#include "warhead.h"
#include "weapon.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>


namespace
{
	struct TestOrder
	{
		int Frame = 0;
		std::vector<std::string> Words;
	};

	std::string LoadedFor;
	std::vector<TestOrder> Orders;
	int LogInterval = 0;
	// "log=frame,log,interval,all" also lists vehicles that neither tow nor are towed.
	bool LogAllUnits = false;


	std::vector<std::string> Split(char const * text)
	{
		std::vector<std::string> words;
		std::string word;
		for (char const * p = text; ; p++) {
			if (*p == ',' || *p == '\0') {
				size_t const first = word.find_first_not_of(' ');
				size_t const last = word.find_last_not_of(' ');
				words.push_back(first == std::string::npos ? std::string() : word.substr(first, last - first + 1));
				word.clear();
				if (*p == '\0') break;
			} else {
				word += *p;
			}
		}
		return(words);
	}


	void Load_Orders(void)
	{
		LoadedFor = Scen->ScenarioName;
		Orders.clear();
		LogInterval = 0;
		LogAllUnits = false;

		CCFileClass file(Scen->ScenarioName);
		CCINIClass ini;
		if (!file.Is_Available() || !ini.Load(file, false)) {
			return;
		}
		int const count = ini.Entry_Count("ForkTest");
		for (int index = 0; index < count; index++) {
			char value[256];
			ini.Get_String("ForkTest", ini.Get_Entry("ForkTest", index), "", value, sizeof(value));
			std::vector<std::string> words = Split(value);
			if (words.size() < 2) continue;
			TestOrder order;
			order.Frame = std::atoi(words[0].c_str());
			words.erase(words.begin());
			order.Words = words;
			Orders.push_back(order);
		}
		DebugString("FTEST loaded %d orders from %s\n", (int)Orders.size(), Scen->ScenarioName);
	}


	// Finds TYPE:n among vehicles, aircraft and buildings.
	TechnoClass * Find(std::string const & ref)
	{
		size_t const colon = ref.find(':');
		std::string const type = ref.substr(0, colon);
		int wanted = colon == std::string::npos ? 0 : std::atoi(ref.c_str() + colon + 1);
		for (int i = 0; i < Units.Count(); i++) {
			if (stricmp(Units[i]->Class->IniName, type.c_str()) == 0 && wanted-- == 0) return(Units[i]);
		}
		for (int i = 0; i < Aircraft.Count(); i++) {
			if (stricmp(Aircraft[i]->Class->IniName, type.c_str()) == 0 && wanted-- == 0) return(Aircraft[i]);
		}
		for (int i = 0; i < Infantry.Count(); i++) {
			if (stricmp(Infantry[i]->Class->IniName, type.c_str()) == 0 && wanted-- == 0) return(Infantry[i]);
		}
		for (int i = 0; i < Buildings.Count(); i++) {
			if (stricmp(Buildings[i]->Class->IniName, type.c_str()) == 0 && wanted-- == 0) return(Buildings[i]);
		}
		return(NULL);
	}


	std::string Name_Of(UnitClass const * unit)
	{
		if (unit == NULL) return("-");
		int number = 0;
		for (int i = 0; i < Units.Count() && Units[i] != unit; i++) {
			if (Units[i]->Class == unit->Class) number++;
		}
		char text[64];
		std::snprintf(text, sizeof(text), "%s:%d", (char const *)unit->Class->IniName, number);
		return(text);
	}


	UnitClass * Puller_Of(UnitClass const * unit)
	{
		for (int i = 0; i < Units.Count(); i++) {
			if (Units[i]->FollowingMe == unit) return(Units[i]);
		}
		return(NULL);
	}


	void Log_State(int frame)
	{
		if (PlayerPtr != NULL) {
			DebugString("FTEST f=%d credits %s=%d\n", frame, (char const *)PlayerPtr->Class->IniName, PlayerPtr->Credits);
		}
		for (int i = 0; LogAllUnits && i < Aircraft.Count(); i++) {
			AircraftClass const * aircraft = Aircraft[i];
			DebugString("FTEST f=%d air %s pos=%d,%d,%d height=%d limbo=%d cargo=%d str=%d rocking=%d\n", frame, (char const *)aircraft->Class->IniName,
				aircraft->PositionCoord.X, aircraft->PositionCoord.Y, aircraft->PositionCoord.Z, aircraft->HeightAGL, aircraft->IsInLimbo,
				(int)aircraft->Cargo.Is_Something_Attached(), aircraft->Strength, (int)aircraft->IsRocking);
		}
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass * unit = Units[i];
			if (!Is_Trailer(unit) && Hitch_Couplings(unit->Class) == 0 && !Is_Crippled(unit) && !LogAllUnits) continue;
			UnitClass const * puller = Puller_Of(unit);
			int reach = -1;
			int bend = 0;
			if (puller != NULL && !unit->IsInLimbo) {
				Coord const hitch = puller->Hitch_Coord();
				Coord const delta(hitch.X - unit->PositionCoord.X, hitch.Y - unit->PositionCoord.Y, 0);
				reach = delta.Length();
				bend = (signed char)(unit->PrimaryFacing.Current().As_Dir256() - puller->PrimaryFacing.Current().As_Dir256());
			}
			DebugString("FTEST f=%d %s house=%s pos=%d,%d,%d face=%d limbo=%d following=%d puller=%s pulls=%s hitchtarget=%s mission=%d str=%d reach=%d bend=%d status=%d moving=%d navcom=%d prisoners=%d\n",
				frame, Name_Of(unit).c_str(), (char const *)unit->House->Class->IniName,
				unit->PositionCoord.X, unit->PositionCoord.Y, unit->PositionCoord.Z, (int)unit->PrimaryFacing.Current().As_Dir256(),
				unit->IsInLimbo, unit->IsFollowing, Name_Of(puller).c_str(), Name_Of(unit->FollowingMe).c_str(),
				Name_Of(Hitch_Target(unit)).c_str(), (int)unit->Mission, unit->Strength, reach, bend, unit->Status, (int)unit->Locomotion->Is_Moving(), (int)(unit->NavCom != NULL), Prisoners_Held(unit));
			DebugString("FTEST f=%d %s vspeed=%d\n", frame, Name_Of(unit).c_str(), Veinhole_Speed_Percent(unit));
		}
		for (int i = 0; i < VeinholeMonsterClass::VeinholeMonsters.Count(); i++) {
			VeinholeMonsterClass const * monster = VeinholeMonsterClass::VeinholeMonsters[i];
			ObjectTypeClass const * type = Veinhole_Type(monster);
			DebugString("FTEST f=%d veinhole %d,%d level=%d type=%s str=%d/%d armor=%d veins=%d queued=%d state=%d dead=%d grabs=%d\n", frame,
				monster->CellID.X, monster->CellID.Y, Veinhole_Level(monster), (char const *)type->IniName, monster->Strength, type->MaxStrength,
				(int)type->Armor, monster->VeinCount, monster->GrowthCount, monster->CurrentState, (int)monster->IsDead, Veinhole_Grab_Count(monster));
		}
		for (int i = 0; LogAllUnits && i < Buildings.Count(); i++) {
			BuildingClass const * building = Buildings[i];
			DebugString("FTEST f=%d building %s house=%s mission=%d str=%d bstate=%d stage=%d rate=%d status=%d ready=%d\n", frame, (char const *)building->Class->IniName,
				(char const *)building->House->Class->IniName, (int)building->Mission, building->Strength, (int)building->BState,
				building->Fetch_Stage(), building->Fetch_Rate(), building->Status, (int)building->IsReadyToCommence);
		}
		for (int i = 0; i < Infantry.Count(); i++) {
			InfantryClass const * soldier = Infantry[i];
			int number = 0;
			for (int j = 0; j < i; j++) {
				if (Infantry[j]->Class == soldier->Class) number++;
			}
			DebugString("FTEST f=%d %s:%d house=%s pos=%d,%d,%d height=%d limbo=%d mission=%d str=%d vspeed=%d\n", frame, (char const *)soldier->Class->IniName, number,
				(char const *)soldier->House->Class->IniName, soldier->PositionCoord.X, soldier->PositionCoord.Y, soldier->PositionCoord.Z,
				soldier->HeightAGL, soldier->IsInLimbo, (int)soldier->Mission, soldier->Strength, Veinhole_Speed_Percent(soldier));
		}
	}


	void Run_Order(int frame, std::vector<std::string> const & w)
	{
		std::string const & what = w[0];
		auto arg = [&](size_t i) -> std::string { return(i < w.size() ? w[i] : std::string()); };
		bool ok = true;

		if (what == "log") {
			LogInterval = std::atoi(arg(1).c_str());
			LogAllUnits = arg(2) == "all";
		} else if (what == "save") {
			ok = Save_Game(arg(1).c_str(), "fork test");
		} else if (what == "load") {
			ok = Load_Game(arg(1).c_str());
		} else if (what == "quit") {
			ok = Queue_Exit();
		} else if (what == "complete") {
			BuildingClass * yard = dynamic_cast<BuildingClass *>(Find(arg(1)));
			ok = yard != NULL && yard->Class->IsConstructionYard;
			if (ok) {
				yard->End_Anim(BANIM_PRE_PRODUCTION);
				yard->Begin_Anim(BANIM_PRODUCTION, yard->HealthRatio <= Rule->ConditionYellow);
			}
		} else if (what == "build") {
			BuildingClass * yard = dynamic_cast<BuildingClass *>(Find(arg(1)));
			StructType const kind = BuildingTypeClass::From_Name(arg(2).c_str());
			ok = yard != NULL && kind != STRUCT_NONE;
			if (ok) {
				TechnoClass * made = (TechnoClass *)BuildingTypes[kind]->Create_One_Of(yard->House);
				ok = made != NULL;
				if (ok) {
					yard->Transmit_Message(RADIO_HELLO, made);
					ok = made->Unlimbo(Cell(std::atoi(arg(3).c_str()), std::atoi(arg(4).c_str())));
					if (ok) {
						if (made->CurrentMission == MISSION_NONE && made->MissionQueue == MISSION_CONSTRUCTION) {
							made->Commence();
						}
						made->Transmit_Message(RADIO_COMPLETE, yard);
					} else {
						delete made;
					}
				}
			}
		} else if (what == "redeploy") {
			// A capture runs as a campaign game, where a construction yard cannot pack up.
			Session.Type = GAME_SKIRMISH;
			Session.Options.MCVRedeploy = true;
		} else if (what == "exit") {
			BuildingClass * factory = dynamic_cast<BuildingClass *>(Find(arg(1)));
			InfantryType const soldier = InfantryTypeClass::From_Name(arg(2).c_str());
			TechnoTypeClass const * type = soldier != INFANTRY_NONE ? (TechnoTypeClass const *)InfantryTypes[soldier] : UnitTypeClass::Find_Or_Make(arg(2).c_str());
			ok = factory != NULL && type != NULL;
			if (ok) {
				TechnoClass * made = (TechnoClass *)type->Create_One_Of(factory->House);
				ok = made != NULL && factory->Exit_Object(made) != 0;
			}
		} else if (what == "veinkill") {
			// Destroys the veinhole monster centered at cell X,Y.
			ok = false;
			Cell const cell((short)std::atoi(arg(1).c_str()), (short)std::atoi(arg(2).c_str()));
			for (int i = 0; i < VeinholeMonsterClass::VeinholeMonsters.Count(); i++) {
				VeinholeMonsterClass * monster = VeinholeMonsterClass::VeinholeMonsters[i];
				if (monster->CellID == cell && !monster->IsDead) {
					int damage = monster->Strength + 1;
					ok = monster->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true) == RESULT_DESTROYED;
				}
			}
		} else if (what == "veincells") {
			// Logs the 7x7 cells round X,Y: overlay, its data, the ramp and the land type, one row of the map a line.
			Cell const center((short)std::atoi(arg(1).c_str()), (short)std::atoi(arg(2).c_str()));
			for (int y = -3; y <= 3; y++) {
				std::string row;
				for (int x = -3; x <= 3; x++) {
					CellClass const & cellptr = Map[Cell(short(center.X + x), short(center.Y + y))];
					char item[32];
					std::snprintf(item, sizeof(item), " %d:%d/r%d/l%d", (int)cellptr.Overlay, (int)cellptr.OverlayData, (int)cellptr.Ramp, (int)cellptr.Land_Type());
					row += item;
				}
				DebugString("FTEST f=%d veincells %d,%d y%+d:%s\n", frame, center.X, center.Y, y, row.c_str());
			}
		} else if (what == "overlay") {
			// Gives cell X,Y the overlay with a number and its frame; -1 takes the overlay off.
			CellClass & cell = Map[Cell((short)std::atoi(arg(1).c_str()), (short)std::atoi(arg(2).c_str()))];
			cell.Overlay = (OverlayType)std::atoi(arg(3).c_str());
			cell.OverlayData = (unsigned char)std::atoi(arg(4).c_str());
			cell.Recalc_Attributes();
			ok = true;
		} else if (what == "firestorm") {
			// Switches the firestorm defense of the player's house on or off without a generator.
			ok = PlayerPtr != NULL;
			if (ok) {
				PlayerPtr->FirestormDefenseActivated = arg(1) != "off";
			}
		} else if (what == "veincut") {
			// Cuts the veins on every cell of the box from X1,Y1 to X2,Y2.
			int const x1 = std::atoi(arg(1).c_str());
			int const y1 = std::atoi(arg(2).c_str());
			int const x2 = std::atoi(arg(3).c_str());
			int const y2 = std::atoi(arg(4).c_str());
			for (int y = std::min(y1, y2); y <= std::max(y1, y2); y++) {
				for (int x = std::min(x1, x2); x <= std::max(x1, x2); x++) {
					Veinhole_Cut_Veins(Cell((short)x, (short)y));
				}
			}
			ok = true;
		} else if (what == "veinemp") {
			// Hits the veinhole monster centered at cell X,Y with an electromagnetic pulse.
			Cell const cell((short)std::atoi(arg(1).c_str()), (short)std::atoi(arg(2).c_str()));
			VeinholeMonsterClass * monster = VeinholeMonsterClass::Get_Monster_At(cell);
			ok = monster != NULL;
			if (ok) {
				Veinhole_EMP(monster, TICKS_PER_SECOND * 30);
			}
		} else if (what == "attackcell") {
			// Orders the unit to fire at the ground of cell X,Y.
			TechnoClass * shooter = Find(arg(1));
			ok = shooter != NULL;
			if (ok) {
				shooter->Assign_Mission(MISSION_ATTACK);
				shooter->Assign_Target(&Map[Cell((short)std::atoi(arg(2).c_str()), (short)std::atoi(arg(3).c_str()))]);
			}
		} else if (what == "entwineall") {
			// Sets every building's entwining to the percent given, to show the look without waiting for the veins.
			Veinhole_Test_Entwine(std::atoi(arg(1).c_str()));
		} else if (what == "veinreport") {
			Veinhole_Test_Report();
		} else if (what == "probeall") {
			// Logs every building: veins under its foundation, entwining, and what the veins stopped it doing.
			for (int i = 0; i < Buildings.Count(); i++) {
				BuildingClass * building = Buildings[i];
				Cell const cell = building->Get_Cell();
				DebugString("FTEST f=%d bprobe %s %s %d,%d cover=%d entwine=%d disabled=%d sell=%d repair=%d powered=%d str=%d\n", frame,
					(char const *)building->Class->IniName, (char const *)building->House->Class->IniName, cell.X, cell.Y,
					Veinhole_Test_Cover(building), Veinhole_Entwine_Percent(building), (int)Veinhole_Building_Disabled(building),
					(int)building->Can_Demolish(), (int)building->Can_Repair(), (int)building->Is_Powered_On(), building->Strength);
			}
		} else if (what == "veinfeed") {
			// Adds food to the monster at cell X,Y and sets its strength to a percent, unless that is -1.
			ok = Veinhole_Test_Feed(Cell((short)std::atoi(arg(1).c_str()), (short)std::atoi(arg(2).c_str())), std::atoi(arg(3).c_str()),
				arg(4).empty() ? -1 : std::atoi(arg(4).c_str()));
		} else if (what == "veinfill") {
			int const placed = Veinhole_Test_Fill(Cell(short(std::atoi(arg(1).c_str())), short(std::atoi(arg(2).c_str()))), std::atoi(arg(3).c_str()));
			DebugString("FTEST f=%d veinfill placed %d\n", frame, placed);
		} else if (what == "perf") {
			// Logs the mean time of a frame since the previous perf order.
			static auto last = std::chrono::steady_clock::now();
			static int lastframe = 0;
			auto const now = std::chrono::steady_clock::now();
			double const ms = std::chrono::duration<double, std::milli>(now - last).count();
			DebugString("FTEST f=%d perf %s %.2f ms per frame over %d frames\n", frame, arg(1).c_str(), frame > lastframe ? ms / (frame - lastframe) : 0.0, frame - lastframe);
			last = now;
			lastframe = frame;
		} else if (what == "store") {
			// Puts N bails of the first Tiberium into the store of building X, as a harvester would.
			BuildingClass * building = dynamic_cast<BuildingClass *>(Find(arg(1)));
			ok = building != NULL;
			if (ok) {
				// Increase_Amount gives the new amount in the slot, so the bails added are taken from the argument.
				int const amount = std::atoi(arg(2).c_str());
				building->Storage.Increase_Amount(amount, 0);
				building->House->Tiberium.Increase_Amount(amount, 0);
				DebugString("FTEST f=%d store %s +%d total=%d house=%d\n", frame, arg(1).c_str(), amount,
					building->Storage.Get_Total_Amount(), building->House->Tiberium.Get_Total_Amount());
			}
		} else if (what == "hovercell") {
			// Logs the action and cursor the unit would get over cell X,Y; "click" as the fifth argument also gives the order.
			TechnoClass * unit = Find(arg(1));
			ok = unit != NULL;
			if (ok) {
				Cell const cell((short)std::atoi(arg(2).c_str()), (short)std::atoi(arg(3).c_str()));
				unit->Select();
				ActionType const action = unit->What_Action(cell, false, true);
				int const mouse = action == ACTION_ATTACK && Veinhole_Cut_Cursor(cell) ? (int)MOUSE_CUT_VEINS : -1;
				if (arg(4) == "click") {
					ok = unit->Active_Click_With(action, cell, false);
				}
				unit->Unselect();
				DebugString("FTEST f=%d hovercell %s on %d,%d = action %d mouse %d\n", frame, arg(1).c_str(), cell.X, cell.Y, (int)action, mouse);
			}
		} else if (what == "ion") {
		IonStormClass::Ion_Storm_Begin(TICKS_PER_SECOND * std::atoi(arg(1).c_str()), TICKS_PER_SECOND * std::atoi(arg(2).c_str()));
	} else if (what == "blast") {
		Cell const cell((short)std::atoi(arg(2).c_str()), (short)std::atoi(arg(3).c_str()));
		Coord const coord = cell.As_Coord(Map.Get_Height_GL(cell.As_Coord()));
		if (arg(1) == "IonCannon") {
			new IonBlastClass(coord);
			ok = true;
		} else {
			WeaponType const index = WeaponTypeClass::From_Name(arg(1).c_str());
			ok = index != WEAPON_NONE;
			if (ok) {
				Explosion_Damage(coord, Weapons[index]->Attack, nullptr, Weapons[index]->WarheadPtr);
			}
		}
		DebugString("FTEST f=%d blast %s %d,%d\n", frame, arg(1).c_str(), cell.X, cell.Y);
	} else if (what == "bolt") {
		Cell const cell((short)std::atoi(arg(1).c_str()), (short)std::atoi(arg(2).c_str()));
		IonStormClass::Lightning_Bolt(cell);
		DebugString("FTEST f=%d bolt %d,%d\n", frame, cell.X, cell.Y);
	} else if (what == "super") {
			SuperClass * found = NULL;
			for (int i = 0; PlayerPtr != NULL && i < PlayerPtr->SuperWeapon.Count(); i++) {
				if (strcmpi(PlayerPtr->SuperWeapon[i]->Class->IniName, arg(1).c_str()) == 0) {
					found = PlayerPtr->SuperWeapon[i];
				}
			}
			ok = found != NULL;
			if (ok) {
				// A test fires at once, without waiting for the weapon to charge.
				found->Forced_Charge(false);
				found->Place(Cell(std::atoi(arg(2).c_str()), std::atoi(arg(3).c_str())), false);
			}
		} else if (what == "aim") {
			SuperClass * found = NULL;
			for (int i = 0; PlayerPtr != NULL && i < PlayerPtr->SuperWeapon.Count(); i++) {
				if (strcmpi(PlayerPtr->SuperWeapon[i]->Class->IniName, arg(1).c_str()) == 0) {
					found = PlayerPtr->SuperWeapon[i];
				}
			}
			ok = found != NULL;
			if (ok) {
				Cell const cell(std::atoi(arg(2).c_str()), std::atoi(arg(3).c_str()));
				Map.IsTargettingMode = (SuperWeaponType)found->Class->HeapID;
				Orbital_Drop_Test_Aim(cell);
				DebugString("FTEST f=%d aim %s %d %d = action %d\n", frame, arg(1).c_str(), cell.X, cell.Y, (int)found->Class->What_Action(cell, NULL));
			}
		} else {
			TechnoClass * first = Find(arg(1));
			UnitClass * unit = dynamic_cast<UnitClass *>(first);
			ok = first != NULL;
			if (ok && what == "move") {
				first->Assign_Mission(MISSION_MOVE);
				first->Assign_Destination(&Map[Cell(std::atoi(arg(2).c_str()), std::atoi(arg(3).c_str()))]);
			} else if (ok && what == "attack") {
				TechnoClass * target = Find(arg(2));
				ok = target != NULL;
				if (ok) {
					first->Assign_Mission(MISSION_ATTACK);
					first->Assign_Target(target);
				}
			} else if (ok && what == "mission") {
				MissionType const mission = MissionClass::Mission_From_Name(arg(2).c_str());
				ok = mission != MISSION_NONE;
				if (ok) {
					first->Assign_Mission(mission);
				}
			} else if (ok && what == "stop") {
				// The same steps as the player's stop order (EventClass::Execute_IDLE) for a unit on level ground.
				first->Assign_Destination(NULL);
				first->Assign_Target(NULL);
				first->Assign_Mission(MISSION_GUARD);
				first->Commence();
			} else if (ok && what == "hitch") {
				UnitClass * trailer = dynamic_cast<UnitClass *>(Find(arg(2)));
				ok = unit != NULL && trailer != NULL;
				if (ok) {
					unit->Assign_Mission(MISSION_HITCH);
					unit->Assign_Destination(trailer);
				}
			} else if (ok && what == "deliver") {
				TechnoClass * target = Find(arg(2));
				ok = unit != NULL && target != NULL;
				if (ok) {
					first->Assign_Mission(MISSION_DELIVER);
					first->Assign_Destination(target);
				}
			} else if (ok && what == "deploy") {
				first->Assign_Mission(MISSION_UNLOAD);
			} else if (ok && what == "toggle") {
				ok = Hover_Idle_Toggle(first) || Orbital_Drop_Deploy(first);
			} else if (ok && what == "undeploy") {
				ok = Undeploy_Click_Execute(first);
			} else if (ok && what == "fill") {
				// Loads a harvester: amount, then the Tiberium slot.
				ok = unit != NULL;
				if (ok) {
					unit->Storage.Increase_Amount(std::atoi(arg(2).c_str()), std::atoi(arg(3).c_str()));
				}
			} else if (ok && what == "kill") {
				int damage = first->Strength * 4;
				first->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true);
			} else if (ok && what == "tote") {
				TechnoClass * cargo = Find(arg(2));
				ok = cargo != NULL;
				if (ok) {
					first->Assign_Mission(MISSION_MOVE);
					first->Assign_Destination(cargo);
				}
			} else if (ok && what == "select") {
				ok = first->Select();
			} else if (ok && what == "cells") {
				ok = unit != NULL;
				if (ok) {
					std::string held;
					Cell const center = unit->Get_Cell();
					for (int dy = -6; dy <= 6; dy++) {
						for (int dx = -6; dx <= 6; dx++) {
							Cell const cell((short)(center.X + dx), (short)(center.Y + dy));
							if (Map.In_Radar(cell) && Footprint_Holds_Cell(unit, &Map[cell])) {
								held += std::to_string(cell.X) + "," + std::to_string(cell.Y) + " ";
							}
						}
					}
					DebugString("FTEST f=%d cells %s at %d,%d facing %d: %s\n", frame, arg(1).c_str(), center.X, center.Y,
						(int)unit->PrimaryFacing.Current().As_Dir8(), held.c_str());
				}
			} else if (ok && what == "limpet") {
				first->LimpetType.Set(first->House);
			} else if (ok && what == "click") {
				ObjectClass * other = arg(2).empty() ? first : Find(arg(2));
				ok = other != NULL;
				if (ok) {
					first->Select();
					ActionType const action = first->What_Action(other);
					DebugString("FTEST f=%d click %s on %s = %d\n", frame, arg(1).c_str(), arg(2).c_str(), (int)action);
					ok = first->Active_Click_With(action, other, false);
					first->Unselect();
				}
			} else if (ok && what == "hover") {
				ObjectClass * other = Find(arg(2));
				ok = other != NULL;
				if (ok) {
					first->Select();
					ActionType const action = first->What_Action(other);
					int const mouse = action == ACTION_HITCH ? (int)Hitch_Mouse(other)
						: action == ACTION_NO_HITCH ? (int)No_Hitch_Mouse(other)
						: action == ACTION_TOTE ? (int)Tote_Mouse()
						: action == ACTION_SELF ? (int)Self_Click_Mouse(other)
						: action == ACTION_UNHITCH ? (int)Unhitch_Mouse(other)
						: action == ACTION_ENTER ? (int)Enter_Mouse(other)
						: action == ACTION_CAPTURE ? (int)Capture_Mouse(other)
						: action == ACTION_HARVEST ? (int)Harvest_Mouse() : -1;
					first->Unselect();
					DebugString("FTEST f=%d hover %s on %s = action %d mouse %d\n", frame, arg(1).c_str(), arg(2).c_str(), (int)action, mouse);
				}
			} else if (ok && what == "hovertiberium") {
				// Hovers over the cell with Tiberium nearest to the unit; a map without Tiberium gets one patch three cells east.
				Cell const from = first->Get_Cell();
				bool placed = false;
				Cell found(0, 0);
				int best = -1;
				for (int dy = -256; dy <= 256; dy++) {
					for (int dx = -256; dx <= 256; dx++) {
						Cell const cell(from.X + dx, from.Y + dy);
						int const distance = dx * dx + dy * dy;
						if (Map.In_Radar(cell) && Map[cell].Tiberium_Value() > 0 && (best < 0 || distance < best)) {
							best = distance;
							found = cell;
						}
					}
				}
				if (best < 0) {
					found = Cell(from.X + 3, from.Y);
					placed = Map[found].Place_Tiberium(TIBERIUM_FIRST, 1);
					best = placed ? 9 : -1;
				}
				ok = best >= 0;
				if (ok) {
					first->Select();
					ActionType const action = first->What_Action(found);
					int const mouse = action == ACTION_HARVEST ? (int)Harvest_Mouse() : -1;
					first->Unselect();
					DebugString("FTEST f=%d hovertiberium %s on %d,%d placed=%d = action %d mouse %d\n", frame, arg(1).c_str(), (int)found.X, (int)found.Y, (int)placed, (int)action, mouse);
				}
			} else if (ok && what == "turn") {
				FootClass * foot = dynamic_cast<FootClass *>(first);
				ok = foot != NULL && foot->Locomotion != NULL;
				if (ok) {
					foot->Locomotion->Do_Turn(DirType(Dir256(std::atoi(arg(2).c_str()))));
				}
			} else if (ok && what == "weapon") {
				WeaponTypeClass const * weapon = first->PrimaryWeapon;
				DebugString("FTEST f=%d weapon %s = %s bullet=%d warhead=%s webby=%d\n", frame, arg(1).c_str(), weapon != NULL ? (char const *)weapon->IniName : "-",
					(int)(weapon != NULL && weapon->Bullet != NULL), weapon != NULL && weapon->WarheadPtr != NULL ? (char const *)weapon->WarheadPtr->IniName : "-",
					(int)(weapon != NULL && weapon->WarheadPtr != NULL && weapon->WarheadPtr->IsWebby));
			} else if (ok && what == "probe") {
				// Logs whether veins switched building X off: what it may still do, and whether production of type Y waits.
				BuildingClass * building = dynamic_cast<BuildingClass *>(first);
				InfantryType const soldier = InfantryTypeClass::From_Name(arg(2).c_str());
				TechnoTypeClass const * type = soldier != INFANTRY_NONE ? (TechnoTypeClass const *)InfantryTypes[soldier] : UnitTypeClass::Find_Or_Make(arg(2).c_str());
				ok = building != NULL;
				if (ok) {
					DebugString("FTEST f=%d probe %s entwine=%d bypass=%d disabled=%d sell=%d repair=%d repairing=%d powered=%d stun=%d mission=%d held=%d\n", frame, arg(1).c_str(),
						Veinhole_Entwine_Percent(building), Veinhole_Bypass_Left(building), (int)Veinhole_Building_Disabled(building), (int)building->Can_Demolish(), (int)building->Can_Repair(),
						(int)building->IsRepairing, (int)building->Is_Powered_On(), building->StunDuration, (int)building->Mission,
						(int)Veinhole_Factory_Held(building->House, type));
				}
			} else if (ok && what == "sell") {
				BuildingClass * building = dynamic_cast<BuildingClass *>(first);
				FootClass * foot = dynamic_cast<FootClass *>(first);
				ok = building != NULL || foot != NULL;
				if (building != NULL) {
					building->Sell_Back();
				} else if (foot != NULL) {
					foot->Sell_Back();
				}
			} else if (ok && what == "repair") {
				BuildingClass * building = dynamic_cast<BuildingClass *>(first);
				ok = building != NULL;
				if (ok) {
					building->Repair(1);
				}
			} else if (ok && what == "action") {
				TechnoClass * other = Find(arg(2));
				ok = other != NULL;
				if (ok) {
					DebugString("FTEST f=%d action %s on %s = %d\n", frame, arg(1).c_str(), arg(2).c_str(), (int)first->What_Action(other));
				}
			} else if (ok) {
				ok = false;
			}
		}
		DebugString("FTEST f=%d order %s %s %s %s -> %s\n", frame, what.c_str(), arg(1).c_str(), arg(2).c_str(), arg(3).c_str(), ok ? "ok" : "FAILED");
	}
}


/// <summary>
/// Runs the [ForkTest] orders due at this frame and logs trailer state at the set interval.
/// Does nothing for a map without that section.
/// </summary>
void Fork_Test_Frame(int frame)
{
	// Test orders never run in a game with other players.
	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		return;
	}
	if (LoadedFor != Scen->ScenarioName) {
		Load_Orders();
	}
	for (TestOrder const & order : Orders) {
		if (order.Frame == frame) {
			Run_Order(frame, order.Words);
		}
	}
	if (LogInterval > 0 && frame % LogInterval == 0) {
		Log_State(frame);
	}
}
