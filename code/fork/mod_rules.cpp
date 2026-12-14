/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#include "always.h"

#include "fork/mod_rules.h"

#include "_deploymentconfig.h"
#include "_rules.h"
#include "ccfile.h"
#include "ccini.h"
#include "dbgprint.h"
#include "deploymentconfig.h"
#include "rules.h"


/// <summary>
/// Lays the mod art file over the art, then the mod rules file over the rules. A named file that is missing or
/// unreadable is reported in the debug log and leaves the art or the rules unchanged.
/// </summary>
void Mod_Rules_Apply(void)
{
	std::string const & art_name = DeploymentConfig.ModArtFile;
	if (!art_name.empty()) {
		CCFileClass art_file(art_name.c_str());
		if (!art_file.Is_Available() || ArtINI.Load(art_file, false) > 1) {
			DebugString("Mod art file %s could not be read\n", art_name.c_str());
		}
	}

	std::string const & name = DeploymentConfig.ModRulesFile;
	if (name.empty()) {
		return;
	}
	CCFileClass file(name.c_str());
	CCINIClass ini;
	if (!file.Is_Available() || ini.Load(file, false) > 1) {
		DebugString("Mod rules file %s could not be read\n", name.c_str());
		return;
	}
	Rule->Addition(ini);
}
