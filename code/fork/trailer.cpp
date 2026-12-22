/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/trailer.h"
#include "fork/light_bridge.h"
#include "fork/rail_coupling.h"

#include "_map.h"
#include "_rules.h"
#include "_tactica.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "findmake.h"
#include "fork/fork.h"
#include "fork/railway.h"
#include "fork/rail_reverse.h"
#include "fork/footprint.h"
#include "fork/sidetable.h"
#include "fork/steered_turn.h"
#include "fork/tunnel_mouth.h"
#include "fork/wreck.h"
#include "globals.h"
#include "house.h"
#include "inline.h"
#include "matrix3d.h"
#include "savestream.h"
#include "sun.h"
#include "techtype.h"
#include "tactical.h"
#include "tube.hh"
#include "unit.h"
#include "unittype.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>


// What a vehicle type's INI sets for trailers and hitches.
struct TrailerTypeData
{
	// A trailer rests on the hitch of the vehicle in front and is pulled instead of driving, and the player cannot order it to move.
	bool IsTrailer = false;

	// A vehicle of this type that leaves a factory comes out pulling a trailer of this type.
	UnitTypeClass * TrailerType = nullptr;

	// Leptons behind the vehicle's centre where its trailer couples.
	int HitchOffset = 0;

	// Leptons ahead of the trailer's centre where it rests on the vehicle pulling it; 0 keeps the distance it was coupled at.
	int KingpinOffset = 0;

	CouplingType Coupling = COUPLING_KINGPIN;

	// Largest bend against the vehicle pulling it, in 1/256ths of a turn; -1 keeps the engine's default.
	int MaxBend = -1;

	// Mask of CouplingType values; -1 when the INI names no hitch, so the vehicle carries the one its trailer type needs.
	int Hitches = -1;

	// The only vehicle types that may couple a trailer of this type; empty lets any vehicle with the matching hitch couple it.
	std::vector<UnitTypeClass *> TowedBy;

	// The only trailer types a vehicle of this type may couple; empty lets it couple any trailer its hitches fit.
	std::vector<UnitTypeClass *> TowsOnly;
};


// What a vehicle keeps between frames while it pulls or couples trailers. It is not saved.
struct TrailerUnitData
{
	// The path of the vehicle's hitch while a trailer built with it waits off the map, newest point last.
	std::vector<Coord> TrailPoints;

	// A trailer's distance from its centre to the hitch of the vehicle in front.
	int Gap = 0;

	// The trailer the vehicle is on its way to couple under a hitch order.
	UnitClass * HitchTarget = nullptr;

	// The trailer in the vehicle's line that a deploy order leaves standing; none drops the first trailer.
	UnitClass * UnhitchTarget = nullptr;
};


static SideTable<TrailerTypeData> & Types(void)
{
	static SideTable<TrailerTypeData> * table = new SideTable<TrailerTypeData>;
	return(*table);
}


static SideTable<TrailerUnitData> & Units_Data(void)
{
	static SideTable<TrailerUnitData> * table = new SideTable<TrailerUnitData>;
	return(*table);
}


static TrailerTypeData const & Type_Data(UnitTypeClass const * type)
{
	static TrailerTypeData const _none;
	TrailerTypeData const * data = Types().Find(type);
	return(data != nullptr ? *data : _none);
}


static TrailerUnitData & Unit_Data(UnitClass const * unit)
{
	return(Units_Data().Fetch(unit));
}


// A wreck is coupled on a tow hook like a full trailer.
static TrailerTypeData const & Trailer_Data(UnitClass const * unit)
{
	static TrailerTypeData const _wreck = [] {
		TrailerTypeData data;
		data.IsTrailer = true;
		data.Coupling = COUPLING_DRAWBAR;
		return(data);
	}();
	return(Is_Wreck(unit) ? _wreck : Type_Data(unit->Class));
}


/// <summary>
/// Returns whether the unit is a trailer: one of a trailer type, or a wreck.
/// </summary>
bool Is_Trailer(UnitClass const * unit)
{
	return(unit != nullptr && Trailer_Data(unit).IsTrailer);
}


/// <summary>
/// Is this a pulled trailer or a reversing engine running under a cliff, inside a tunnel? The game does not draw a
/// vehicle in a tunnel, so neither of them is drawn there.
/// </summary>
bool Is_Trailer_In_Tunnel(UnitClass const * unit)
{
	if (unit == nullptr || (!unit->Is_Pulled_Trailer() && !Rail_Reverse_Holds_Drive(unit)) || unit->IsOnBridge || unit->IsInLimbo) {
		return(false);
	}
	return(Map.Get_Height_GL(unit->PositionCoord) > unit->PositionCoord.Z + LEVEL_LEPTON_H);
}


bool Is_Trailer_Type(UnitTypeClass const * type)
{
	return(Type_Data(type).IsTrailer);
}


/// <summary>
/// Returns the hitches a vehicle of this type carries, as a mask of CouplingType values.
/// A type whose INI names neither Ext.FifthWheel= nor Ext.TowHook= carries the hitch its Ext.TruckTrailer= type needs.
/// </summary>
int Hitch_Couplings(UnitTypeClass const * type)
{
	TrailerTypeData const & data = Type_Data(type);
	int const hitches = data.Hitches >= 0 ? data.Hitches
		: data.TrailerType != nullptr ? Type_Data(data.TrailerType).Coupling : COUPLING_NONE;
	return(Railway_Enabled() ? hitches : hitches & ~COUPLING_RAIL);
}


// Ext.HitchCursor=Universal in the settings file's [Options] section keeps one cursor for every coupling;
// the file is read once, so a change takes effect at the next start.
static bool Separate_Coupling_Cursors(void)
{
	static bool const separate = stricmp(ConfigINI.Get_String("Options", FORK_INI_KEY("HitchCursor"), "Separate").c_str(), "Universal") != 0;
	return(separate);
}


/// <summary>
/// Returns the cursor for hitching the trailer given: one for a semitrailer and one for a full trailer,
/// or the universal hitch cursor under Ext.HitchCursor=Universal.
/// </summary>
MouseType Hitch_Mouse(ObjectClass const * trailer)
{
	UnitClass const * unit = dynamic_cast<UnitClass const *>(trailer);
	if (!Separate_Coupling_Cursors() || unit == nullptr || !Is_Trailer(unit)) {
		return(MOUSE_HITCH);
	}
	return(Trailer_Data(unit).Coupling == COUPLING_DRAWBAR ? MOUSE_HITCH_DRAWBAR : MOUSE_HITCH_KINGPIN);
}


/// <summary>
/// Returns the cursor shown over a trailer whose coupling the selected vehicle cannot take:
/// the semitrailer or full-trailer hitch cursor crossed out, under either Ext.HitchCursor= setting.
/// </summary>
MouseType No_Hitch_Mouse(ObjectClass const * trailer)
{
	UnitClass const * unit = dynamic_cast<UnitClass const *>(trailer);
	return(unit != nullptr && Trailer_Data(unit).Coupling == COUPLING_DRAWBAR ? MOUSE_NO_HITCH_DRAWBAR : MOUSE_NO_HITCH_KINGPIN);
}


/// <summary>
/// Returns the deploy cursor for the object given. A pulled trailer, or a vehicle whose deploy drops
/// its trailers, gets the unhitch cursor for that trailer's coupling; anything else, or any object
/// under Ext.HitchCursor=Universal, gets the original deploy cursor.
/// </summary>
MouseType Unhitch_Mouse(ObjectClass const * object)
{
	UnitClass const * unit = dynamic_cast<UnitClass const *>(object);
	if (unit != nullptr && !unit->Is_Pulled_Trailer()) {
		unit = unit->Can_Unhitch() ? unit->FollowingMe : nullptr;
	}
	if (!Separate_Coupling_Cursors() || unit == nullptr || !Is_Trailer(unit)) {
		return(MOUSE_DEPLOY);
	}
	return(Trailer_Data(unit).Coupling == COUPLING_DRAWBAR ? MOUSE_UNHITCH_DRAWBAR : MOUSE_UNHITCH_KINGPIN);
}


/// <summary>
/// Makes a trailer take its distance to the next vehicle that couples it afresh.
/// </summary>
void Clear_Trailer_Gap(UnitClass const * unit)
{
	TrailerUnitData * data = Units_Data().Find(unit);
	if (data != nullptr) {
		data->Gap = 0;
	}
}


/// <summary>
/// Returns whether the object is a trailer on the map that no vehicle pulls and that the mover is not
/// coupling. Such a trailer cannot get out of the way, so the mover treats its cells as blocked.
/// </summary>
bool Is_Parked_Trailer_For(ObjectClass const * object, UnitClass const * mover)
{
	if (object == NULL || object->RTTI != RTTI_UNIT) {
		return(false);
	}
	UnitClass const * trailer = (UnitClass const *)object;
	if (!Is_Trailer(trailer) || trailer->IsFollowing || trailer->IsInLimbo) {
		return(false);
	}
	return(mover == NULL || Hitch_Target(mover) != trailer);
}


UnitClass * Hitch_Target(UnitClass const * unit)
{
	TrailerUnitData const * data = Units_Data().Find(unit);
	return(data != nullptr ? data->HitchTarget : nullptr);
}


void Set_Hitch_Target(UnitClass const * unit, UnitClass * trailer)
{
	if (trailer == nullptr) {
		TrailerUnitData * data = Units_Data().Find(unit);
		if (data != nullptr) {
			data->HitchTarget = nullptr;
		}
		return;
	}
	Unit_Data(unit).HitchTarget = trailer;
}


static UnitClass * Puller_Of(UnitClass const * unit)
{
	for (int index = 0; index < Units.Count(); index++) {
		if (Units[index]->FollowingMe == unit) {
			return(Units[index]);
		}
	}
	return(NULL);
}


/// <summary>
/// Takes a vehicle that is about to be removed without being destroyed (sold, sunk, deployed, gone off the map)
/// out of its line. The first trailer it pulled stands free and can be coupled again; a trailer that was still
/// waiting to appear is removed with it. A train that pulls no trailer keeps the engine's own handling.
/// </summary>
void Trailer_Leave_Line(UnitClass * unit)
{
	if (unit->IsFollowing) {
		UnitClass * const puller = Puller_Of(unit);
		if (puller != NULL && (Is_Trailer(unit) || Is_Trailer(puller))) {
			puller->FollowingMe = NULL;
			unit->IsFollowing = false;
		}
	}
	UnitClass * trailer = unit->FollowingMe;
	if (trailer == NULL || !Is_Trailer(trailer)) {
		return;
	}
	unit->FollowingMe = NULL;
	if (!trailer->IsInLimbo) {
		trailer->IsFollowing = false;
		Clear_Trailer_Gap(trailer);
	}
	for (int guard = 0; trailer != NULL && guard < Units.Count(); guard++) {
		UnitClass * const next = trailer->FollowingMe != trailer ? trailer->FollowingMe : NULL;
		if (!Is_Trailer(trailer)) {
			break;
		}
		if (trailer->IsInLimbo) {
			trailer->IsFollowing = false;
			trailer->FollowingMe = NULL;
			trailer->Delete_Me();
		} else {
			trailer->Path[0] = FACING_NONE;
			trailer->Assign_Destination(NULL);
		}
		trailer = next;
	}
}


static bool Has_Plain_Voxel_Body(UnitClass const * unit)
{
	UnitTypeClass const * type = unit->Class;
	if (!type->IsVoxel || type->Voxel.VoxLib == NULL) {
		return(false);
	}
	if (type->IsTurretEquipped && type->AuxVoxel.VoxLib != NULL || type->AuxVoxel2.VoxLib != NULL && type->AuxVoxel2.MotLib != NULL) {
		return(false);
	}
	return(!unit->IsInLimbo && unit->CurrentTube == TUBE_NONE);
}


/// <summary>
/// Returns whether this vehicle draws the bodies of the trailers it pulls this frame, which
/// it does when it is itself drawn on the tactical map from a voxel model without a turret.
/// </summary>
bool UnitClass::Draws_Trailers(void) const
{
	if (!Has_Plain_Voxel_Body(this) || Is_Pulled_Trailer() || Is_Hidden_In_Factory()) {
		return(false);
	}
	// Each vehicle cut at a tunnel mouth needs its own cut, so none of the train is drawn together there.
	if (CurrentTube != TUBE_NONE || Tunnel_Mouth_Cuts(this)) {
		return(false);
	}
	for (UnitClass const * trailer = FollowingMe; trailer != NULL && trailer->Is_Pulled_Trailer(); trailer = trailer->FollowingMe) {
		if (Is_Trailer_In_Tunnel(trailer) || Tunnel_Mouth_Cuts(trailer)) {
			return(false);
		}
	}
	if (Visual_Character() == VISUAL_HIDDEN || IsDumping) {
		return(false);
	}
	Point2D pixel;
	return(TacticalMap->Coord_To_Pixel(Render_Coord(), pixel));
}


/// <summary>
/// Fills the list with the trailers whose bodies this vehicle draws together with its own,
/// nearest first, and returns how many there are.
/// </summary>
int UnitClass::Drawn_Trailers(UnitClass const ** list, int max) const
{
	if (!Draws_Trailers()) {
		return(0);
	}
	int count = 0;
	for (UnitClass const * trailer = FollowingMe; trailer != NULL && count < max; trailer = trailer->FollowingMe) {
		if (!trailer->Is_Pulled_Trailer() || !Has_Plain_Voxel_Body(trailer)) {
			break;
		}
		list[count++] = trailer;
	}
	return(count);
}


/// <summary>
/// Returns whether the vehicle pulling this trailer draws its body and shadow this frame,
/// so that the two models overlap correctly where the trailer rests on the hitch.
/// </summary>
bool UnitClass::Is_Drawn_By_Leader(void) const
{
	if (!Is_Pulled_Trailer() || !Has_Plain_Voxel_Body(this)) {
		return(false);
	}
	UnitClass const * puller = this;
	for (int link = 0; link < MAX_DRAWN_TRAILERS; link++) {
		puller = Puller_Of(puller);
		if (puller == NULL) {
			return(false);
		}
		if (!puller->Is_Pulled_Trailer()) {
			return(puller->Draws_Trailers());
		}
		if (!Has_Plain_Voxel_Body(puller)) {
			return(false);
		}
	}
	return(false);
}


// Returns true when unit is one of the trailers pulled, directly or through other trailers, by leader.
void Trailer_Exact_Facing(UnitClass const * unit, Matrix3D & matrix)
{
	if (unit != NULL && Is_Trailer(unit)) {
		DirType const facing = unit->PrimaryFacing.Current();
		matrix.Rotate_Z(float(facing.As_Radian() - facing.As_Radian32()));
	}
}


bool Is_Trailer_Of(UnitClass const * unit, UnitClass const * leader)
{
	UnitClass const * trailer = leader->FollowingMe;
	for (int link = 0; trailer != NULL && link < CONQUER_PATH_MAX; link++) {
		if (!Is_Trailer(trailer)) {
			return(false);
		}
		if (trailer == unit) {
			return(true);
		}
		if (trailer == trailer->FollowingMe) {
			return(false);
		}
		trailer = trailer->FollowingMe;
	}
	return(false);
}


/// <summary>
/// Is this vehicle a trailer linked behind another vehicle?
/// Such a trailer is pulled on its leader's hitch and takes no orders of its own.
/// </summary>
bool UnitClass::Is_Pulled_Trailer(void) const
{
	return(Is_Trailer(this) && IsFollowing);
}


static int Ground_Distance(Coord const & from, Coord const & to)
{
	return(Coord(to.X - from.X, to.Y - from.Y, 0).Length());
}


// Finds the spot the given ground distance back from the newest trail point. Returns the index of
// the oldest trail point still needed; a trail shorter than the distance yields its oldest point.
static size_t Trail_Spot(std::vector<Coord> const & trail, int distance, Coord & spot)
{
	int remaining = distance;
	for (size_t index = trail.size() - 1; index > 0; index--) {
		Coord const & front = trail[index];
		Coord const & back = trail[index - 1];
		int length = Ground_Distance(back, front);
		if (length >= remaining && length > 0) {
			spot = Coord(
				front.X + (back.X - front.X) * remaining / length,
				front.Y + (back.Y - front.Y) * remaining / length,
				front.Z + (back.Z - front.Z) * remaining / length);
			return(index - 1);
		}
		remaining -= length;
	}
	spot = trail.front();
	return(0);
}


static constexpr int MAX_TRAILERS = 8;

// Leptons per frame that a coupled trailer slides while it settles onto its kingpin distance.
static constexpr int HITCH_SLIDE_STEP = 8;

// Largest angle, in 1/256ths of a turn, between a trailer and the vehicle pulling it, for a trailer
// type without MaxBend=. Beyond it the trailer swings round with the vehicle instead.
static constexpr int MAX_TRAILER_BEND = 48;

// Leptons per frame that a vehicle backs up while it couples a trailer.
static constexpr int HITCH_REVERSE_STEP = 5;

// Farthest a vehicle may stop from a trailer's kingpin and still back onto it.
static constexpr int HITCH_REACH = 2 * CELL_LEPTON_W;


static int Trail_Length(std::vector<Coord> const & trail)
{
	int length = 0;
	for (size_t index = 1; index < trail.size(); index++) {
		length += Ground_Distance(trail[index - 1], trail[index]);
	}
	return(length);
}


static int Kingpin_Distance(UnitClass const * trailer)
{
	TrailerTypeData const & data = Trailer_Data(trailer);
	return(data.KingpinOffset > 0 ? data.KingpinOffset : CELL_LEPTON_W);
}


/// <summary>
/// Returns the distance from a vehicle's centre to the centre of the first trailer it pulls when the
/// two stand in a straight line, or 0 when it pulls no trailer.
/// </summary>
int Coupled_Length(UnitClass const * leader)
{
	if (leader == nullptr || leader->FollowingMe == nullptr) {
		return(0);
	}
	return(Type_Data(leader->Class).HitchOffset + Kingpin_Distance(leader->FollowingMe));
}


/// <summary>
/// Returns the direction a vehicle pulling a trailer curves into after one cell straight on, when its path asks it to
/// face another way: 45 degrees toward the wanted direction, so it turns along an arc instead of on the spot.
/// It returns FACING_NONE when the vehicle pulls nothing, already faces the wanted way, lies closer to its destination
/// than Ext.SteerMinDistance= (3 cells unless set), or cannot enter the cell straight ahead.
/// </summary>
FacingType Trailer_Arc_Facing(FootClass * object, FacingType wanted, Coord const & destination)
{
	UnitClass * unit = dynamic_cast<UnitClass *>(object);
	if (unit == nullptr || unit->FollowingMe == nullptr || !Is_Trailer(unit->FollowingMe)) {
		return(FACING_NONE);
	}
	// A trailer swings out too far behind a 90-degree curve, so its puller turns 45 degrees a cell.
	return(Steer_Arc_Facing(unit, wanted, destination, Steer_Min_Distance(unit->Class), 1));
}


/// <summary>
/// Returns whether the unit is a trailer that runs on the track behind the vehicle in front (Ext.Coupling=Rail).
/// </summary>
bool Is_Rail_Car(UnitClass const * unit)
{
	return(unit != nullptr && Is_Trailer(unit) && Trailer_Data(unit).Coupling == COUPLING_RAIL);
}


/// <summary>
/// Returns the distance along the track from a rail car's centre to the hitch of the vehicle in front.
/// </summary>
int Rail_Car_Gap(UnitClass const * car)
{
	return(Kingpin_Distance(car));
}


/// <summary>
/// Returns how far behind the vehicle's centre its trailer couples.
/// </summary>
int Hitch_Offset(UnitClass const * unit)
{
	return(Type_Data(unit->Class).HitchOffset);
}


/// <summary>
/// Replaces the hitch path that the vehicle's rail car follows; the points run from behind the car to the hitch.
/// </summary>
void Set_Rail_Trail(UnitClass const * lead, std::vector<Coord> const & points)
{
	Unit_Data(lead).TrailPoints = points;
}


void Couple_Trailer(UnitClass * lead, UnitClass * trailer)
{
	lead->FollowingMe = trailer;
	Unit_Data(lead).TrailPoints.clear();
	trailer->IsFollowing = true;
	Unit_Data(trailer).Gap = 0;
}


/// <summary>
/// Returns the point where this vehicle's trailer is coupled: HitchOffset behind the middle of its body as
/// drawn, which for a vehicle with Ext.Footprint= may lie off its centre.
/// </summary>
Coord UnitClass::Hitch_Coord(void) const
{
	Coord const body = PositionCoord + Footprint_Render_Offset(this);
	if (Type_Data(Class).HitchOffset == 0) {
		return(body);
	}
	return(Move_Coord(body, PrimaryFacing.Current().Right_180(), Type_Data(Class).HitchOffset));
}


// Farthest, in cells, that a trailer's body is taken to reach from its centre.
static constexpr int TRAILER_BODY_CELLS = 2;

// Leptons between the points tested along a trailer's body.
static constexpr int TRAILER_BODY_STEP = 32;


/// <summary>
/// Returns a trailer whose body lies over the cell while its centre is in another cell, or NULL when none does.
/// A body runs the trailer's kingpin distance, capped at two cells, ahead of and behind its centre.
/// Trailers that mover pulls, or is backing under to couple, are not returned.
/// </summary>
UnitClass const * UnitClass::Trailer_Over_Cell(CellClass const * cellptr, bool bridge, ObjectClass const * mover)
{
	Cell const target = cellptr->CellID;
	UnitClass const * vehicle = (mover != NULL && mover->RTTI == RTTI_UNIT) ? (UnitClass const *)mover : NULL;

	for (int y = -TRAILER_BODY_CELLS; y <= TRAILER_BODY_CELLS; y++) {
		for (int x = -TRAILER_BODY_CELLS; x <= TRAILER_BODY_CELLS; x++) {
			if (x == 0 && y == 0) {
				continue;
			}
			for (ObjectClass const * obj = Map[target + Cell(x, y)].Cell_Occupier(bridge); obj != NULL; obj = obj->Next) {
				if (obj == mover || obj->RTTI != RTTI_UNIT) {
					continue;
				}
				UnitClass const * trailer = (UnitClass const *)obj;
				if (!Is_Trailer(trailer) || trailer->IsInLimbo) {
					continue;
				}
				if (vehicle != NULL && (Is_Trailer_Of(trailer, vehicle) || (vehicle->Is_Hitching() && Hitch_Target(vehicle) == trailer))) {
					continue;
				}

				int const half = std::min(Kingpin_Distance(trailer), TRAILER_BODY_CELLS * CELL_LEPTON_W);
				DirType const facing = trailer->PrimaryFacing.Current();
				Coord const front = Move_Coord(trailer->PositionCoord, facing, half);
				for (int along = 0; along <= 2 * half; along += TRAILER_BODY_STEP) {
					if (Move_Coord(front, facing.Right_180(), along).As_Cell() == target) {
						return(trailer);
					}
				}
			}
		}
	}
	return(NULL);
}


/// <summary>
/// Gives a vehicle that has just left a factory the trailers its type calls for.
/// Each trailer stays off the map until the vehicle in front has pulled ahead by the trailer's
/// kingpin distance, and then rests on it. A vehicle that already has a follower gets no trailer.
/// </summary>
void UnitClass::Hitch_Trailers(void)
{
	UnitClass * lead = this;
	for (int link = 0; link < MAX_TRAILERS && Type_Data(lead->Class).TrailerType != NULL && lead->FollowingMe == NULL; link++) {
		UnitTypeClass * type = Type_Data(lead->Class).TrailerType;
		if (!Railway_Enabled() && Type_Data(type).Coupling == COUPLING_RAIL) {
			return;
		}
		UnitClass * trailer = (UnitClass *)type->Create_One_Of(House);
		if (trailer == NULL) {
			return;
		}
		lead->FollowingMe = trailer;
		Unit_Data(lead).TrailPoints.clear();
		trailer->IsFollowing = true;
		Unit_Data(trailer).Gap = Kingpin_Distance(trailer);
		lead = trailer;
	}
}


/// <summary>
/// Returns the vehicle at the front of this vehicle's line, or this vehicle when nothing pulls it.
/// </summary>
UnitClass * UnitClass::Line_Head(void)
{
	UnitClass * head = this;
	for (int link = 0; link < CONQUER_PATH_MAX && head->IsFollowing; link++) {
		UnitClass * puller = NULL;
		for (int index = 0; index < Units.Count(); index++) {
			if (Units[index]->FollowingMe == head) {
				puller = Units[index];
				break;
			}
		}
		if (puller == NULL || puller == this) {
			break;
		}
		head = puller;
	}
	return(head);
}


/// <summary>
/// Sends this vehicle straight ahead far enough to pull its whole line of trailers clear of
/// the cells they stand on, so the trailers do not swing sideways while making room.
/// Returns false, and gives no order, when the threat lies ahead or no cell ahead can be reached.
/// </summary>
bool UnitClass::Drive_Line_Ahead(Coord const & threat)
{
	Dir256 const facing = PrimaryFacing.Current().As_Dir256();
	if (threat != COORD_NONE && Ground_Distance(threat, PositionCoord) > 0) {
		int const turn = (signed char)(::Direction(threat, PositionCoord).As_Dir256() - facing);
		if (std::abs(turn) > 64) {
			return(false);
		}
	}

	int cells = 1;
	for (UnitClass const * trailer = FollowingMe; trailer != NULL && cells <= MAX_TRAILERS; trailer = trailer->FollowingMe) {
		cells++;
	}
	Cell ahead = Get_Cell();
	for (int step = 0; step < cells; step++) {
		ahead = Adjacent_Cell(ahead, facing);
	}
	if (!Map.In_Local_Radar(ahead)) {
		return(false);
	}
	Cell const spot = Map.Nearby_Location(ahead, Class->Speed, -1, MZONE_NORMAL, IsOnBridge, Point2D(1,1), false, true);
	if (spot == CELL_NONE || spot == Get_Cell()) {
		return(false);
	}
	Assign_Mission(MISSION_MOVE);
	Assign_Destination(&Map[spot]);
	return(true);
}


/// <summary>
/// Returns whether deploying this vehicle drops the trailers it pulls. It must lead its line,
/// have no other deploy action, and its first trailer must already be on the map.
/// </summary>
bool UnitClass::Can_Unhitch(void) const
{
	if (FollowingMe == NULL || !FollowingMe->Is_Pulled_Trailer() || FollowingMe->IsInLimbo || Is_Pulled_Trailer()) {
		return(false);
	}
	return(Class->DeploysInto == NULL && Class->Max_Passengers() == 0 && !Class->IsMobileEMP);
}


/// <summary>
/// Leaves trailers of this vehicle's line standing where they are: from the trailer a deploy order
/// named, or from the first trailer when the order named none. Trailers behind it stay coupled to it.
/// </summary>
void UnitClass::Unhitch_Trailers(void)
{
	UnitClass * lead = this;
	TrailerUnitData * data = Units_Data().Find(this);
	if (data != nullptr) {
		UnitClass * const target = data->UnhitchTarget;
		data->UnhitchTarget = nullptr;
		if (target != nullptr && Is_Trailer_Of(target, this)) {
			while (lead->FollowingMe != target) {
				lead = lead->FollowingMe;
			}
		}
	}

	UnitClass * trailer = lead->FollowingMe;
	lead->FollowingMe = NULL;
	Unit_Data(lead).TrailPoints.clear();
	if (trailer != NULL) {
		trailer->IsFollowing = false;
		trailer->Assign_Destination(NULL);
	}
}


/// <summary>
/// Returns whether deploying this vehicle can leave the given trailer of its line, and those behind it, standing.
/// </summary>
bool UnitClass::Can_Unhitch_At(UnitClass const * trailer) const
{
	return(trailer != NULL && Can_Unhitch() && Is_Trailer_Of(trailer, this) && !trailer->IsInLimbo);
}


/// <summary>
/// Records the trailer a deploy order names for the vehicle and returns true when the destination
/// is such a trailer, which the vehicle must not drive to. Any other destination clears the record.
/// </summary>
bool Take_Unhitch_Order(UnitClass * unit, AbstractClass * destination)
{
	UnitClass * const trailer = dynamic_cast<UnitClass *>(destination);
	bool const named = trailer != nullptr && unit->Can_Unhitch_At(trailer);
	if (named) {
		Unit_Data(unit).UnhitchTarget = trailer;
	} else if (TrailerUnitData * data = Units_Data().Find(unit)) {
		data->UnhitchTarget = nullptr;
	}
	return(named);
}


static bool Free_To_Hitch(UnitClass const * vehicle, UnitClass const * trailer)
{
	if (trailer == NULL || trailer == vehicle || vehicle->FollowingMe != NULL || vehicle->IsFollowing) {
		return(false);
	}
	if (Is_Wreck(trailer) && !Tows_Wrecks(vehicle->Class)) {
		return(false);
	}
	return(Is_Trailer(trailer) && !trailer->IsFollowing && trailer->IsActive && !trailer->IsInLimbo && trailer->Strength > 0);
}


static bool Hitch_Fits(UnitClass const * vehicle, UnitClass const * trailer)
{
	TrailerTypeData const & data = Trailer_Data(trailer);
	if ((Hitch_Couplings(vehicle->Class) & data.Coupling) == 0) {
		return(false);
	}
	if (!data.TowedBy.empty() && std::find(data.TowedBy.begin(), data.TowedBy.end(), vehicle->Class) == data.TowedBy.end()) {
		return(false);
	}
	std::vector<UnitTypeClass *> const & only = Type_Data(vehicle->Class).TowsOnly;
	return(only.empty() || std::find(only.begin(), only.end(), trailer->Class) != only.end());
}


/// <summary>
/// Returns whether this vehicle may couple the given trailer: the vehicle carries the hitch the
/// trailer's coupling needs (a fifth wheel for a semitrailer, a tow hook for a drawbar trailer),
/// its type is on the trailer's Ext.TowedBy= list when the trailer has one, the trailer's type is on
/// the vehicle's Ext.TowsOnly= list when the vehicle has one, it pulls nothing and
/// is not pulled, and the trailer stands free on the map. A free trailer of any house may be
/// coupled; coupling makes it this vehicle's house's.
/// </summary>
bool UnitClass::Can_Hitch(UnitClass const * trailer) const
{
	return(Free_To_Hitch(this, trailer) && Hitch_Fits(this, trailer));
}


/// <summary>
/// Returns whether this vehicle carries a hitch and would couple the given trailer if that hitch
/// matched the trailer's coupling and the Ext.TowedBy= and Ext.TowsOnly= lists allowed the pair.
/// </summary>
bool UnitClass::Lacks_Hitch_For(UnitClass const * trailer) const
{
	return(Hitch_Couplings(Class) != 0 && Free_To_Hitch(this, trailer) && !Hitch_Fits(this, trailer));
}


/// <summary>
/// Returns where this vehicle's centre must stand, facing the way the trailer faces, so that
/// its hitch rests on the trailer's kingpin.
/// </summary>
Coord UnitClass::Hitch_Spot(UnitClass const * trailer) const
{
	DirType const face = trailer->PrimaryFacing.Current();
	Coord const kingpin = Move_Coord(trailer->PositionCoord, face, Kingpin_Distance(trailer));
	return(Move_Coord(kingpin, face, Type_Data(Class).HitchOffset) - Footprint_Render_Offset(this));
}


/// <summary>
/// Returns the cell a vehicle drives to before it turns and backs onto the given trailer:
/// the cell whose centre lies up to one cell ahead of where its centre stands when coupled.
/// </summary>
Cell UnitClass::Hitch_Approach_Cell(UnitClass const * trailer) const
{
	return(Move_Coord(Hitch_Spot(trailer), trailer->PrimaryFacing.Current(), CELL_LEPTON_W / 2).As_Cell());
}


/// <summary>
/// Returns whether this vehicle is carrying out a hitch order whose trailer still exists.
/// </summary>
bool UnitClass::Is_Hitching(void) const
{
	return(Mission == MISSION_HITCH && Hitch_Target(this) != NULL);
}


/// <summary>
/// Couples the trailer named by the player's hitch order. The vehicle drives to the cell ahead of
/// the trailer, turns the way the trailer faces and backs onto the trailer's kingpin. Where another
/// object blocks the last stretch, it couples where it stands and the trailer closes the gap. It
/// goes back to its idle mission when the trailer can no longer be coupled or the vehicle stops
/// more than two cells from the kingpin.
/// </summary>
int UnitClass::Do_MISSION_HITCH(void)
{
	int const delay = Current_Mission_Control().Normal_Delay();
	UnitClass * trailer = Hitch_Target(this);
	if (!Can_Hitch(trailer)) {
		Set_Hitch_Target(this, NULL);
		Assign_Destination(NULL);
		Enter_Idle_Mode();
		return(delay);
	}

	DirType const face = trailer->PrimaryFacing.Current();
	Coord const spot = Hitch_Spot(trailer);

	switch (Status) {
		case 0:
			if (NavCom == NULL) {
				Assign_Destination(&Map[Hitch_Approach_Cell(trailer)]);
			}
			Status = 1;
			return(1);

		case 1:
			if (NavCom != NULL || Locomotion->Is_Moving() || Locomotion->Is_Moving_Now()) {
				return(1);
			}
			if (Ground_Distance(PositionCoord, spot) > HITCH_REACH) {
				Set_Hitch_Target(this, NULL);
				Enter_Idle_Mode();
				return(delay);
			}
			Status = 2;
			return(1);

		case 2:
			if (PrimaryFacing.Is_Rotating()) {
				return(1);
			}
			if (std::abs((signed char)(PrimaryFacing.Current().As_Dir256() - face.As_Dir256())) > 1) {
				Locomotion->Do_Turn(face);
				return(1);
			}
			Status = 3;
			return(1);

		default:
			break;
	}

	int const left = Ground_Distance(PositionCoord, spot);
	if (left > 0) {
		Coord next = spot;
		if (left > HITCH_REVERSE_STEP) {
			next = PositionCoord;
			next.X += (spot.X - PositionCoord.X) * HITCH_REVERSE_STEP / left;
			next.Y += (spot.Y - PositionCoord.Y) * HITCH_REVERSE_STEP / left;
		}
		next.Z = Map.Get_Height_GL(next);

		bool blocked = false;
		if (next.As_Cell() != PositionCoord.As_Cell()) {
			if (Can_Enter_Cell(&Map[next.As_Cell()]) != MOVE_OK) {
				blocked = true;
			} else {
				Mark(MARK_UP);
				PositionCoord = next;
				Mark(MARK_DOWN);
			}
		} else {
			PositionCoord = next;
		}
		if (!blocked && left > HITCH_REVERSE_STEP) {
			return(1);
		}
	}

	if (trailer->House != House) {
		trailer->Captured(House);
	}
	FollowingMe = trailer;
	Unit_Data(this).TrailPoints.clear();
	trailer->IsFollowing = true;
	int const reach = Ground_Distance(trailer->PositionCoord, Hitch_Coord());
	Unit_Data(trailer).Gap = reach > 0 ? reach : Kingpin_Distance(trailer);
	Set_Hitch_Target(this, NULL);
	Enter_Idle_Mode();
	return(delay);
}


/// <summary>
/// Takes the rail cars of an engine that leaves the map along with it, so they do not stay behind at the edge.
/// </summary>
void Rail_Cars_Leave_Map(FootClass * foot)
{
	UnitClass * engine = dynamic_cast<UnitClass *>(foot);
	if (engine == nullptr) {
		return;
	}
	UnitClass * car = engine->FollowingMe;
	for (int link = 0; link < CONQUER_PATH_MAX && car != nullptr && car != engine && Is_Rail_Car(car); link++) {
		UnitClass * next = car->FollowingMe;
		car->Delete_Me();
		car = next;
	}
}


// The height of a rail car at a spot of its hitch path: the ground's, for the path has the height of the vehicle in
// front, which on a slope is not that of the car. On a bridge deck and in a tunnel the car keeps the path's height.
static int Rail_Car_Height(Coord const & spot)
{
	CellClass const & cell = Map[spot.As_Cell()];
	int const ground = Map.Get_Height_GL(spot);
	int const above = spot.Z - ground;
	if (above < -LEVEL_LEPTON_H || (above > LEVEL_LEPTON_H && (cell.IsUnderBridge || Light_Bridge_Up_On_Deck(cell, above)))) {
		return(spot.Z);
	}
	return(ground);
}


/// <summary>
/// Pulls the trailers behind this vehicle like semitrailers on their couplings.
/// Each trailer rests its kingpin on the hitch of the vehicle in front and swings in behind it
/// as that vehicle drives, so it cuts corners and does not move while that vehicle turns in place.
/// Call it only for the vehicle at the head of the line, also while that vehicle travels through a tunnel.
/// </summary>
void UnitClass::Drag_Trailers(void)
{
	UnitClass * lead = this;
	for (int link = 0; link < CONQUER_PATH_MAX; link++) {
		UnitClass * trailer = lead->FollowingMe;
		if (trailer == NULL || trailer == lead || !Is_Trailer(trailer) || !trailer->IsActive || lead->IsInLimbo) {
			return;
		}

		TrailerUnitData & lead_data = Unit_Data(lead);
		TrailerUnitData & trailer_data = Unit_Data(trailer);
		TrailerTypeData const & trailer_type = Trailer_Data(trailer);

		// A trailer built with its leader waits off the map until the hitch has moved its kingpin distance.
		bool const waiting = trailer->IsInLimbo;
		if (waiting && trailer_data.Gap <= 0) {
			trailer_data.Gap = Kingpin_Distance(trailer);
		}

		Coord const hitch = lead->Hitch_Coord();

		if (waiting) {
			if (lead_data.TrailPoints.empty() || lead_data.TrailPoints.back() != hitch) {
				lead_data.TrailPoints.push_back(hitch);
			}
			if (Trail_Length(lead_data.TrailPoints) < trailer_data.Gap) {
				return;
			}
			Coord spot;
			Trail_Spot(lead_data.TrailPoints, trailer_data.Gap, spot);
			Dir256 const dir = Ground_Distance(spot, hitch) > 0 ? ::Direction(spot, hitch).As_Dir256() : lead->PrimaryFacing.Current().As_Dir256();
			ScenarioInit++;
			bool const placed = trailer->Unlimbo(spot, dir);
			ScenarioInit--;
			if (!placed) {
				return;
			}
			lead_data.TrailPoints.clear();
		} else if (trailer_type.Coupling == COUPLING_RAIL) {
			Coord spot;
			DirType facing = trailer->PrimaryFacing.Current();
			if (Rail_Coupling_Place(lead_data.TrailPoints, hitch, trailer->PositionCoord, Kingpin_Distance(trailer), spot, facing)) {
				spot.Z = Rail_Car_Height(spot);
				if (spot.As_Cell() != trailer->PositionCoord.As_Cell()) {
					trailer->Mark(MARK_UP);
					trailer->PositionCoord = spot;
					trailer->Mark(MARK_DOWN);
				} else {
					bool down = trailer->IsDown;
					trailer->IsDown = false;
					trailer->PositionCoord = spot;
					trailer->IsDown = down;
				}
			}
			trailer->PrimaryFacing.Set(facing);
		} else {
			int const reach = Ground_Distance(trailer->PositionCoord, hitch);
			if (trailer_data.Gap <= 0) {
				trailer_data.Gap = trailer_type.KingpinOffset > 0 ? trailer_type.KingpinOffset : reach;
				if (trailer_data.Gap <= 0) {
					trailer_data.Gap = CELL_LEPTON_W;
				}
			}

			// A trailer coupled at another distance slides onto its kingpin distance over a few frames.
			int const kingpin = trailer_type.KingpinOffset;
			if (kingpin > 0 && trailer_data.Gap != kingpin) {
				trailer_data.Gap += std::clamp(kingpin - trailer_data.Gap, -HITCH_SLIDE_STEP, HITCH_SLIDE_STEP);
			}

			// A trailer bent past its limit is turned back to the limit about the hitch.
			int const ahead = lead->PrimaryFacing.Current().As_Dir256();
			int const line = reach > 0 ? ::Direction(trailer->PositionCoord, hitch).As_Dir256() : trailer->PrimaryFacing.Current().As_Dir256();
			int const bend = (signed char)(line - ahead);
			int const max_bend = trailer_type.MaxBend > 0 ? trailer_type.MaxBend : MAX_TRAILER_BEND;
			bool const folded = std::abs(bend) > max_bend;

			// The trailer's centre stays its kingpin distance from the hitch, on the line it already lies along.
			if (folded || std::abs(reach - trailer_data.Gap) > 1) {
				Coord spot;
				if (folded) {
					Dir256 const limit = (Dir256)(ahead + (bend > 0 ? max_bend : -max_bend));
					spot = Move_Coord(hitch, DirType(limit).Right_180(), trailer_data.Gap);
				} else if (reach > 0) {
					double const scale = (double)trailer_data.Gap / reach;
					spot = Coord(
						hitch.X + (int)std::lround((trailer->PositionCoord.X - hitch.X) * scale),
						hitch.Y + (int)std::lround((trailer->PositionCoord.Y - hitch.Y) * scale),
						hitch.Z);
				} else {
					spot = Move_Coord(hitch, trailer->PrimaryFacing.Current().Right_180(), trailer_data.Gap);
				}
				// Ground more than one level above the hitch within one coupling is the cliff over a tunnel,
				// so a trailer there runs on at the hitch's height. A trailer on a light bridge deck stays up at the hitch too.
				if (!lead->IsOnBridge && !Light_Bridge_Up_On_Deck(Map[spot], hitch.Z - Map.Get_Height_GL(spot))) {
					int const ground = Map.Get_Height_GL(spot);
					spot.Z = ground > hitch.Z + LEVEL_LEPTON_H ? hitch.Z : ground;
				}

				if (spot.As_Cell() != trailer->PositionCoord.As_Cell()) {
					trailer->Mark(MARK_UP);
					trailer->PositionCoord = spot;
					trailer->Mark(MARK_DOWN);
				} else {
					bool down = trailer->IsDown;
					trailer->IsDown = false;
					trailer->PositionCoord = spot;
					trailer->IsDown = down;
				}
				if (Ground_Distance(spot, hitch) > 0) {
					trailer->PrimaryFacing.Set(::Direction(spot, hitch));
				}
			}
		}
		lead = trailer;
	}
}


static void Read_Unit_Types(CCINIClass const & ini, char const * name, char const * key, std::vector<UnitTypeClass *> & types)
{
	if (!ini.Is_Present(name, key)) {
		return;
	}
	TypeList<TechnoTypeClass *> const list = ini.Get_TechnoType_List(name, key, TypeList<TechnoTypeClass *>());
	types.clear();
	for (int index = 0; index < list.Count(); index++) {
		if (list[index] != nullptr && list[index]->What_Am_I() == RTTI_UNITTYPE) {
			types.push_back((UnitTypeClass *)list[index]);
		}
	}
}


/// <summary>
/// Reads Ext.IsTrailer=, Ext.TruckTrailer=, Ext.HitchOffset=, Ext.KingpinOffset=, Ext.Coupling=, Ext.MaxBend=,
/// Ext.FifthWheel=, Ext.TowHook=, Ext.TowedBy= and Ext.TowsOnly=. Both lists name vehicle types; names of other kinds are ignored. A key the INI omits keeps the value an earlier INI gave the type.
/// A trailer type loses its select, move, attack and feedback voices.
/// </summary>
void Trailer_Read_INI(UnitTypeClass const * type, CCINIClass const & ini)
{
	static char const * const _keys[] = {
		FORK_INI_KEY("IsTrailer"), FORK_INI_KEY("TruckTrailer"), FORK_INI_KEY("HitchOffset"), FORK_INI_KEY("KingpinOffset"),
		FORK_INI_KEY("Coupling"), FORK_INI_KEY("MaxBend"), FORK_INI_KEY("FifthWheel"), FORK_INI_KEY("TowHook"),
		FORK_INI_KEY("TowedBy"), FORK_INI_KEY("TowsOnly")
	};
	char const * const name = type->Name();
	bool present = false;
	for (char const * key : _keys) {
		present = present || ini.Is_Present(name, key);
	}
	if (!present) {
		return;
	}

	TrailerTypeData & data = Types().Fetch(type);
	data.IsTrailer = ini.Get_Bool(name, FORK_INI_KEY("IsTrailer"), data.IsTrailer);
	if (data.IsTrailer) {
		UnitTypeClass * writable = const_cast<UnitTypeClass *>(type);
		writable->VoiceSelect.Clear();
		writable->VoiceMove.Clear();
		writable->VoiceAttack.Clear();
		writable->VoiceFeedback.Clear();
	}
	data.TrailerType = TGet_Class(ini, name, FORK_INI_KEY("TruckTrailer"), data.TrailerType);
	data.HitchOffset = ini.Get_Int(name, FORK_INI_KEY("HitchOffset"), data.HitchOffset);
	data.KingpinOffset = ini.Get_Int(name, FORK_INI_KEY("KingpinOffset"), data.KingpinOffset);
	if (ini.Is_Present(name, FORK_INI_KEY("Coupling"))) {
		std::string const coupling = ini.Get_String(name, FORK_INI_KEY("Coupling"));
		data.Coupling = stricmp(coupling.c_str(), "Drawbar") == 0 ? COUPLING_DRAWBAR
			: stricmp(coupling.c_str(), "Rail") == 0 ? COUPLING_RAIL : COUPLING_KINGPIN;
	}
	if (ini.Is_Present(name, FORK_INI_KEY("MaxBend"))) {
		int const degrees = ini.Get_Int(name, FORK_INI_KEY("MaxBend"), 0);
		data.MaxBend = std::clamp((degrees * 256 + 180) / 360, 1, 127);
	}
	bool const fifth_wheel = ini.Is_Present(name, FORK_INI_KEY("FifthWheel"));
	bool const tow_hook = ini.Is_Present(name, FORK_INI_KEY("TowHook"));
	bool const rail_coupler = ini.Is_Present(name, FORK_INI_KEY("RailCoupler"));
	if (fifth_wheel || tow_hook || rail_coupler) {
		int hitches = data.Hitches > 0 ? data.Hitches : COUPLING_NONE;
		if (fifth_wheel) {
			hitches = ini.Get_Bool(name, FORK_INI_KEY("FifthWheel"), false) ? (hitches | COUPLING_KINGPIN) : (hitches & ~COUPLING_KINGPIN);
		}
		if (tow_hook) {
			hitches = ini.Get_Bool(name, FORK_INI_KEY("TowHook"), false) ? (hitches | COUPLING_DRAWBAR) : (hitches & ~COUPLING_DRAWBAR);
		}
		if (rail_coupler) {
			hitches = ini.Get_Bool(name, FORK_INI_KEY("RailCoupler"), false) ? (hitches | COUPLING_RAIL) : (hitches & ~COUPLING_RAIL);
		}
		data.Hitches = hitches;
	}
	Read_Unit_Types(ini, name, FORK_INI_KEY("TowedBy"), data.TowedBy);
	Read_Unit_Types(ini, name, FORK_INI_KEY("TowsOnly"), data.TowsOnly);
}


void Trailer_Compute_CRC(UnitTypeClass const * type, CRCEngine & crc)
{
	TrailerTypeData const * data = Types().Find(type);
	if (data == nullptr) {
		return;
	}
	crc(data->IsTrailer);
	if (data->TrailerType != nullptr) crc(data->TrailerType->Fetch_ID());
	crc(data->HitchOffset);
	crc(data->KingpinOffset);
	crc(data->Coupling);
	crc(data->Hitches);
	crc(data->MaxBend);
	for (UnitTypeClass const * tower : data->TowedBy) {
		crc(tower->Fetch_ID());
	}
	for (UnitTypeClass const * towed : data->TowsOnly) {
		crc(towed->Fetch_ID());
	}
}


void Trailer_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
	Units_Data().Remove(object);
}


/// <summary>
/// Ends every hitch order aimed at the target and forgets it as any type's factory trailer.
/// </summary>
void Trailer_Detach_All(AbstractClass const * target)
{
	Units_Data().For_Each([target](AbstractClass *, TrailerUnitData & data) {
		if (data.HitchTarget == target) {
			data.HitchTarget = nullptr;
		}
		if (data.UnhitchTarget == target) {
			data.UnhitchTarget = nullptr;
		}
	});
	Types().For_Each([target](AbstractClass *, TrailerTypeData & data) {
		if (data.TrailerType == target) {
			data.TrailerType = nullptr;
		}
		std::erase(data.TowedBy, target);
		std::erase(data.TowsOnly, target);
	});
}


void Trailer_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, TrailerTypeData & data) {
		s.Serialize(data.IsTrailer);
		s.Serialize(data.TrailerType);
		s.Serialize(data.HitchOffset);
		s.Serialize(data.KingpinOffset);
		s.Serialize(data.Coupling);
		s.Serialize(data.MaxBend);
		s.Serialize(data.Hitches);
		for (std::vector<UnitTypeClass *> * list : {&data.TowedBy, &data.TowsOnly}) {
			int count = (int)list->size();
			s.Serialize(count);
			if (s.Is_Loading() && !s.Reserve(*list, count)) {
				return;
			}
			for (UnitTypeClass * & type : *list) {
				s.Serialize(type);
			}
		}
	});
}


void Trailer_Post_Load(void)
{
	Types().Reindex();
}
