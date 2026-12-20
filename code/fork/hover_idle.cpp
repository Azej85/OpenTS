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

#include "_map.h"
#include "_rules.h"
#include "aircraft.h"
#include "airctype.h"
#include "ccini.h"
#include "cell.h"
#include "detmath.h"
#include "event.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "globals.h"
#include "house.h"
#include "infantry.h"
#include "infatype.h"
#include "ion.h"
#include "savestream.h"
#include "techtype.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>


// Frames for the sway to build up once the aircraft stops, or to fade once it moves.
static constexpr int SWAY_FADE_FRAMES = 20;
// Sideways drift in pixels at full sway.
static constexpr double SWAY_DRIFT = 1.5;
// Frames between checks of a flying unit while an ion storm is coming.
static constexpr int STORM_CHECK_FRAMES = 8;


struct HoverTypeData
{
	bool Hover = false;
	// 1 starts new units in air mode, 0 on the ground, -1 picks air for aircraft and ground for infantry.
	int StartAirborne = -1;
	int Roll = 5;
	int Pitch = 2;
};


struct FlightState
{
	// Grounded holds the mode only once the unit has been switched; before that the type's start mode applies.
	bool Switched = false;
	bool Grounded = false;
	// Set while the unit is grounded by an ion storm, so it takes off again afterwards if it is in air mode.
	bool Storm = false;
};


// How far the sway of one aircraft has built up, 0 to SWAY_FADE_FRAMES; only drawing reads it, so it is not saved.
struct SwayState
{
	int Level = 0;
	int Frame = -1;
};


static bool StormLanding = false;


static SideTable<HoverTypeData> & Types(void)
{
	static SideTable<HoverTypeData> * table = new SideTable<HoverTypeData>;
	return(*table);
}


static SideTable<FlightState> & Flyers(void)
{
	static SideTable<FlightState> * table = new SideTable<FlightState>;
	return(*table);
}


static std::unordered_map<AbstractClass const *, SwayState> & Sways(void)
{
	static std::unordered_map<AbstractClass const *, SwayState> * table = new std::unordered_map<AbstractClass const *, SwayState>;
	return(*table);
}


static bool Is_Flyer(FootClass const * foot)
{
	if (foot == nullptr || foot->TClass == nullptr || foot->TClass->IsDropship || foot->TClass->IsHunterSeeker) {
		return(false);
	}
	if (foot->RTTI == RTTI_AIRCRAFT) {
		return(true);
	}
	return(foot->RTTI == RTTI_INFANTRY && ((InfantryClass const *)foot)->Class->IsJumpJet);
}


static HoverTypeData const * Hover_Data(FootClass const * foot)
{
	if (!Is_Flyer(foot)) {
		return(nullptr);
	}
	HoverTypeData const * data = Types().Find(foot->TClass);
	return(data != nullptr && data->Hover ? data : nullptr);
}


static FootClass const * As_Foot(TechnoClass const * techno)
{
	if (techno == nullptr || (techno->RTTI != RTTI_AIRCRAFT && techno->RTTI != RTTI_INFANTRY)) {
		return(nullptr);
	}
	return((FootClass const *)techno);
}


static bool Storm_Coming(void)
{
	return(StormLanding && (IonStormClass::Is_Ion_Storm_Active() || IonStormClass::Warning_Left() > 0));
}


static bool Is_Grounded_Mode(FootClass const * foot, HoverTypeData const * data)
{
	FlightState const * state = Flyers().Find(foot);
	if (state != nullptr && state->Switched) {
		return(state->Grounded);
	}
	if (data->StartAirborne >= 0) {
		return(data->StartAirborne == 0);
	}
	return(foot->RTTI != RTTI_AIRCRAFT);
}


static bool Is_Airborne(FootClass const * foot)
{
	return(foot->HeightAGL > 0 && foot->In_Air());
}


static Cell Landing_Cell(FootClass const * foot)
{
	Cell const here = foot->Get_Cell();
	SpeedType const speed = foot->RTTI == RTTI_INFANTRY ? SPEED_FOOT : SPEED_TRACK;
	Cell const cell = Map.Nearby_Location(here, speed);
	return(cell != CELL_NONE ? cell : here);
}


static void Send_To(FootClass * foot, Cell cell)
{
	foot->Assign_Target(nullptr);
	foot->Assign_Mission(MISSION_MOVE);
	foot->Assign_Destination(&Map[cell]);
	if (foot->Ready_To_Commence()) {
		foot->Commence();
	}
}


static void Land_Here(FootClass * foot)
{
	if (Is_Airborne(foot)) {
		Send_To(foot, Landing_Cell(foot));
	}
}


static void Take_Off_Here(FootClass * foot)
{
	if (Is_Airborne(foot) || foot->IsInLimbo) {
		return;
	}
	Send_To(foot, foot->Get_Cell());
	if (foot->RTTI == RTTI_INFANTRY && ((InfantryClass const *)foot)->Is_JumpJet()) {
		foot->Locomotion->Move_To(foot->Center_Coord());
	}
}


/// <summary>
/// Reads Ext.HoverIdle=, Ext.StartAirborne=, Ext.HoverSwayRoll= and Ext.HoverSwayPitch= for an aircraft or infantry
/// type. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Hover_Idle_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	HoverTypeData const * found = Types().Find(type);
	if (found == nullptr && !ini.Is_Present(name, FORK_INI_KEY("HoverIdle"))) {
		return;
	}
	HoverTypeData data = found != nullptr ? *found : HoverTypeData{};
	data.Hover = ini.Get_Bool(name, FORK_INI_KEY("HoverIdle"), data.Hover);
	if (ini.Is_Present(name, FORK_INI_KEY("StartAirborne"))) {
		data.StartAirborne = ini.Get_Bool(name, FORK_INI_KEY("StartAirborne"), false) ? 1 : 0;
	}
	data.Roll = std::clamp(ini.Get_Int(name, FORK_INI_KEY("HoverSwayRoll"), data.Roll), 0, 30);
	data.Pitch = std::clamp(ini.Get_Int(name, FORK_INI_KEY("HoverSwayPitch"), data.Pitch), 0, 30);
	Types().Fetch(type) = data;
}


/// <summary>
/// Reads Ext.IonStormLanding= from [General]. Reading the rules file starts from off, so a scenario's value does not
/// carry over to the next scenario.
/// </summary>
void Hover_Idle_Read_General(CCINIClass const & ini)
{
	if (&ini == RuleINI) {
		StormLanding = false;
	}
	StormLanding = ini.Get_Bool("General", FORK_INI_KEY("IonStormLanding"), StormLanding);
}


/// <summary>
/// Returns true when a unit in air mode that has reached its destination should stay in the air; returns false,
/// letting it land, while it is in ground mode, an ion storm is coming, or it docks, unloads or leaves the map.
/// </summary>
bool Hover_Idle_Stays_Airborne(FootClass const * foot)
{
	HoverTypeData const * data = Hover_Data(foot);
	if (data == nullptr || foot->Strength <= 0 || Storm_Coming() || Is_Grounded_Mode(foot, data)) {
		return(false);
	}
	switch (foot->Mission) {
		case MISSION_ENTER:
		case MISSION_UNLOAD:
		case MISSION_RETREAT:
		case MISSION_CAPTURE:
			return(false);
		default:
			return(true);
	}
}


/// <summary>
/// Puts an idle aircraft in air mode on guard where it is and returns true. Returns false, leaving the stock idle
/// logic to send it home or to a landing zone, when it is in ground mode, on the ground, a reinforcement, carrying
/// passengers, or out of ammo.
/// </summary>
bool Hover_Idle_Enter_Idle_Mode(AircraftClass * aircraft)
{
	if (!Hover_Idle_Stays_Airborne(aircraft) || !aircraft->In_Air() || aircraft->IsALoaner || aircraft->Team != nullptr) {
		return(false);
	}
	if (aircraft->Cargo.Is_Something_Attached() || (aircraft->Is_Weapon_Equipped() && aircraft->Ammo == 0)) {
		return(false);
	}
	MissionType const mission = (aircraft->House->Is_Human_Player() || !aircraft->Is_Weapon_Equipped()) ? MISSION_GUARD : MISSION_GUARD_AREA;
	aircraft->Assign_Mission(mission);
	if (aircraft->Ready_To_Commence()) {
		aircraft->Commence();
	}
	return(true);
}


/// <summary>
/// Returns true for an aircraft in air mode at flight level, whose guard mission must keep looking for targets instead
/// of restarting the idle logic or flying to its own cell.
/// </summary>
bool Hover_Idle_Skips_Guard_Reset(AircraftClass const * aircraft)
{
	HoverTypeData const * data = Hover_Data(aircraft);
	return(data != nullptr && !Is_Grounded_Mode(aircraft, data) && !Storm_Coming() && aircraft->Team == nullptr && !aircraft->IsALoaner
		&& !aircraft->Cargo.Is_Something_Attached() && (!aircraft->Is_Weapon_Equipped() || aircraft->Ammo != 0));
}


/// <summary>
/// Decides whether jumpjet infantry flies or walks to its next destination. Returns false, leaving the choice to the
/// stock rules, for a type without flight modes and for a unit that is still in the air in ground mode or during an
/// ion storm warning; otherwise sets fly and returns true.
/// </summary>
bool Hover_Idle_JumpJet_Fly(FootClass const * foot, bool & fly)
{
	HoverTypeData const * data = Hover_Data(foot);
	if (data == nullptr || foot->HeightAGL > 0) {
		return(false);
	}
	fly = !Storm_Coming() && !Is_Grounded_Mode(foot, data);
	return(true);
}


/// <summary>
/// Adds the hover sway to the draw matrix and the drift to the draw offset of a hovering aircraft that stands still in
/// the air, and removes the stock up and down bob from it. Only offset.X applies to the shadow. The sway builds up
/// over a short time after the aircraft stops and fades once it moves. Sets the key to -1 while the aircraft sways, so
/// its voxel is drawn afresh each frame as it is while it flies. Changes nothing for other aircraft.
/// </summary>
void Hover_Idle_Draw(AircraftClass const * aircraft, Matrix3D & matrix, int & key, Point2D & offset)
{
	HoverTypeData const * data = Hover_Data(aircraft);
	if (data == nullptr) {
		return;
	}

	bool const hovering = Is_Airborne(aircraft) && aircraft->Strength > 0 && !aircraft->IsRocking && !aircraft->Locomotion->Is_Moving();
	SwayState & state = Sways()[aircraft];
	if (state.Frame != Frame) {
		int const step = state.Frame < 0 ? 0 : std::clamp(Frame - state.Frame, 0, SWAY_FADE_FRAMES);
		state.Level = std::clamp(state.Level + (hovering ? step : -step), 0, SWAY_FADE_FRAMES);
		state.Frame = Frame;
	}
	if (state.Level == 0) {
		return;
	}
	double const strength = (double)state.Level / SWAY_FADE_FRAMES;

	int const bob = (int)(DetMath::sin((Frame % 20) * M_PI / 10) * 1.5 + 0.5);
	offset.Y -= (int)std::lround(bob * strength);

	if (data->Roll == 0 && data->Pitch == 0) {
		return;
	}

	// Each aircraft gets its own periods and starting points, so a group never sways in step.
	std::uint32_t const seed = (std::uint32_t)aircraft->ID * 2654435761u;
	double const roll_period = 110 + seed % 41;
	double const ripple_period = 47 + (seed >> 8) % 13;
	double const pitch_period = 83 + (seed >> 16) % 29;
	double const roll_start = 2.0 * M_PI * ((seed >> 3) & 255) / 256.0;
	double const ripple_start = 2.0 * M_PI * ((seed >> 11) & 255) / 256.0;
	double const pitch_start = 2.0 * M_PI * ((seed >> 19) & 255) / 256.0;
	double const roll_angle = 2.0 * M_PI * Frame / roll_period + roll_start;

	double const roll = data->Roll * strength * (0.8 * DetMath::sin(roll_angle) + 0.2 * DetMath::sin(2.0 * M_PI * Frame / ripple_period + ripple_start));
	double const pitch = data->Pitch * strength * DetMath::sin(2.0 * M_PI * Frame / pitch_period + pitch_start);
	matrix.Rotate_X((float)DEG_TO_RAD(roll));
	matrix.Rotate_Y((float)DEG_TO_RAD(pitch));
	key = -1;
	offset.X += (int)std::lround(SWAY_DRIFT * strength * DetMath::sin(roll_angle - 0.5));
}


/// <summary>
/// Returns whether the deploy command switches the flight mode of the unit.
/// </summary>
bool Hover_Idle_Can_Toggle(TechnoClass const * techno)
{
	FootClass const * foot = As_Foot(techno);
	if (Hover_Data(foot) == nullptr || foot->IsInLimbo || !foot->IsActive || foot->Strength <= 0) {
		return(false);
	}
	return(foot->RTTI != RTTI_AIRCRAFT || !((AircraftClass const *)foot)->IsALoaner);
}


/// <summary>
/// Sets grounded to the flight mode a click on the unit itself or the deploy key would switch away from, and returns
/// true; returns false for a unit the click does not switch, such as a transport carrying passengers.
/// </summary>
bool Hover_Idle_Mode(TechnoClass const * techno, bool & grounded)
{
	if (!Hover_Idle_Can_Toggle(techno) || (techno->RTTI == RTTI_AIRCRAFT && ((AircraftClass const *)techno)->Cargo.How_Many() > 0)) {
		return(false);
	}
	FootClass const * foot = (FootClass const *)techno;
	grounded = Is_Grounded_Mode(foot, Hover_Data(foot));
	return(true);
}


/// <summary>
/// Sends the deploy event that switches the flight mode when the player clicks a unit with flight modes on itself.
/// Returns false, leaving the click to the stock code, for other units and for a transport carrying passengers.
/// </summary>
bool Hover_Idle_Click_Self(TechnoClass const * techno)
{
	if (!Hover_Idle_Can_Toggle(techno) || (techno->RTTI == RTTI_AIRCRAFT && ((AircraftClass const *)techno)->Cargo.How_Many() > 0)) {
		return(false);
	}
	OutList.push_back(EventClass(PlayerPtr->HeapID, EventClass::DEPLOY, TargetClass(techno)));
	return(true);
}


/// <summary>
/// Switches a unit with flight modes between air and ground mode and returns true: a unit switched to ground mode lands
/// on the nearest clear cell, one switched to air mode takes off and hovers. While an ion storm is coming a unit stays
/// in ground mode. Returns false for other units.
/// </summary>
bool Hover_Idle_Toggle(TechnoClass * techno)
{
	bool mode = false;
	if (!Hover_Idle_Mode(techno, mode)) {
		return(false);
	}
	FootClass * foot = (FootClass *)techno;
	bool const grounded = mode;
	if (grounded && Storm_Coming()) {
		return(true);
	}
	FlightState & state = Flyers().Fetch(foot);
	state.Switched = true;
	state.Grounded = !grounded;
	if (state.Grounded) {
		Land_Here(foot);
	} else {
		Take_Off_Here(foot);
	}
	return(true);
}


/// <summary>
/// Lands a flying unit once an ion storm is announced, when Ext.IonStormLanding= is on, and takes a unit in air mode
/// off again once the storm is over.
/// </summary>
void Hover_Idle_AI(FootClass * foot)
{
	if (!Is_Flyer(foot) || foot->IsInLimbo || foot->Strength <= 0) {
		return;
	}
	if (Storm_Coming()) {
		if (!Is_Airborne(foot) || (Frame + foot->ID) % STORM_CHECK_FRAMES != 0) {
			return;
		}
		if (foot->RTTI == RTTI_AIRCRAFT && ((AircraftClass const *)foot)->IsALoaner) {
			return;
		}
		Flyers().Fetch(foot).Storm = true;

		// A new destination makes a descending jumpjet climb again, so a unit already landing close by keeps its course.
		bool const travelling = foot->Locomotion->Is_Moving() || foot->Locomotion->Is_Moving_Now();
		bool const lands_near = foot->NavCom != nullptr && foot->Distance_To(foot->NavCom) <= CELL_LEPTON_W * 2;
		if (!lands_near && !(travelling && foot->NavCom == nullptr)) {
			Send_To(foot, Landing_Cell(foot));
		}
		return;
	}

	FlightState * state = Flyers().Find(foot);
	if (state != nullptr && state->Storm) {
		state->Storm = false;
		HoverTypeData const * data = Hover_Data(foot);
		if (data != nullptr && !Is_Grounded_Mode(foot, data)) {
			Take_Off_Here(foot);
		}
	}
}


void Hover_Idle_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Flyers().Remove(object);
	Sways().erase(object);
}


void Hover_Idle_Serialize(SaveStreamClass & stream)
{
	stream.Serialize(StormLanding);
	Types().Serialize(stream, [](SaveStreamClass & s, HoverTypeData & data) {
		s.Serialize(data.Hover);
		s.Serialize(data.StartAirborne);
		s.Serialize(data.Roll);
		s.Serialize(data.Pitch);
	});
	Flyers().Serialize(stream, [](SaveStreamClass & s, FlightState & state) {
		s.Serialize(state.Switched);
		s.Serialize(state.Grounded);
		s.Serialize(state.Storm);
	});
}


void Hover_Idle_Post_Load(void)
{
	Types().Reindex();
	Flyers().Reindex();
	Sways().clear();
}
