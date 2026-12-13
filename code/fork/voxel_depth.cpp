/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/voxel_depth.h"

#include "ccini.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "savestream.h"
#include "techno.h"
#include "techtype.h"


struct VoxelDepthTypeData
{
	bool Sorted = false;
};


static SideTable<VoxelDepthTypeData> & Types(void)
{
	static SideTable<VoxelDepthTypeData> * table = new SideTable<VoxelDepthTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.VoxelDepthSort= for a type. A key the INI omits keeps the value an earlier INI gave the type.
/// </summary>
void Voxel_Depth_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("VoxelDepthSort"))) {
		return;
	}
	if (ini.Get_Bool(name, FORK_INI_KEY("VoxelDepthSort"), false)) {
		Types().Fetch(type).Sorted = true;
	} else {
		Types().Remove(type);
	}
}


bool Voxel_Depth_Sorted(TechnoClass const * techno)
{
	if (techno == nullptr) {
		return(false);
	}
	VoxelDepthTypeData const * data = Types().Find(techno->Techno_Type_Class());
	return(data != nullptr && data->Sorted);
}


void Voxel_Depth_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Voxel_Depth_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, VoxelDepthTypeData & data) {
		s.Serialize(data.Sorted);
	});
}


void Voxel_Depth_Post_Load(void)
{
	Types().Reindex();
}
