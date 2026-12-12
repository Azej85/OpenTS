/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "fork/hint.h"

#include "ccini.h"
#include "fork/fork.h"
#include "fork/sidetable.h"
#include "object.h"
#include "objtype.h"
#include "savestream.h"
#include "techtype.h"

#include <algorithm>
#include <string>


static SideTable<std::string> & Types(void)
{
	static SideTable<std::string> * table = new SideTable<std::string>;
	return(*table);
}


/// <summary>
/// Reads Ext.Hint= for a techno type; each | in it becomes a line break. A key the INI omits keeps the
/// hint an earlier INI gave the type, and an empty value removes it.
/// </summary>
void Hint_Read_INI(TechnoTypeClass const * type, CCINIClass const & ini)
{
	char const * const name = type->Name();
	if (!ini.Is_Present(name, FORK_INI_KEY("Hint"))) {
		return;
	}
	char text[512] = "";
	ini.Get_String(name, FORK_INI_KEY("Hint"), "", text, sizeof(text));
	std::string hint = text;
	std::replace(hint.begin(), hint.end(), '|', '\n');
	if (hint.empty()) {
		Types().Remove(type);
	} else {
		Types().Fetch(type) = hint;
	}
}


/// <summary>
/// Returns the hint the object's type gives, or NULL when it has none.
/// </summary>
char const * Hint_Text(ObjectClass const * object)
{
	if (object == nullptr) {
		return(nullptr);
	}
	std::string const * hint = Types().Find(object->Class_Of());
	return(hint != nullptr ? hint->c_str() : nullptr);
}


void Hint_Object_Destroyed(AbstractClass const * object)
{
	Types().Remove(object);
}


void Hint_Serialize(SaveStreamClass & stream)
{
	Types().Serialize(stream, [](SaveStreamClass & s, std::string & hint) {
		s.Serialize(hint);
	});
}


void Hint_Post_Load(void)
{
	Types().Reindex();
}
