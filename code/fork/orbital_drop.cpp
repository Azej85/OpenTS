/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/orbital_drop.h"

#include "aircraft.h"
#include "airctype.h"
#include "anim.h"
#include "animtype.h"
#include "ccini.h"
#include "cell.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "house.h"
#include "_map.h"
#include "_surface.h"
#include "_tactica.h"
#include "detmath.h"
#include "dsurface.h"
#include "globals.h"
#include "inline.h"
#include "motlib.h"
#include "savestream.h"
#include "super.h"
#include "suprtype.h"
#include "tactical.h"
#include "unit.h"
#include "unittype.h"
#include "voxel.h"
#include "voxlib.h"
#include "voc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>


namespace {

struct DropTypeData {
	std::string Unit;
	std::string Carrier = "DSHP";
	int Height = 4000;
	int Hang = 160;
	int Approach = 2560;
	VocType Sound = VOC_NONE;
	VocType LandSound = VOC_NONE;
	VocType LeaveSound = VOC_NONE;
	std::string Marker;
	std::string Dust;
	int From = 0;
	int Count = 1;
	bool Inside = false;
};

// Where the carrier comes from and leaves to: out of orbit from the north, or along the ground from the left or the
// right edge of the screen.
enum DropFrom {
	FROM_ORBIT,
	FROM_LEFT,
	FROM_RIGHT
};

enum DropPhase {
	PHASE_APPROACH,
	PHASE_DESCEND,
	PHASE_GROUND,
	PHASE_RISE,
	PHASE_HOVER,
	PHASE_DEPART,
	PHASE_EXIT
};

// Frame counts and lepton distances of each phase.
constexpr int APPROACH_FRAMES = 64;
constexpr int DESCEND_FRAMES = 90;
constexpr int GROUND_FRAMES = 40;
constexpr int RELEASE_FRAME = 8;
constexpr int RISE_FRAMES = 45;
constexpr int HOVER_FRAMES = 8;
constexpr int DEPART_FRAMES = 240;
constexpr int BRAKE_ABOVE = 700;
constexpr int RISE_HEIGHT = 300;
// A carrier from the left or the right rises higher, clear of the buildings and units around the landing cell.
constexpr int SIDE_RISE_HEIGHT = 700;
constexpr int DEPART_SPEED = 120;
constexpr int EXIT_SPEED = 20;
constexpr int DUST_HEIGHT = 450;
constexpr int DUST_EVERY = 10;
// Departure steps in frames from the end of the hover: the engines swing forward, the nose dips and the carrier
// creeps straight ahead past the vehicle; then it banks, slips sideways, turns about and climbs
// away, speeding up.
constexpr int DEPART_ENGINE_END = 15;
constexpr int DEPART_NOSE_START = 10;
constexpr int DEPART_NOSE_END = 28;
constexpr int DEPART_MOVE_START = 20;
constexpr int DEPART_CRUISE_END = 45;
constexpr int DEPART_ACCEL_START = 70;
constexpr int DEPART_SPEED_END = 180;
constexpr int DEPART_BANK_START = 55;
constexpr int DEPART_TURN_START = 62;
constexpr int DEPART_TURN_END = 135;
constexpr int DEPART_SLIP_END = 115;
constexpr int DEPART_CLIMB_START = 85;
constexpr int DEPART_CLIMB_END = 150;
constexpr int DEPART_LEVEL_START = 60;
constexpr int DEPART_LEVEL_END = 150;
// Speed in leptons per frame while the carrier creeps ahead past the vehicle.
constexpr int DEPART_CRUISE_SPEED = 30;
// Engine position, 0 (level flight) to 1000 (pointing down), once swung forward before the carrier moves.
constexpr int DEPART_ENGINE = 600;
// Nose-down tilt as the carrier sets off, and its sideways speed to the right in leptons per frame.
constexpr int DEPART_FORWARD_PITCH = 9000;
constexpr int DEPART_SLIP_SPEED = 40;
// Until the vehicle is set down, ground units within this many cells of the landing cell are moved away.
constexpr int CLEAR_RADIUS = 1;
constexpr int CLEAR_EVERY = 8;
// The carrier can be targeted only near the ground: from half way down its final descent to this many frames into
// the departure.
constexpr int TARGET_DEPART_FRAMES = 20;
// Hover sway in thousandths of a degree, and its periods in frames.
constexpr int SWAY_ROLL = 2500;
constexpr int SWAY_PITCH = 1500;
constexpr int SWAY_FADE_FRAMES = 30;
// How far gusts push the carrier off its course near the ground, in leptons.
constexpr int DRIFT_SIDE = 48;
constexpr int DRIFT_ALONG = 24;

// Tilts in thousandths of a degree, and when the engines start to turn down during the approach (0 to 1000).
constexpr int ENGINE_TURN_START = 400;
// The approach dives nose down until FLARE_START, then pulls the nose up to brake, fully up by FLARE_END.
constexpr int DIVE_PITCH = 16000;
constexpr int FLARE_START = 450;
constexpr int FLARE_END = 850;
// Shares of the final descent (0 to 1000): the carrier levels out until LEVEL_END, holds its height until SINK_START
// and only then sinks.
constexpr int LEVEL_END = 230;
constexpr int SINK_START = 420;
constexpr int BRAKE_PITCH = 18000;
constexpr int NOSE_UP = 20000;
constexpr int TURN_ROLL = 15000;
// A carrier from the right swings in from the top right of the screen, turning this many degrees to its right onto
// its landing heading by ARC_END of the approach, banked to the right.
constexpr int ARC_TURN = 35;
constexpr int ARC_END = 750;
constexpr int ARC_ROLL = 12000;
// It also leaves in a wider turn to its left, with half the sideways slip.
constexpr int RIGHT_TURN_EXTRA = 45;
// A carrier from the left turns on the spot to its right before it flies off, in frames from the end of the hover.
constexpr int SPIN_START = 4;
constexpr int SPIN_END = 60;
constexpr int SPIN_ROLL = 4000;
constexpr int SPIN_ENGINE_START = 50;
constexpr int SPIN_ENGINE_END = 66;
constexpr int SPIN_NOSE_START = 56;
constexpr int SPIN_NOSE_END = 74;
constexpr int SPIN_MOVE_START = 62;
constexpr int SPIN_SPEED_END = 200;
constexpr int SPIN_LEVEL_START = 80;
constexpr int SPIN_LEVEL_END = 170;
constexpr int SPIN_CLIMB_START = 115;
constexpr int SPIN_CLIMB_END = 180;
constexpr int SPIN_RISE_START = 50;

// Set only while a carrier draws its cargo; a draw never outlives the frame, so neither is saved.
static Matrix3D CargoTilt(true);
static TechnoClass const * CargoTiltObject = nullptr;

struct DropFlight {
	int Phase = PHASE_APPROACH;
	int Timer = 0;
	int Height = 0;
	int Hang = 0;
	int Top = 0;
	int Approach = 0;
	int TargetX = 0;
	int TargetY = 0;
	int StepX = 0;
	int StepY = 0;
	int Speed = 0;
	int Engine = 0;
	int Pitch = 0;
	int Roll = 0;
	int Dust = -1;
	int Marker = -1;
	int LandSound = -1;
	int LeaveSound = -1;
	int From = FROM_ORBIT;
	bool Inside = false;
};

SideTable<DropTypeData> & Types(void)
{
	static SideTable<DropTypeData> * table = new SideTable<DropTypeData>;
	return(*table);
}

SideTable<DropFlight> & Flights(void)
{
	static SideTable<DropFlight> * table = new SideTable<DropFlight>;
	return(*table);
}

void Set_Position(AircraftClass * aircraft, int x, int y, int height)
{
	Coord coord = aircraft->PositionCoord;
	coord.X = x;
	coord.Y = y;
	coord.Z = Map.Get_Height_GL(coord) + height;
	Map.Remove(aircraft);
	aircraft->Mark(MARK_UP);
	aircraft->Set_Coord(coord);
	aircraft->Mark(MARK_DOWN);
	Map.Submit(aircraft);
}

// Aircraft are drawn with their secondary facing, so both facings turn together.
void Set_Facing(AircraftClass * aircraft, DirType const & facing)
{
	aircraft->PrimaryFacing.Set(facing);
	aircraft->SecondaryFacing.Set(facing);
}

// Throws up a ring of dust on the ground under the carrier every few frames while it is low.
void Raise_Dust(AircraftClass const * aircraft, DropFlight const & flight)
{
	// Only engines turned more than half way down blow dust.
	if (flight.Dust < 0 || flight.Engine < 500 || flight.Height > flight.Hang + DUST_HEIGHT || flight.Timer % DUST_EVERY != 1) {
		return;
	}

	// One dust cloud under each moving section of the carrier's voxel (its engines), placed where the section sits in
	// the last animation frame, the landing pose; a voxel without moving sections raises one cloud under its centre.
	VoxelDataStruct const & voxel = aircraft->Class->Voxel;
	double const leptons = CELL_LEPTON_W / (ISO_TILE_PIXEL_W / std::sqrt(2.0));
	double const facing = aircraft->SecondaryFacing.Current().As_Radian();
	double const cs = DetMath::cos(facing);
	double const sn = DetMath::sin(facing);
	int clouds = 0;
	if (voxel.VoxLib != nullptr && voxel.MotLib != nullptr) {
		int const last = (int)voxel.MotLib->Get_Frame_Count() - 1;
		for (int layer = 1; layer < (int)voxel.VoxLib->Get_Layer_Count() && layer < voxel.MotLib->Get_Layer_Count(); layer++) {
			Vector3 const local = voxel.VoxLib->Get_Bounding_Box_Center(layer, 0);
			Vector3 const at = voxel.MotLib->Get_Layer_Matrix(layer, last) * local;
			double const x = cs * at.X - sn * at.Y;
			double const y = sn * at.X + cs * at.Y;
			Coord coord = aircraft->PositionCoord;
			coord.X += (int)std::lround(x * leptons);
			coord.Y -= (int)std::lround(y * leptons);
			coord.Z = Map.Get_Height_GL(coord);
			new AnimClass(AnimTypes[flight.Dust], coord);
			clouds++;
		}
	}
	if (clouds == 0) {
		Coord coord = aircraft->PositionCoord;
		coord.Z = Map.Get_Height_GL(coord);
		new AnimClass(AnimTypes[flight.Dust], coord);
	}
}

// Ends the marker animation the drop left on its landing cell.
void End_Marker(int marker, Coord const & landing)
{
	if (marker < 0) {
		return;
	}
	AnimType const type = (AnimType)marker;
	Cell const cell = landing.As_Cell();
	for (int index = 0; index < Anims.Count(); index++) {
		AnimClass * anim = Anims[index];
		if (anim->Class_Of() == AnimTypes[type] && anim->Center_Coord().As_Cell() == cell) {
			anim->Stage.Loops = 0;
		}
	}
}

// Moves ground units off the landing cell and the cells around it while the vehicle is on its way down.
void Clear_Landing(AircraftClass const * aircraft, DropFlight const & flight)
{
	if (flight.Timer % CLEAR_EVERY != 1) {
		return;
	}
	Coord const landing(flight.TargetX, flight.TargetY, 0);
	Cell const center = landing.As_Cell();
	FootClass const * cargo = aircraft->Cargo.Attached_Object();
	for (int y = -CLEAR_RADIUS; y <= CLEAR_RADIUS; y++) {
		for (int x = -CLEAR_RADIUS; x <= CLEAR_RADIUS; x++) {
			Cell const cell(center.X + x, center.Y + y);
			if (!Map.In_Radar(cell.As_Coord())) {
				continue;
			}
			for (ObjectClass * object = Map[cell].Cell_Occupier(); object != nullptr; object = object->Next) {
				if (object->Is_Foot() && object->RTTI != RTTI_AIRCRAFT && object != cargo) {
					object->Scatter(landing, true, true);
				}
			}
		}
	}
}

// Progress from 0 to 1000 across the part of a phase between from and to, also 0 to 1000.
int Part(int u, int from, int to)
{
	return(std::clamp((u - from) * 1000 / (to - from), 0, 1000));
}

// Half a sine wave over 0 to 1000, peaking at 1000 in the middle, as a parabola.
int Arch(int u)
{
	return(4 * u * (1000 - u) / 1000);
}

// Progress from 0 to 1000 between two frames of a phase.
int Span(int timer, int from, int to)
{
	return(std::clamp((timer - from) * 1000 / (to - from), 0, 1000));
}

// Scaled progress through a phase, 0 to 1000.
int Progress(int timer, int frames)
{
	return(std::clamp(timer * 1000 / frames, 0, 1000));
}

int Smooth(int u)
{
	return((int)((std::int64_t)u * u * (3000 - 2 * u) / 1000000));
}

// The heading the carrier lands on, in degrees clockwise from north: south out of orbit, toward the right of the
// screen when it comes from the left and toward the left when it comes from the right.
int Rise_Height(int from)
{
	return(from == FROM_ORBIT ? RISE_HEIGHT : SIDE_RISE_HEIGHT);
}

int Landing_Heading(int from)
{
	switch (from) {
		case FROM_LEFT:
			return(45);
		case FROM_RIGHT:
			return(225);
		default:
			return(180);
	}
}

void Face_Heading(AircraftClass * aircraft, double degrees)
{
	double const heading = DEG_TO_RAD(degrees);
	Set_Facing(aircraft, Direction(Coord(0, 0, 0), Coord((int)(DetMath::sin(heading) * 1000.0), (int)(-DetMath::cos(heading) * 1000.0), 0)));
}

// Heading during the approach, in degrees: a carrier from the right is still turning onto its landing heading.
double Approach_Heading(DropFlight const & flight, int u)
{
	double heading = Landing_Heading(flight.From);
	if (flight.From == FROM_RIGHT) {
		heading -= ARC_TURN * (1000 - Smooth(Part(u, 0, ARC_END))) / 1000.0;
	}
	return(heading);
}

// Gusts across and along the carrier at a game frame, each -1 to 1; mixed periods keep them from repeating evenly.
void Gust(int frame, double & side, double & along)
{
	double const time = (double)frame * 2.0 * M_PI;
	side = (DetMath::sin(time / 47.0) + 0.55 * DetMath::sin(time / 19.0 + 1.3) + 0.25 * DetMath::sin(time / 7.0 + 0.4)) / 1.8;
	along = (DetMath::sin(time / 61.0 + 2.1) + 0.5 * DetMath::sin(time / 23.0 + 0.7)) / 1.5;
}

// How strongly gusts push and sway the carrier, 0 to 1000: not at all while it stands on the ground, so the vehicle
// is set down level on the landing cell.
int Drift_Strength(int phase, int timer)
{
	switch (phase) {
		case PHASE_APPROACH:
			return(Part(Progress(timer, APPROACH_FRAMES), 600, 1000));
		case PHASE_DESCEND:
			return(1000 - Smooth(Part(Progress(timer, DESCEND_FRAMES), 500, 1000)));
		case PHASE_RISE:
			return(Smooth(Progress(timer, RISE_FRAMES)));
		case PHASE_HOVER:
			return(1000);
		case PHASE_DEPART:
			return(1000 - std::clamp(timer * 1000 / SWAY_FADE_FRAMES, 0, 1000));
		default:
			return(0);
	}
}

// Roll and pitch the carrier is drawn with, in thousandths of a degree: those its flight sets plus the sway,
// as strong as the gusts' push on its position, which leans the carrier against the gusts that push it.
void Draw_Tilt(DropFlight const & flight, double & roll, double & pitch)
{
	double const sway = Drift_Strength(flight.Phase, flight.Timer) / 1000.0;
	double side = 0;
	double along = 0;
	Gust(Frame, side, along);
	roll = flight.Roll - sway * SWAY_ROLL * side;
	pitch = flight.Pitch - sway * SWAY_PITCH * along;
}

// The gust offset of the carrier's position in leptons at a game frame, across and along its facing.
void Drift(AircraftClass const * aircraft, DropFlight const & flight, int frame, int timer, int & x, int & y)
{
	double side = 0;
	double along = 0;
	Gust(frame, side, along);
	double const strength = Drift_Strength(flight.Phase, timer) / 1000.0;
	double const left = strength * DRIFT_SIDE * side;
	double const ahead = strength * DRIFT_ALONG * along;
	double const facing = aircraft->SecondaryFacing.Current().As_Radian();
	double const cs = DetMath::cos(facing);
	double const sn = DetMath::sin(facing);
	x = (int)std::lround(cs * ahead - sn * left);
	y = -(int)std::lround(sn * ahead + cs * left);
}

// Places the carrier over a point, pushed off it by the gusts of the current frame.
void Set_Drifting_Position(AircraftClass * aircraft, DropFlight const & flight, int x, int y)
{
	int dx = 0;
	int dy = 0;
	Drift(aircraft, flight, Frame, flight.Timer, dx, dy);
	Set_Position(aircraft, x + dx, y + dy, flight.Height);
}



}


/// <summary>
/// Reads the orbital drop keys of a super weapon type. A key the INI omits keeps the value an earlier INI
/// gave, and an empty Ext.DropUnit= turns the drop back into the stock drop pods.
/// </summary>
void Orbital_Drop_Read_INI(SuperWeaponTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	DropTypeData * found = Types().Find(type);
	if (found == nullptr && !ini.Is_Present(name, FORK_INI_KEY("DropUnit"))) {
		return;
	}
	DropTypeData data = found != nullptr ? *found : DropTypeData{};
	char text[64] = "";
	ini.Get_String(name, FORK_INI_KEY("DropUnit"), data.Unit.c_str(), text, sizeof(text));
	data.Unit = text;
	ini.Get_String(name, FORK_INI_KEY("DropCarrier"), data.Carrier.c_str(), text, sizeof(text));
	data.Carrier = text;
	data.Height = std::max(256, ini.Get_Int(name, FORK_INI_KEY("DropHeight"), data.Height));
	data.Hang = std::max(0, ini.Get_Int(name, FORK_INI_KEY("DropHang"), data.Hang));
	data.Approach = std::max(0, ini.Get_Int(name, FORK_INI_KEY("DropApproach"), data.Approach));
	data.Sound = ini.Get_VocType(name, FORK_INI_KEY("DropSound"), data.Sound);
	data.LandSound = ini.Get_VocType(name, FORK_INI_KEY("DropLandSound"), data.LandSound);
	data.LeaveSound = ini.Get_VocType(name, FORK_INI_KEY("DropLeaveSound"), data.LeaveSound);
	ini.Get_String(name, FORK_INI_KEY("DropMarker"), data.Marker.c_str(), text, sizeof(text));
	data.Marker = text;
	ini.Get_String(name, FORK_INI_KEY("DropDust"), data.Dust.c_str(), text, sizeof(text));
	data.Dust = text;
	static char const * const FROM_NAMES[] = {"Orbit", "Left", "Right"};
	ini.Get_String(name, FORK_INI_KEY("DropFrom"), FROM_NAMES[data.From], text, sizeof(text));
	for (int from = FROM_ORBIT; from <= FROM_RIGHT; from++) {
		if (stricmp(text, FROM_NAMES[from]) == 0) {
			data.From = from;
		}
	}
	data.Count = std::clamp(ini.Get_Int(name, FORK_INI_KEY("DropCount"), data.Count), 1, 8);
	data.Inside = ini.Get_Bool(name, FORK_INI_KEY("DropInside"), data.Inside);
	if (data.Unit.empty()) {
		Types().Remove(type);
	} else {
		Types().Fetch(type) = data;
	}
}


/// <summary>
/// Returns false while the super weapon drops a vehicle with a positive BuildLimit= and its owner already has
/// that many, including one still slung under a carrier; returns true otherwise.
/// </summary>
bool Orbital_Drop_Allowed(SuperClass const * super)
{
	DropTypeData const * data = Types().Find(super->Class);
	if (data == nullptr) {
		return(true);
	}
	UnitType const unit_type = UnitTypeClass::From_Name(data->Unit.c_str());
	if (unit_type == UNIT_NONE) {
		return(true);
	}
	UnitTypeClass const * unit_class = UnitTypes[unit_type];
	return(unit_class->BuildLimit <= 0 || super->House->UQuantity.Value(unit_class->Fetch_Heap_ID()) < unit_class->BuildLimit);
}


/// <summary>
/// Starts an orbital drop for the super weapon at the cell, or the nearest cell the vehicle can stand on.
/// Returns false when the super weapon has no Ext.DropUnit=, so the caller drops pods as before; returns
/// true otherwise, even when the vehicle or carrier type is unknown and nothing arrives.
/// </summary>
bool Orbital_Drop_Place(SuperClass const * super, Cell const & cell)
{
	DropTypeData const * data = Types().Find(super->Class);
	if (data == nullptr) {
		return(false);
	}
	if (!Orbital_Drop_Allowed(super)) {
		return(true);
	}

	UnitType const unit_type = UnitTypeClass::From_Name(data->Unit.c_str());
	AircraftType const carrier_type = AircraftTypeClass::From_Name(data->Carrier.c_str());
	if (unit_type == UNIT_NONE || carrier_type == AIRCRAFT_NONE) {
		return(true);
	}
	UnitTypeClass const * unit_class = UnitTypes[unit_type];

	// Units standing on the chosen cell are moved away before the vehicle lands, so only terrain and buildings send
	// the drop to the nearest free cell.
	Cell target = cell;
	if (!Map.In_Radar(cell.As_Coord()) || !Map[cell].Is_Clear_To_Move(unit_class->Speed, true, true, -1, unit_class->MZone)) {
		target = Map.Nearby_Location(cell, unit_class->Speed, -1, unit_class->MZone);
	}
	if (target == CELL_NONE) {
		return(true);
	}

	AircraftClass * carrier = (AircraftClass *)AircraftTypes[carrier_type]->Create_One_Of(super->House);
	if (carrier == nullptr) {
		return(true);
	}
	// Vehicles riding inside take up the carrier's Passengers= by their Size=; one comes even when it is too big.
	int count = data->Count;
	if (data->Inside) {
		int const room = AircraftTypes[carrier_type]->Max_Passengers() / std::max(1, unit_class->Size);
		count = std::clamp(room, 1, count);
	}
	for (int index = 0; index < count; index++) {
		UnitClass * unit = (UnitClass *)unit_class->Create_One_Of(super->House);
		if (unit != nullptr) {
			carrier->Cargo.Attach(unit);
		}
	}
	if (!carrier->Cargo.Is_Something_Attached()) {
		carrier->Delete_Me();
		return(true);
	}

	carrier->IsALoaner = true;
	Coord const landing = target.As_Coord();
	if (!carrier->Unlimbo(landing, DIR_S)) {
		carrier->Delete_Me();
		return(true);
	}

	DropFlight & flight = Flights().Fetch(carrier);
	flight.From = data->From;
	flight.Inside = data->Inside;

	// The carrier comes in along its approach heading; a start beyond the map edge is moved closer one cell at a time.
	double const start_heading = DEG_TO_RAD(Approach_Heading(flight, 0));
	double const back_x = -DetMath::sin(start_heading);
	double const back_y = DetMath::cos(start_heading);
	int approach = data->Approach;
	while (approach > 0) {
		Coord start = landing;
		start.X += (int)(back_x * approach);
		start.Y += (int)(back_y * approach);
		if (Map.In_Radar(start)) {
			break;
		}
		approach -= 256;
	}

	flight.Hang = data->Hang;
	flight.Top = data->Height;
	flight.Height = data->Height;
	flight.Approach = std::max(0, approach);
	flight.TargetX = landing.X;
	flight.TargetY = landing.Y;
	Face_Heading(carrier, Approach_Heading(flight, 0));
	Set_Position(carrier, landing.X + (int)(back_x * flight.Approach), landing.Y + (int)(back_y * flight.Approach), flight.Height);
	AnimType const dust = AnimTypeClass::From_Name(data->Dust.c_str());
	flight.Dust = dust != ANIM_NONE ? (int)dust : -1;
	flight.LandSound = (int)data->LandSound;
	flight.LeaveSound = (int)data->LeaveSound;
	AnimType const marker = AnimTypeClass::From_Name(data->Marker.c_str());
	flight.Marker = marker != ANIM_NONE ? (int)marker : -1;
	if (marker != ANIM_NONE) {
		// The marker starts at its loop, burning at full strength from the moment of the click.
		AnimClass * anim = new AnimClass(AnimTypes[marker], landing);
		AnimTypeClass const * type = AnimTypes[marker];
		if (anim != nullptr && type->LoopStart > type->Start) {
			anim->Set_Stage(type->LoopStart - type->Start);
		}
	}
	if (data->Sound != VOC_NONE) {
		Sound_Effect(data->Sound, landing);
	}
	return(true);
}


/// <summary>
/// Flies one frame of an orbital drop carrier and returns true; returns false for any other aircraft,
/// which then runs its normal AI. The carrier dives in out of the north, or from the left or the right edge of
/// the screen as Ext.DropFrom= says, brakes nose up, levels out and sinks once it has stopped, sets its cargo down
/// facing the way it landed, rises, and leaves the way it came; it is deleted once it is back at its starting height
/// or has left the map.
/// </summary>
bool Orbital_Drop_AI(AircraftClass * aircraft)
{
	DropFlight * flight = Flights().Find(aircraft);
	if (flight == nullptr) {
		return(false);
	}

	// A carrier shot down falls like any other aircraft.
	if (aircraft->IsRocking || aircraft->Strength <= 0) {
		End_Marker(flight->Marker, Coord(flight->TargetX, flight->TargetY, 0));
		Flights().Remove(aircraft);
		return(false);
	}

	FootClass * cargo = aircraft->Cargo.Attached_Object();
	if (cargo != nullptr) {
		Clear_Landing(aircraft, *flight);
	}
	if (cargo != nullptr) {
		cargo->PrimaryFacing.Set(aircraft->PrimaryFacing.Current());
		cargo->SecondaryFacing.Set(aircraft->PrimaryFacing.Current());
		cargo->PositionCoord = aircraft->PositionCoord;
	}

	++flight->Timer;
	switch (flight->Phase) {
		case PHASE_APPROACH: {
			// Dives from orbit nose down, then pulls the nose up and brakes hard while still sinking, turning the engines
			// down as it slows.
			int const u = Progress(flight->Timer, APPROACH_FRAMES);
			int const v = 1000 - u;
			int const along = (int)((std::int64_t)flight->Approach * v * v / 1000 * v / 1000000);
			int const stop = flight->Hang + BRAKE_ABOVE;
			flight->Height = stop + (int)((std::int64_t)(flight->Top - stop) * v * v / 1000000);
			double const heading = Approach_Heading(*flight, u);
			Face_Heading(aircraft, heading);
			flight->Engine = std::clamp((u - ENGINE_TURN_START) * 1000 / (900 - ENGINE_TURN_START), 0, 1000);
			int const flare = Smooth(Part(u, FLARE_START, FLARE_END));
			flight->Pitch = (DIVE_PITCH * (1000 - flare) - BRAKE_PITCH * flare) / 1000;
			flight->Roll = flight->From == FROM_RIGHT ? ARC_ROLL * Arch(Part(u, 0, ARC_END)) / 1000 : 0;
			double const radians = DEG_TO_RAD(heading);
			Set_Drifting_Position(aircraft, *flight, flight->TargetX - (int)(DetMath::sin(radians) * along), flight->TargetY + (int)(DetMath::cos(radians) * along));
			if (u >= 1000) {
				flight->Phase = PHASE_DESCEND;
				flight->Timer = 0;
			}
			break;
		}

		case PHASE_DESCEND: {
			// Once it has stopped it levels out and holds still for a moment, then sinks slowly until the vehicle stands on
			// the ground.
			int const u = Progress(flight->Timer, DESCEND_FRAMES);
			flight->Engine = 1000;
			flight->Pitch = -BRAKE_PITCH * (1000 - Smooth(Part(u, 0, LEVEL_END))) / 1000;
			if (flight->Timer == 1 && flight->LandSound != (int)VOC_NONE) {
				Sound_Effect((VocType)flight->LandSound, aircraft->PositionCoord);
			}
			flight->Height = flight->Hang + BRAKE_ABOVE * (1000 - Smooth(Part(u, SINK_START, 1000))) / 1000;
			Set_Drifting_Position(aircraft, *flight, flight->TargetX, flight->TargetY);
			Raise_Dust(aircraft, *flight);
			if (u >= 1000) {
				flight->Phase = PHASE_GROUND;
				flight->Timer = 0;
			}
			break;
		}

		case PHASE_GROUND:
			if (flight->Timer == RELEASE_FRAME) {
				// Every vehicle aboard is set down facing the way the carrier landed: the first on the landing cell, the
				// rest on the nearest free cells.
				Dir256 const facing = aircraft->PrimaryFacing.Current().As_Dir256();
				while ((cargo = aircraft->Cargo.Detach_Object()) != nullptr) {
					Coord coord = aircraft->PositionCoord;
					coord.Z = Map.Get_Height_GL(coord);
					cargo->IsInTransport = false;
					if (!cargo->Unlimbo(coord, facing)) {
						Cell const nearby = Map.Nearby_Location(coord.As_Cell(), cargo->Techno_Type_Class()->Speed, -1, cargo->Techno_Type_Class()->MZone);
						if (nearby == CELL_NONE || !cargo->Unlimbo(nearby.As_Coord(), facing)) {
							cargo->Delete_Me();
							continue;
						}
					}
					cargo->Look();
					cargo->Assign_Mission(MISSION_GUARD);
					cargo->Commence();
				}
				End_Marker(flight->Marker, Coord(flight->TargetX, flight->TargetY, 0));
			}
			Raise_Dust(aircraft, *flight);
			if (flight->Timer >= GROUND_FRAMES) {
				flight->Phase = PHASE_RISE;
				flight->Timer = 0;
			}
			break;

		case PHASE_RISE: {
			int const u = Progress(flight->Timer, RISE_FRAMES);
			flight->Height = flight->Hang + Rise_Height(flight->From) * Smooth(u) / 1000;
			Set_Drifting_Position(aircraft, *flight, flight->TargetX, flight->TargetY);
			Raise_Dust(aircraft, *flight);
			if (u >= 1000) {
				flight->Phase = PHASE_HOVER;
				flight->Timer = 0;
			}
			break;
		}

		case PHASE_HOVER:
			Set_Drifting_Position(aircraft, *flight, flight->TargetX, flight->TargetY);
			Raise_Dust(aircraft, *flight);
			if (flight->Timer >= HOVER_FRAMES) {
				flight->Phase = PHASE_DEPART;
				flight->Timer = 0;
			}
			break;

		case PHASE_DEPART: {
			// Back to its base. It swings its engines forward, dips its nose and creeps ahead past the vehicle, then
			// banks, slips and turns about while it climbs, the way it came in: out of orbit to its right, from the right
			// to its left. From the left it first turns about on the spot to its right, then dips its nose and flies off
			// straight, climbing.
			int const t = flight->Timer;
			int const u = Progress(t, DEPART_FRAMES);
			if (t == 1 && flight->LeaveSound != (int)VOC_NONE) {
				Sound_Effect((VocType)flight->LeaveSound, aircraft->PositionCoord);
			}
			int const base = flight->Hang + Rise_Height(flight->From);
			int const high = std::max(base, flight->Top * 3 / 4);
			double heading = Landing_Heading(flight->From);
			int speed = 0;
			int slip = 0;
			int rise = 0;
			if (flight->From == FROM_LEFT) {
				int const spin = Smooth(Span(t, SPIN_START, SPIN_END));
				heading += 180.0 * spin / 1000.0;
				int const engines = Smooth(Span(t, SPIN_ENGINE_START, SPIN_ENGINE_END));
				int const level = Smooth(Span(t, SPIN_LEVEL_START, SPIN_LEVEL_END));
				flight->Engine = 1000 - (1000 - DEPART_ENGINE) * engines / 1000 - DEPART_ENGINE * level / 1000;
				int const nose = Smooth(Span(t, SPIN_NOSE_START, SPIN_NOSE_END));
				int const climb = Smooth(Span(t, SPIN_CLIMB_START, SPIN_CLIMB_END));
				flight->Pitch = (int)(((std::int64_t)DEPART_FORWARD_PITCH * nose * (1000 - climb) / 1000 - (std::int64_t)NOSE_UP * climb) / 1000);
				flight->Roll = SPIN_ROLL * Arch(Span(t, SPIN_START, SPIN_END)) / 1000;
				speed = DEPART_SPEED * Smooth(Span(t, SPIN_MOVE_START, SPIN_SPEED_END)) / 1000;
				rise = Span(t, SPIN_RISE_START, DEPART_FRAMES);
			} else {
				int const extra = flight->From == FROM_RIGHT ? RIGHT_TURN_EXTRA : 0;
				int const side = flight->From == FROM_RIGHT ? -1 : 1;
				int const turn = Smooth(Span(t, DEPART_TURN_START, DEPART_TURN_END + extra));
				heading += side * 180.0 * turn / 1000.0;
				int const engines = Smooth(Span(t, 0, DEPART_ENGINE_END));
				int const level = Smooth(Span(t, DEPART_LEVEL_START, DEPART_LEVEL_END));
				flight->Engine = 1000 - (1000 - DEPART_ENGINE) * engines / 1000 - DEPART_ENGINE * level / 1000;
				int const nose = Smooth(Span(t, DEPART_NOSE_START, DEPART_NOSE_END));
				int const climb = Smooth(Span(t, DEPART_CLIMB_START, DEPART_CLIMB_END + extra));
				flight->Pitch = (int)(((std::int64_t)DEPART_FORWARD_PITCH * nose * (1000 - climb) / 1000 - (std::int64_t)NOSE_UP * climb) / 1000);
				flight->Roll = side * TURN_ROLL * Arch(Span(t, DEPART_BANK_START, DEPART_TURN_END + extra)) / 1000;
				speed = (DEPART_CRUISE_SPEED * Smooth(Span(t, DEPART_MOVE_START, DEPART_CRUISE_END))
					+ (DEPART_SPEED - DEPART_CRUISE_SPEED) * Smooth(Span(t, DEPART_ACCEL_START, DEPART_SPEED_END))) / 1000;
				slip = DEPART_SLIP_SPEED * Arch(Span(t, DEPART_BANK_START, DEPART_SLIP_END + extra)) / 1000;
				if (flight->From == FROM_RIGHT) {
					slip = -slip / 2;
				}
				rise = Span(t, DEPART_BANK_START, DEPART_FRAMES);
			}
			Face_Heading(aircraft, heading);
			double const radians = DEG_TO_RAD(heading);
			double const dx = DetMath::sin(radians);
			double const dy = -DetMath::cos(radians);
			// The carrier's right is the heading turned a quarter clockwise.
			flight->StepX = (int)(dx * speed + DetMath::cos(radians) * slip);
			flight->StepY = (int)(dy * speed + DetMath::sin(radians) * slip);
			flight->Height = base + (int)((std::int64_t)(high - base) * rise * rise / 1000000);
			// The gusts' push fades out, so only its change since the last frame moves the carrier.
			int nowX = 0;
			int nowY = 0;
			int lastX = 0;
			int lastY = 0;
			Drift(aircraft, *flight, Frame, flight->Timer, nowX, nowY);
			Drift(aircraft, *flight, Frame - 1, flight->Timer - 1, lastX, lastY);
			Coord const at = aircraft->PositionCoord;
			Set_Position(aircraft, at.X + flight->StepX + nowX - lastX, at.Y + flight->StepY + nowY - lastY, flight->Height);
			Raise_Dust(aircraft, *flight);
			if (u >= 1000 || !Map.In_Radar(aircraft->PositionCoord)) {
				flight->Phase = PHASE_EXIT;
				flight->Timer = 0;
				flight->Speed = EXIT_SPEED;
			}
			break;
		}

		case PHASE_EXIT: {
			flight->Speed = std::min(120, flight->Speed + 1 + flight->Speed / 25);
			flight->Height += flight->Speed;
			Coord const at = aircraft->PositionCoord;
			Set_Position(aircraft, at.X + flight->StepX, at.Y + flight->StepY, flight->Height);
			if (flight->Height >= flight->Top || !Map.In_Radar(aircraft->PositionCoord)) {
				Flights().Remove(aircraft);
				aircraft->Delete_Me();
			}
			break;
		}
	}
	return(true);
}


/// <summary>
/// Gives an orbital drop carrier its own draw matrix and voxel frame and returns true; returns false and
/// changes nothing for any other aircraft. The carrier turns smoothly instead of in 32 steps, pitches up while
/// braking and banks in the departure turn, and the frame of its HVA follows the tilt of its engines: the first
/// frame is level flight, the last one the engines pointing down for landing.
/// </summary>
bool Orbital_Drop_Draw_Matrix(AircraftClass const * aircraft, Matrix3D & matrix, int & key, int & frame)
{
	DropFlight const * flight = Flights().Find(aircraft);
	if (flight == nullptr) {
		return(false);
	}
	double roll = 0;
	double pitch = 0;
	Draw_Tilt(*flight, roll, pitch);
	matrix.Make_Identity();
	matrix.Rotate_Z((float)aircraft->SecondaryFacing.Current().As_Radian());
	matrix.Rotate_X((float)DEG_TO_RAD(roll / 1000.0));
	matrix.Rotate_Y((float)DEG_TO_RAD(pitch / 1000.0));
	key = -1;
	MotionLibrary const * motion = aircraft->Class->Voxel.MotLib;
	int const frames = motion != nullptr ? (int)motion->Get_Frame_Count() : 1;
	frame = frames > 1 ? (flight->Engine * (frames - 1) + 500) / 1000 : 0;
	return(true);
}


/// <summary>
/// Returns true for an orbital drop carrier: its voxel sections move against each other, so each section has to be
/// lit by its own transform and the sections sorted voxel by voxel through the depth buffer; returns false for
/// every other object, which keeps the stock drawing.
/// </summary>
bool Orbital_Drop_Sorts_Layers(TechnoClass const * techno)
{
	return(techno != nullptr && techno->RTTI == RTTI_AIRCRAFT && Flights().Find(techno) != nullptr);
}


/// <summary>
/// Moves the point where an orbital drop carrier's cargo is drawn down to where the cargo hangs and returns
/// true; returns false and leaves the point unchanged for any other aircraft and for a carrier whose cargo rides
/// inside, which is not drawn.
/// </summary>
bool Orbital_Drop_Cargo_Point(AircraftClass const * aircraft, Point2D & point)
{
	DropFlight const * flight = Flights().Find(aircraft);
	if (flight == nullptr || flight->Inside) {
		return(false);
	}
	point.Y += TacticalMap->Z_Lepton_To_Pixel(flight->Hang);

	// The cargo turns with the carrier about the hook point, which sits Hang above the cargo's origin.
	double const facing = aircraft->SecondaryFacing.Current().As_Radian();
	double roll = 0;
	double pitch = 0;
	Draw_Tilt(*flight, roll, pitch);
	Matrix3D tilt(true);
	tilt.Rotate_Z((float)facing);
	tilt.Rotate_X((float)DEG_TO_RAD(roll / 1000.0));
	tilt.Rotate_Y((float)DEG_TO_RAD(pitch / 1000.0));
	tilt.Rotate_Z((float)-facing);

	double const scale = ISO_TILE_PIXEL_W / std::sqrt(2.0) / CELL_LEPTON_W;
	Vector3 const hang(0, 0, float(-flight->Hang * scale));
	Matrix3D view = Get_Isometric_View_Matrix();
	Vector3 const straight = view.Rotate_Vector(hang);
	Vector3 const tilted = view.Rotate_Vector(tilt.Rotate_Vector(hang));
	point.X += (int)std::lround(tilted.X - straight.X);
	point.Y -= (int)std::lround(tilted.Y - straight.Y);

	CargoTilt = tilt;
	CargoTiltObject = aircraft->Cargo.Attached_Object();
	return(true);
}


/// <summary>
/// Ends the tilt that Orbital_Drop_Cargo_Point set for the cargo; call it once the cargo is drawn.
/// </summary>
void Orbital_Drop_Cargo_Drawn(void)
{
	CargoTiltObject = nullptr;
}


/// <summary>
/// Returns true and sets the tilt to apply on top of the unit's own draw matrix while an orbital drop carrier is
/// drawing the unit as its cargo; returns false at any other time.
/// </summary>
bool Orbital_Drop_Cargo_Tilt(TechnoClass const * techno, Matrix3D & tilt)
{
	if (techno == nullptr || techno != CargoTiltObject) {
		return(false);
	}
	tilt = CargoTilt;
	return(true);
}


/// <summary>
/// Returns false for an orbital drop carrier that is too high or too fast to be fired at; returns true for a carrier
/// close to the ground and for every other object.
/// </summary>
bool Orbital_Drop_Targetable(AbstractClass const * object)
{
	DropFlight const * flight = Flights().Find(object);
	if (flight == nullptr) {
		return(true);
	}
	switch (flight->Phase) {
		case PHASE_DESCEND:
			return(flight->Timer > DESCEND_FRAMES / 2);
		case PHASE_GROUND:
		case PHASE_RISE:
		case PHASE_HOVER:
			return(true);
		case PHASE_DEPART:
			return(flight->Timer <= TARGET_DEPART_FRAMES);
		default:
			return(false);
	}
}


/// <summary>
/// Draws the blinking position lights of an orbital drop carrier on top of its voxel: red and green on the outer
/// sides of the front engines near their front ends, white strobes near the rear ends of the rear engines, a red
/// beacon on top of the hull and a white light on its tail. Engine lights turn with their engines, and a light on a
/// side facing away from the viewer is not drawn. The point and matrix are those the voxel was drawn with. Does
/// nothing for any other aircraft.
/// </summary>
void Orbital_Drop_Draw_Lights(AircraftClass const * aircraft, Point2D const & point, Matrix3D const & matrix, int frame, Rect const & cliprect)
{
	DropFlight const * flight = Flights().Find(aircraft);
	VoxelDataStruct const & voxel = aircraft->Class->Voxel;
	if (flight == nullptr || voxel.VoxLib == nullptr || voxel.MotLib == nullptr) {
		return;
	}

	Matrix3D const iso = Get_Isometric_View_Matrix();
	Matrix3D const view = iso * matrix;
	Vector3 const origin(0, 0, 0);
	float const toward = (iso * Vector3(0, 0, 1)).Z - (iso * origin).Z;
	auto put = [&](Matrix3D const & place, Vector3 const & local, Vector3 const & normal, int red, int green, int blue) {
		Matrix3D const full = view * place;
		if (((full * normal).Z - (full * origin).Z) * toward <= 0.05f) {
			return;
		}
		Vector3 const screen = view * (place * local);
		int const x = point.X + (int)std::lround(screen.X);
		int const y = point.Y - (int)std::lround(screen.Y);
		int const glow = DSurface::Build_Hicolor_Pixel(red / 2, green / 2, blue / 2);
		LogicalSurface->Fill_Rect(cliprect, Rect(x - 1, y, 4, 2), glow);
		LogicalSurface->Fill_Rect(cliprect, Rect(x, y - 1, 2, 4), glow);
		LogicalSurface->Fill_Rect(cliprect, Rect(x, y, 2, 2), DSurface::Build_Hicolor_Pixel(red, green, blue));
	};

	int const time = Frame;
	bool const steady = time % 30 < 22;
	bool const strobe = time % 40 < 2 || (time % 40 >= 5 && time % 40 < 7);
	bool const beacon = time % 24 < 6;
	int const layers = std::min((int)voxel.VoxLib->Get_Layer_Count(), voxel.MotLib->Get_Layer_Count());
	unsigned const hva_frame = (unsigned)std::max(frame, 0);

	for (int layer = 0; layer < layers; layer++) {
		VoxelLibrary::LayerInfoStruct const & info = voxel.VoxLib->Get_Layer_Info(layer, 0);
		Matrix3D const & place = voxel.MotLib->Get_Layer_Matrix(layer, hva_frame);
		Vector3 const center = voxel.VoxLib->Get_Bounding_Box_Center(layer, 0);
		Vector3 low = info.BoxCorner[0];
		Vector3 high = low;
		for (int corner = 1; corner < VOXEL_BOUNDS_COUNT; corner++) {
			Vector3 const at = info.BoxCorner[corner];
			low = Vector3(std::min(low.X, at.X), std::min(low.Y, at.Y), std::min(low.Z, at.Z));
			high = Vector3(std::max(high.X, at.X), std::max(high.Y, at.Y), std::max(high.Z, at.Z));
		}
		float const height = high.Z - low.Z;
		if (layer == 0) {
			if (beacon) put(place, Vector3(center.X, center.Y, low.Z + height * 0.92f), Vector3(0, 0, 1), 255, 40, 30);
			if (steady) put(place, Vector3(low.X, center.Y, low.Z + height * 0.33f), Vector3(-1, 0, 0), 255, 255, 255);
			continue;
		}
		// Engine positions are taken in the engine's own frame, where X runs along the engine as in level flight, so
		// the lights stay on the same spot of the engine as it turns. Voxel Y points to the carrier's left.
		bool const left = (place * center).Y > 0;
		bool const front = (place * center).X >= 0;
		float const length = high.X - low.X;
		Vector3 const side(front ? high.X - length * 0.12f : low.X + length * 0.12f, left ? high.Y : low.Y, center.Z);
		Vector3 const out(0, left ? 1.0f : -1.0f, 0);
		if (front) {
			if (steady) put(place, side, out, left ? 255 : 40, left ? 40 : 255, left ? 30 : 60);
		} else if (strobe) {
			put(place, side, out, 255, 255, 255);
		}
	}
}


void Orbital_Drop_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Flights().Remove(object);
}


void Orbital_Drop_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, DropTypeData & data) {
		s.Serialize(data.Unit);
		s.Serialize(data.Carrier);
		s.Serialize(data.Height);
		s.Serialize(data.Hang);
		s.Serialize(data.Approach);
		s.Serialize(data.Sound);
		s.Serialize(data.LandSound);
		s.Serialize(data.LeaveSound);
		s.Serialize(data.Marker);
		s.Serialize(data.Dust);
		s.Serialize(data.From);
		s.Serialize(data.Count);
		s.Serialize(data.Inside);
	});
	Flights().Serialize(stream, [](SaveStreamClass & s, DropFlight & flight) {
		s.Serialize(flight.Phase);
		s.Serialize(flight.Timer);
		s.Serialize(flight.Height);
		s.Serialize(flight.Hang);
		s.Serialize(flight.Top);
		s.Serialize(flight.Approach);
		s.Serialize(flight.TargetX);
		s.Serialize(flight.TargetY);
		s.Serialize(flight.StepX);
		s.Serialize(flight.StepY);
		s.Serialize(flight.Speed);
		s.Serialize(flight.Engine);
		s.Serialize(flight.Pitch);
		s.Serialize(flight.Roll);
		s.Serialize(flight.Dust);
		s.Serialize(flight.Marker);
		s.Serialize(flight.LandSound);
		s.Serialize(flight.LeaveSound);
		s.Serialize(flight.From);
		s.Serialize(flight.Inside);
	});
}


void Orbital_Drop_Post_Load(void)
{
	Types().Reindex();
	Flights().Reindex();
}
