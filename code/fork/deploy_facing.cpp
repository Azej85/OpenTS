/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/deploy_facing.h"

#include "builtype.h"
#include "ccini.h"
#include "crc.h"
#include "fork/fork.h"
#include "fork/sidetable.h"


struct DeployFacingTypeData
{
	bool IsSet = false;
	Dir256 Facing = DIR_S;
};


static SideTable<DeployFacingTypeData> & Types(void)
{
	static SideTable<DeployFacingTypeData> * table = new SideTable<DeployFacingTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.DeployFacing= from the building's art section. A key the art omits keeps the value an earlier read
/// gave the type; a value outside 0 to 255 is wrapped into that range.
/// </summary>
void Deploy_Facing_Read_Art(BuildingTypeClass const * type, CCINIClass const & art)
{
	char const * const name = type->Graphic_Name();
	if (!art.Is_Present(name, FORK_INI_KEY("DeployFacing"))) {
		return;
	}
	DeployFacingTypeData & data = Types().Fetch(type);
	data.IsSet = true;
	data.Facing = Dir256(art.Get_Int(name, FORK_INI_KEY("DeployFacing"), DIR_S) & 0xFF);
}


void Deploy_Facing_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	Dir256 facing = DIR_S;
	bool const set = Deploy_Facing_Override(type, facing);
	crc(set);
	crc((int)facing);
}


/// <summary>
/// Returns true and sets facing when the building type names its own deploy facing; otherwise leaves facing
/// unchanged and returns false.
/// </summary>
bool Deploy_Facing_Override(BuildingTypeClass const * type, Dir256 & facing)
{
	DeployFacingTypeData const * data = Types().Find(type);
	if (data == nullptr || !data->IsSet) {
		return(false);
	}
	facing = data->Facing;
	return(true);
}


void Deploy_Facing_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Deploy_Facing_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, DeployFacingTypeData & data) {
		int facing = (int)data.Facing;
		s.Serialize(data.IsSet);
		s.Serialize(facing);
		data.Facing = Dir256(facing & 0xFF);
	});
}


void Deploy_Facing_Post_Load(void)
{
	Types().Reindex();
}
