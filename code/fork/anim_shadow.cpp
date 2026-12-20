/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/anim_shadow.h"

#include "animtype.h"
#include "ccini.h"
#include "crc.h"
#include "fork/fork.h"
#include "fork/sidetable.h"


struct AnimShadowTypeData
{
	bool IsShadow = false;
};


static SideTable<AnimShadowTypeData> & Types(void)
{
	static SideTable<AnimShadowTypeData> * table = new SideTable<AnimShadowTypeData>;
	return(*table);
}


/// <summary>
/// Reads Ext.Shadow= from the animation's section. A key the section omits keeps the value an earlier read gave
/// the type.
/// </summary>
void Anim_Shadow_Read_INI(AnimTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("Shadow"))) {
		return;
	}
	Types().Fetch(type).IsShadow = ini.Get_Bool(name, FORK_INI_KEY("Shadow"), false);
}


void Anim_Shadow_Compute_CRC(AnimTypeClass const * type, CRCEngine & crc)
{
	crc(Anim_Draws_Shadow(type));
}


/// <summary>
/// Returns true when the animation type draws the shadow frames in the second half of its shape file.
/// </summary>
bool Anim_Draws_Shadow(AnimTypeClass const * type)
{
	AnimShadowTypeData const * data = Types().Find(type);
	return(data != nullptr && data->IsShadow);
}


void Anim_Shadow_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Anim_Shadow_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, AnimShadowTypeData & data) {
		s.Serialize(data.IsShadow);
	});
}


void Anim_Shadow_Post_Load(void)
{
	Types().Reindex();
}
