/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/fork.h"

#include "fork/barracks.h"
#include "fork/prisoners.h"
#include "fork/repair_bay.h"
#include "fork/tiberium_cargo.h"
#include "fork/anim_shadow.h"
#include "fork/buildup_time.h"
#include "fork/deploy_facing.h"
#include "fork/production_anim.h"
#include "fork/driver_kill.h"
#include "fork/steered_turn.h"
#include "fork/tunnel_access.h"
#include "fork/tunnel_width.h"
#include "fork/footprint.h"
#include "fork/hint.h"
#include "fork/hover_idle.h"
#include "fork/undeploy_click.h"
#include "fork/voxel_depth.h"
#include "fork/orbital_drop.h"
#include "fork/immobile.h"
#include "fork/salvage_ai.h"
#include "fork/selection_box.h"
#include "fork/vehicle_capture.h"
#include "fork/wreck.h"
#include "fork/trailer.h"
#include "fork/light_bridge.h"
#include "fork/rail_path.h"
#include "fork/rail_cargo.h"
#include "fork/rail_portal.h"
#include "fork/rail_reverse.h"
#include "fork/rail_station.h"
#include "fork/rail_traffic.h"
#include "fork/railway.h"
#include "fork/veinhole_ext.h"
#include "fork/veinhole_fix.h"
#include "savestream.h"


// Raise this when what a fork module saves changes, so a build refuses saves written in another layout.
static constexpr int FORK_SAVE_VERSION = 43;


/// <summary>
/// Drops what every fork module keeps for an object that is being destroyed.
/// </summary>
void Fork_Object_Destroyed(AbstractClass const * object)
{
	Repair_Bay_Object_Destroyed(object);
	Trailer_Object_Destroyed(object);
	Rail_Path_Object_Destroyed(object);
	Light_Bridge_Object_Destroyed(object);
	Rail_Reverse_Object_Destroyed(object);
	Rail_Station_Object_Destroyed(object);
	Rail_Traffic_Object_Destroyed(object);
	Rail_Portal_Object_Destroyed(object);
	Rail_Cargo_Object_Destroyed(object);
	Tiberium_Cargo_Object_Destroyed(object);
	Vehicle_Capture_Object_Destroyed(object);
	Wreck_Object_Destroyed(object);
	Immobile_Object_Destroyed(object);
	Selection_Box_Object_Destroyed(object);
	Footprint_Object_Destroyed(object);
	Driver_Kill_Object_Destroyed(object);
	Barracks_Object_Destroyed(object);
	Prisoners_Object_Destroyed(object);
	Hint_Object_Destroyed(object);
	Orbital_Drop_Object_Destroyed(object);
	Hover_Idle_Object_Destroyed(object);
	Voxel_Depth_Object_Destroyed(object);
	Veinhole_Object_Destroyed(object);
	Steered_Turn_Object_Destroyed(object);
	Tunnel_Access_Object_Destroyed(object);
	Deploy_Facing_Object_Destroyed(object);
	Anim_Shadow_Object_Destroyed(object);
	Buildup_Time_Object_Destroyed(object);
	Production_Anim_Object_Destroyed(object);
}


/// <summary>
/// Clears every reference fork modules hold to an object that leaves the game, as Detach does for engine objects.
/// </summary>
void Fork_Detach_All(AbstractClass const * target, bool all)
{
	Trailer_Detach_All(target);
	Tiberium_Cargo_Detach_All(target);
	Barracks_Detach_All(target, all);
	Prisoners_Detach_All(target, all);
	Veinhole_Detach_All(target, all);
}


/// <summary>
/// Saves or loads the data of every fork module, in a fixed order.
/// </summary>
void Fork_Serialize(SaveStreamClass & stream)
{
	int version = FORK_SAVE_VERSION;
	stream.Serialize(version);
	if (version != FORK_SAVE_VERSION) {
		stream.Fail();
		return;
	}
	Repair_Bay_Serialize(stream);
	Trailer_Serialize(stream);
	Tiberium_Cargo_Serialize(stream);
	Vehicle_Capture_Serialize(stream);
	Wreck_Serialize(stream);
	Immobile_Serialize(stream);
	Selection_Box_Serialize(stream);
	Footprint_Serialize(stream);
	Driver_Kill_Serialize(stream);
	Salvage_Serialize(stream);
	Barracks_Serialize(stream);
	Prisoners_Serialize(stream);
	Hint_Serialize(stream);
	Orbital_Drop_Serialize(stream);
	Hover_Idle_Serialize(stream);
	Undeploy_Click_Serialize(stream);
	Voxel_Depth_Serialize(stream);
	Veinhole_Serialize(stream);
	Steered_Turn_Serialize(stream);
	Tunnel_Access_Serialize(stream);
	Deploy_Facing_Serialize(stream);
	Tunnel_Width_Serialize(stream);
	Veinhole_Fix_Serialize(stream);
	Anim_Shadow_Serialize(stream);
	Buildup_Time_Serialize(stream);
	Production_Anim_Serialize(stream);
	Rail_Path_Serialize(stream);
	Light_Bridge_Serialize(stream);
	Rail_Reverse_Serialize(stream);
	Rail_Station_Serialize(stream);
	Rail_Traffic_Serialize(stream);
	Railway_Serialize(stream);
	Rail_Portal_Serialize(stream);
	Rail_Cargo_Serialize(stream);
}


/// <summary>
/// Lets every fork module find its loaded data again once the load has resolved all pointers.
/// </summary>
void Fork_Post_Load(void)
{
	Repair_Bay_Post_Load();
	Trailer_Post_Load();
	Rail_Path_Post_Load();
	Light_Bridge_Post_Load();
	Rail_Reverse_Post_Load();
	Rail_Station_Post_Load();
	Rail_Traffic_Post_Load();
	Rail_Portal_Post_Load();
	Rail_Cargo_Post_Load();
	Tiberium_Cargo_Post_Load();
	Vehicle_Capture_Post_Load();
	Wreck_Post_Load();
	Immobile_Post_Load();
	Selection_Box_Post_Load();
	Footprint_Post_Load();
	Driver_Kill_Post_Load();
	Barracks_Post_Load();
	Prisoners_Post_Load();
	Hint_Post_Load();
	Orbital_Drop_Post_Load();
	Hover_Idle_Post_Load();
	Voxel_Depth_Post_Load();
	Veinhole_Post_Load();
	Steered_Turn_Post_Load();
	Tunnel_Access_Post_Load();
	Deploy_Facing_Post_Load();
	Anim_Shadow_Post_Load();
	Buildup_Time_Post_Load();
	Production_Anim_Post_Load();
}
