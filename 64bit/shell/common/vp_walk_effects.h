// vp_walk_effects.h - the units' model-effect props the server draws at its own figures (ticket 0795, fallback B of 0784,
// D268; research/05-graphics-composition/unit-server-scene.md 19.16), one list for both sides: the server's prop route
// (server/src/effects/srv_walk_effects.h) draws exactly these names, and the shell's tread filter in mode 2
// (shell/composite/farm_guard.cpp, farm-builder-guard.md 15) drops the EXE's own records of exactly these names. A name
// on one side only would draw a prop twice or never. Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
//
// The names are the VisEffect identifiers the census (server/evidence/0795/census_walk_fx.py, 2026-11-26) found on VP
// 5.4.8 and 5.5: every Effect trigger of a clip the EXE's own unit machine plays outside a fight whose VisEffect draws an
// FX model. Identifiers only (the 0784 filter names two of them already); no game file content. A mod that adds a unit
// with another such prop keeps the EXE's copy of it (drawn at the EXE's hidden figure, as before 0795).
//
// Plain C/C++03: the shell and the proxy (x86, clang-cl with VC9 headers) and the server (x64) include it as it is.
#pragma once

#define VP_WALK_EFFECT_COUNT 12

// The first two are 0784's (mode 1 drops only those): keep them first.
static const char* const kVpWalkEffectNames[VP_WALK_EFFECT_COUNT] = {
	"ART_DEF_VEFFECT_TANK_TREADS",
	"ART_DEF_VEFFECT_TANK_TREADS_02",
	"ART_DEF_VEFFECT_HELICOPTERGUNSHIP_BLADES_01",
	"ART_DEF_VEFFECT_JET_ENGINE_FIRE_01",
	"ART_DEF_VEFFECT_JET_ENGINE_FIRE_02",
	"ART_DEF_VEFFECT_MOBILE_SAM_ROCKET_STATIC",
	"ART_DEF_VEFFECT_ATLATL_STATIC",
	"ART_DEF_VEFFECT_AFRICAN_FOREST_SPEAR_STATIC",
	"ART_DEF_VEFFECT_CROSSBOW_BOLT",
	"ART_DEF_VEFFECT_PROJ_ARROW_ARCHER_HAND",
	"ART_DEF_VEFFECT_PROJ_HUNS_ARROW_ARCHER_HAND",
	"ART_DEF_VEFFECT_CATAPULT_ROCK_INCUP",
};

// Mode 1 (fallback C, 0784): the first VP_WALK_EFFECT_TREADS names only.
#define VP_WALK_EFFECT_TREADS 2
