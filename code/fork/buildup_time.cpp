/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/buildup_time.h"

#include "builtype.h"
#include "ccini.h"
#include "crc.h"
#include "fork/fork.h"
#include "fork/sidetable.h"


struct BuildupTimeTypeData
{
	bool IsSet = false;
	double Minutes = 0.0;
};


static SideTable<BuildupTimeTypeData> & Types(void)
{
	static SideTable<BuildupTimeTypeData> * table = new SideTable<BuildupTimeTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.BuildupTime= from the building's art section. A key the art omits keeps the value an earlier read
/// gave the type; a value below zero counts as zero.
/// </summary>
void Buildup_Time_Read_Art(BuildingTypeClass const * type, CCINIClass const & art)
{
	char const * const name = type->Graphic_Name();
	if (!art.Is_Present(name, FORK_INI_KEY("BuildupTime"))) {
		return;
	}
	BuildupTimeTypeData & data = Types().Fetch(type);
	data.IsSet = true;
	data.Minutes = art.Get_Float(name, FORK_INI_KEY("BuildupTime"), 0.0);
	if (data.Minutes < 0.0) {
		data.Minutes = 0.0;
	}
}


void Buildup_Time_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	crc(Buildup_Time(type, -1.0));
}


/// <summary>
/// Returns the time in minutes the building's buildup animation plays: its own time when it names one, otherwise
/// the general time given.
/// </summary>
double Buildup_Time(BuildingTypeClass const * type, double general)
{
	BuildupTimeTypeData const * data = Types().Find(type);
	if (data == nullptr || !data->IsSet) {
		return(general);
	}
	return(data->Minutes);
}


void Buildup_Time_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Buildup_Time_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, BuildupTimeTypeData & data) {
		s.Serialize(data.IsSet);
		s.Serialize(data.Minutes);
	});
}


void Buildup_Time_Post_Load(void)
{
	Types().Reindex();
}
