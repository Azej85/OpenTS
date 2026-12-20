/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/production_anim.h"

#include "builtype.h"
#include "ccini.h"
#include "crc.h"
#include "fork/fork.h"
#include "fork/sidetable.h"


struct ProductionAnimTypeData
{
	// Does the production animation stop the first active animation while it plays?
	bool IsHidingActive = false;
};


static SideTable<ProductionAnimTypeData> & Types(void)
{
	static SideTable<ProductionAnimTypeData> * table = new SideTable<ProductionAnimTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.ProductionHidesActive= from the building's art section. A key the art omits keeps the value an
/// earlier read gave the type.
/// </summary>
void Production_Anim_Read_Art(BuildingTypeClass const * type, CCINIClass const & art)
{
	char const * const name = type->Graphic_Name();
	if (!art.Is_Present(name, FORK_INI_KEY("ProductionHidesActive"))) {
		return;
	}
	Types().Fetch(type).IsHidingActive = art.Get_Bool(name, FORK_INI_KEY("ProductionHidesActive"), false);
}


void Production_Anim_Compute_CRC(BuildingTypeClass const * type, CRCEngine & crc)
{
	crc(Production_Hides_Active(type));
}


/// <summary>
/// Returns whether the first active animation of this building type stops while its production animation plays.
/// </summary>
bool Production_Hides_Active(BuildingTypeClass const * type)
{
	ProductionAnimTypeData const * data = Types().Find(type);
	return(data != nullptr && data->IsHidingActive);
}


void Production_Anim_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Production_Anim_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, ProductionAnimTypeData & data) {
		s.Serialize(data.IsHidingActive);
	});
}


void Production_Anim_Post_Load(void)
{
	Types().Reindex();
}
