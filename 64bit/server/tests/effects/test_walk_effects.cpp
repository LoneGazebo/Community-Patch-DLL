// test_walk_effects.cpp - tests of the server's prop route (server/src/effects/srv_walk_effects.*; ticket 0795, fallback B
// of 0784) and the emitter's prop API (TriggerEmitter::propStart / propMove / propStop / takesClip). Hand-written for this
// repository. SPDX-License-Identifier: GPL-3.0-or-later
// Built and run by run_walk_effects_test.py.
//
//   test_walk_effects.exe [DIR]     every check; "test_walk_effects: <n> passed, <m> failed", exit 0 only when m == 0
//
// Synthetic members and trigger files (no game file): a "tank" member whose walk clip 1400 (0.667 s) carries the two
// tread triggers at FX_Treads (time 0, duration 0.7, as the census found), an "atlatl" member whose idle 1000 (6.0 s)
// carries a spear for the whole clip and whose idle 1020 carries one for its first second only, and a stand-in bone
// source that places a bone by the palette's rule (s Rz(yaw) p + T) on a fixed local point per bone.
#include "effects/srv_trigger_emitter.h"
#include "effects/srv_walk_effects.h"
#include "c5r/unitanim/trigger_log.h"
#include "vp_walk_effects.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace srveffects;

static int g_pass = 0, g_fail = 0;
#define CHECK(c)                                                                                                         \
	do                                                                                                                   \
	{                                                                                                                    \
		if(c)                                                                                                            \
			++g_pass;                                                                                                    \
		else                                                                                                             \
		{                                                                                                                \
			++g_fail;                                                                                                    \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                                          \
		}                                                                                                                \
	} while(0)

static const double kDt = 1.0 / 30.0;

// Every record checked by 4721's contract (checkTriggerRecord) and kept; a switch to drop every record (route S not taken).
class MemSink : public TriggerSink
{
public:
	std::vector<VPTrigRecord> recs;
	std::vector<std::string> names;
	uint64_t bad = 0;
	std::string firstBad;
	bool drop = false;
	uint32_t name(uint32_t kind, const std::string& text) override
	{
		(void)kind;
		names.push_back(text);
		return (uint32_t)names.size();
	}
	bool record(const VPTrigRecord& r) override
	{
		if(drop)
			return false;
		VPTrigRecord c = r;
		c.seq = recs.size() + 1;
		c5r::Status s = c5r::unitanim::checkTriggerRecord(c);
		if(!s.ok())
		{
			++bad;
			if(firstBad.empty())
				firstBad = s.str() + " (" + c5r::unitanim::formatTriggerRecord(c) + ")";
		}
		recs.push_back(c);
		return true;
	}
	size_t count(uint8_t kind) const
	{
		size_t n = 0;
		for(auto& r : recs)
			n += r.kind == kind;
		return n;
	}
	std::string nameOf(uint32_t i) const { return i >= 1 && i <= names.size() ? names[i - 1] : std::string(); }
};

// The palette's rule on a fixed local point per bone; refuses the bones in `refuse`.
class FakeBones : public PropBones
{
public:
	std::map<std::string, std::vector<float>> local;
	std::set<std::string> refuse;
	int calls = 0;
	bool boneWorld(const PropFigure& f, const std::string& bone, float pos[3], float orient[4], std::string& why) override
	{
		++calls;
		if(refuse.count(bone) || !local.count(bone))
		{
			why = "no bone " + bone;
			return false;
		}
		const std::vector<float>& p = local[bone];
		const float c = cosf(f.frame.yaw), s = sinf(f.frame.yaw), sc = f.frame.scale;
		pos[0] = sc * (c * p[0] - s * p[1]) + f.frame.x;
		pos[1] = sc * (s * p[0] + c * p[1]) + f.frame.y;
		pos[2] = sc * p[2] + f.frame.z;
		orient[0] = 0;
		orient[1] = 0;
		orient[2] = sinf(f.frame.yaw / 2);
		orient[3] = cosf(f.frame.yaw / 2);
		return true;
	}
};

static c5m::FtsTrigger effect(int ec, int id, float time, float duration, const char* name, const char* bone)
{
	c5m::FtsTrigger t;
	t.type = c5m::TriggerType::Effect;
	t.ec = ec;
	t.id = id;
	t.time = time;
	t.duration = duration;
	t.attrs["event"] = name;
	if(bone)
		t.attrs["bone"] = bone;
	return t;
}

struct World
{
	MemSink sink;
	TriggerEmitter em;
	FakeBones bones;
	std::map<std::string, c5m::TriggerSystem> files;
	WalkEffects props;
	int64_t frameId = 100;
	explicit World(const PropParams& p = PropParams()) : em(sink), props(em, p)
	{
		c5m::TriggerSystem tank;
		tank.triggers.push_back(effect(1400, 1, 0, 0.7f, "ART_DEF_VEFFECT_TANK_TREADS", "FX_Treads"));
		tank.triggers.push_back(effect(1400, 2, 0, 0.7f, "ART_DEF_VEFFECT_TANK_TREADS_02", "FX_Treads"));
		tank.triggers.push_back(effect(1400, 3, 0, 0.7f, "ART_DEF_VEFFECT_TANK_DUST_TRAIL_SM", "tank_bone_main"));   // not listed
		tank.triggers.push_back(effect(1440, 4, 0, 0.5f, "art_def_veffect_tank_treads", "FX_Treads"));               // case, run stop
		c5m::TriggerSystem atl;
		atl.triggers.push_back(effect(1000, 1, 0, 6.0f, "ART_DEF_VEFFECT_ATLATL_STATIC", "SpearFX"));
		atl.triggers.push_back(effect(1020, 2, 0, 1.0f, "ART_DEF_VEFFECT_ATLATL_STATIC", "SpearFX"));
		atl.triggers.push_back(effect(1285, 3, 0, 2.0f, "ART_DEF_VEFFECT_ATLATL_STATIC", "SpearFX"));
		atl.triggers.push_back(effect(1400, 4, 0, 0.68f, "ART_DEF_VEFFECT_ATLATL_STATIC", "SpearFX"));
		atl.triggers.push_back(effect(1100, 5, 0, 0.5f, "ART_DEF_VEFFECT_ATLATL_STATIC", "SpearFX"));   // an attack: the fight's
		c5m::TriggerSystem zero;
		zero.triggers.push_back(effect(1000, 1, 0, 0.0f, "ART_DEF_VEFFECT_CROSSBOW_BOLT", "Point_BOLT_TIP"));   // no duration: not a prop
		files["fx_tank.ftsxml"] = tank;
		files["fx_atl.ftsxml"] = atl;
		files["fx_zero.ftsxml"] = zero;
		props.setTriggerFiles([this](const std::string& f) -> const c5m::TriggerSystem* {
			auto it = files.find(f);
			return it == files.end() ? nullptr : &it->second;
		});
		bones.local["FX_Treads"] = {0, 0, 10};
		bones.local["SpearFX"] = {5, 0, 20};
		bones.local["Point_BOLT_TIP"] = {0, 1, 1};
		props.setBones(&bones);
	}
	void step(const std::vector<PropFigure>& figs, double dt = kDt)
	{
		std::string why;
		em.beginFrame(++frameId, dt, why);
		em.triggers({});
		em.endFrame();
		props.frame(figs, dt);
	}
};

static c5r::units::MemberArt member(const char* name, const char* file, float scale)
{
	c5r::units::MemberArt m;
	m.member = name;
	m.scale = scale;
	c5m::ResolvedTrigger t;
	t.file.name = file;
	t.file.found = true;
	m.files.timed_triggers.push_back(t);
	return m;
}

static c5r::unitanim::PoseProgram sample(int ec, float t)
{
	c5r::unitanim::PoseProgram p;
	c5r::unitanim::PoseNode n;
	n.kind = c5r::unitanim::PoseNode::Sample;
	n.clip = "clip" + std::to_string(ec);
	n.ec = ec;
	n.t = t;
	p.nodes.push_back(n);
	return p;
}

static PropFigure fig(int32_t player, int32_t unit, int32_t figure, const c5r::units::MemberArt& m, const c5r::unitanim::PoseProgram& p,
                      float x, float y, float yaw = 0)
{
	PropFigure f;
	f.player = player;
	f.unit = unit;
	f.figure = figure;
	f.member = &m;
	f.program = &p;
	f.frame.x = x;
	f.frame.y = y;
	f.frame.z = 0;
	f.frame.yaw = yaw;
	f.frame.scale = m.scale;
	return f;
}

static void testListed()
{
	CHECK(WalkEffects::listed("ART_DEF_VEFFECT_TANK_TREADS") == 0);
	CHECK(WalkEffects::listed("ART_DEF_VEFFECT_TANK_TREADS_02") == 1);
	CHECK(WalkEffects::listed("art_def_veffect_catapult_rock_incup") == VP_WALK_EFFECT_COUNT - 1);
	CHECK(WalkEffects::listed("ART_DEF_VEFFECT_TANK_TREADS_0") == -1);
	CHECK(WalkEffects::listed("") == -1);
	static_assert(VP_WALK_EFFECT_TREADS == 2, "the first two names are 0784's treads");
	std::set<std::string> u;
	for(int i = 0; i < VP_WALK_EFFECT_COUNT; ++i)
		u.insert(kVpWalkEffectNames[i]);
	CHECK(u.size() == (size_t)VP_WALK_EFFECT_COUNT);   // no name twice
}

// The tread through three Run loops: one start per tread name, one handle each across the loops (the scroll never
// restarts), moves only when the figure moves, unit-owned records with FOLLOWS at the member's scale; the clip change to
// the run stop 1440 (another trigger of the same name and bone) keeps the handle; then idle 1000: both stopped.
static void testTreadLoops()
{
	World w;
	c5r::units::MemberArt tank = member("TANK", "fx_tank.ftsxml", 0.11f);
	c5r::unitanim::PoseProgram p;
	std::vector<PropFigure> figs;
	float x = 0;
	for(int k = 0; k < 60; ++k)   // 2 s at 30 fps: three loops of 0.667 s
	{
		const float t = fmodf((float)(k * kDt), 0.667f);
		p = sample(1400, t);
		figs.assign(1, fig(0, 7, 0, tank, p, x, 0));
		x += 1.0f;
		w.step(figs);
	}
	const PropCounters& c = w.props.counters();
	CHECK(c.starts == 2);
	CHECK(w.sink.count(VPTRIG_EFFECT_START) == 2);
	CHECK(w.sink.count(VPTRIG_EFFECT_STOP) == 0);
	CHECK(w.sink.count(VPTRIG_EFFECT_MOVE) == 2 * 59);   // the figure moved 1 unit every frame
	CHECK(w.props.live() == 2);
	std::set<uint32_t> handles;
	for(const VPTrigRecord& r : w.sink.recs)
		handles.insert(r.handle);
	CHECK(handles.size() == 2);
	for(const VPTrigRecord& r : w.sink.recs)
	{
		CHECK(r.owner == 0 && r.fightSeq == 0 && r.player == 0 && r.unit == 7 && r.figure == 0 && r.instance == 0);
		if(r.kind == VPTRIG_EFFECT_START)
		{
			CHECK(r.flags == VPTRIG_FLAG_FOLLOWS_OWNER);
			CHECK(fabsf(r.scale - 0.11f) < 1e-6f);
			CHECK(r.ec == 1400);
			CHECK(fabsf(r.pos[2] - 1.1f) < 1e-4f);   // the bone 10 up at scale 0.11
			const std::string n = w.sink.nameOf(r.name);
			CHECK(n == "ART_DEF_VEFFECT_TANK_TREADS" || n == "ART_DEF_VEFFECT_TANK_TREADS_02");
		}
		if(r.kind != VPTRIG_EFFECT_START)
			break;
	}
	CHECK(w.sink.bad == 0);
	if(w.sink.bad)
		printf("  first bad record: %s\n", w.sink.firstBad.c_str());
	// the run stop: the same name and bone on another clip: no stop, no start (the dust trail is not listed: never sent)
	p = sample(1440, 0.2f);
	figs.assign(1, fig(0, 7, 0, tank, p, x, 0));
	w.step(figs);
	CHECK(w.props.counters().starts == 2);
	CHECK(w.props.live() == 1);   // only TANK_TREADS has a 1440 trigger: kept on its handle; _02 stopped
	CHECK(w.sink.count(VPTRIG_EFFECT_STOP) == 1);
	CHECK(w.props.counters().stops == 1);
	// idle: the rest stops
	p = sample(1000, 1.0f);
	figs.assign(1, fig(0, 7, 0, tank, p, x, 0));
	w.step(figs);
	CHECK(w.props.live() == 0);
	CHECK(w.sink.count(VPTRIG_EFFECT_STOP) == 2);
	CHECK(w.props.counters().stopsGone == 0);
	CHECK(w.sink.bad == 0);
}

// Stock's overlap rule: an idle prop shows from the first frame a figure is drawn mid-clip (no crossing needed); a trigger
// shorter than its clip shows only while its interval covers the clip time; the figure culled -> stopped (gone); back in
// view mid-clip -> started at once.
static void testOverlapAndView()
{
	World w;
	c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
	c5r::unitanim::PoseProgram p = sample(1000, 3.3f);   // mid-clip of a 6 s idle
	std::vector<PropFigure> figs(1, fig(1, 2, 3, atl, p, 100, 50));
	w.step(figs);
	CHECK(w.props.counters().starts == 1);
	CHECK(w.props.live() == 1);
	w.step(std::vector<PropFigure>());   // culled
	CHECK(w.props.live() == 0);
	CHECK(w.props.counters().stopsGone == 1);
	w.step(figs);   // back in view, still mid-clip
	CHECK(w.props.counters().starts == 2);
	// idle 1020: spear 0..1 s only
	p = sample(1020, 0.5f);
	figs.assign(1, fig(1, 2, 3, atl, p, 100, 50));
	w.step(figs);
	CHECK(w.props.live() == 1);
	CHECK(w.props.counters().starts == 2);   // the same (unit, figure, name, bone): kept across the clip change
	p = sample(1020, 3.0f);
	figs.assign(1, fig(1, 2, 3, atl, p, 100, 50));
	w.step(figs);
	CHECK(w.props.live() == 0);   // past its interval: off, as written
	CHECK(w.props.counters().stopsGone == 1);
	// a trigger without a duration is no prop
	c5r::units::MemberArt zero = member("ZERO", "fx_zero.ftsxml", 1.0f);
	p = sample(1000, 0.0f);
	figs.assign(1, fig(1, 9, 0, zero, p, 0, 0));
	w.step(figs);
	CHECK(w.props.live() == 0);
	// a member whose trigger file is not known: counted, one LOUD line
	c5r::units::MemberArt lost = member("LOST", "fx_none.ftsxml", 1.0f);
	figs.assign(1, fig(1, 10, 0, lost, p, 0, 0));
	w.step(figs);
	w.step(figs);
	CHECK(w.props.counters().noFile == 2);
	std::vector<std::string> lines = w.props.takeLines();
	CHECK(lines.size() == 1 && lines[0].find("LOUD") == 0 && lines[0].find("fx_none.ftsxml") != std::string::npos);
	CHECK(w.sink.bad == 0);
}

// A fight takes its clips: a fighting unit's Movement (movementInFight) and Server-class clips are the fight emitter's
// (takesClip), its EXE-class clips (1285 the bombard defence idle) stay the route's.
static void testFight()
{
	World w;
	c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
	c5r::unitanim::PoseProgram p = sample(1400, 0.1f);
	std::vector<PropFigure> figs(1, fig(2, 5, 0, atl, p, 0, 0));
	w.step(figs);
	CHECK(w.props.live() == 1);
	srvunits::Fight f;
	f.seq = 9;
	f.owner = 77;
	f.ownerKnown = true;
	f.attacker.owner = 2;
	f.attacker.unit = 5;
	f.defender.owner = 3;
	f.defender.unit = 6;
	w.em.fightStarted(f);
	CHECK(w.em.takesClip(2, 5, 1400));    // Movement in a fight: the fight's (movementInFight)
	CHECK(w.em.takesClip(2, 5, 1100));    // an attack
	CHECK(!w.em.takesClip(2, 5, 1285));   // the EXE's class
	CHECK(!w.em.takesClip(2, 4, 1100));   // a unit in no fight
	w.step(figs);
	CHECK(w.props.live() == 0);
	CHECK(w.props.counters().fightTaken >= 1);
	CHECK(w.props.counters().stopsGone == 0);
	p = sample(1285, 0.5f);
	figs.assign(1, fig(2, 5, 0, atl, p, 0, 0));
	w.step(figs);
	CHECK(w.props.live() == 1);
	CHECK(w.sink.bad == 0);
}

// The limits: maxProps (counted full, one LOUD line), posesPerFrame (deferred, every prop started over the frames),
// keepAlive (a move of an unmoved prop every keepAlive seconds), a bone that cannot be posed (counted, one LOUD line),
// a sink that drops (route S not taken: start retried), stopAll.
static void testLimits()
{
	{
		PropParams pp;
		pp.maxProps = 2;
		World w(pp);
		c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
		c5r::unitanim::PoseProgram p = sample(1000, 1.0f);
		std::vector<PropFigure> figs;
		for(int u = 0; u < 3; ++u)
			figs.push_back(fig(0, u, 0, atl, p, (float)u * 64, 0));
		w.step(figs);
		w.step(figs);
		CHECK(w.props.live() == 2);
		CHECK(w.props.counters().full == 2);
		std::vector<std::string> lines = w.props.takeLines();
		CHECK(lines.size() == 1 && lines[0].find("LOUD") == 0 && lines[0].find("not started") != std::string::npos);
	}
	{
		PropParams pp;
		pp.posesPerFrame = 1;
		World w(pp);
		c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
		c5r::unitanim::PoseProgram p = sample(1000, 1.0f);
		std::vector<PropFigure> figs;
		for(int u = 0; u < 3; ++u)
			figs.push_back(fig(0, u, 0, atl, p, (float)u * 64, 0));
		w.bones.calls = 0;
		w.step(figs);
		CHECK(w.props.live() == 1 && w.bones.calls == 1);
		w.step(figs);
		w.step(figs);
		CHECK(w.props.live() == 3);
		CHECK(w.props.counters().deferred == 6);   // two wait in each of the three frames (new ones first, then the oldest pose)
		CHECK(w.bones.calls == 3);
	}
	{
		World w;
		c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
		c5r::unitanim::PoseProgram p = sample(1000, 1.0f);
		std::vector<PropFigure> figs(1, fig(0, 1, 0, atl, p, 0, 0));
		for(int k = 0; k < 7 * 30; ++k)   // 7 s, not moving
			w.step(figs);
		CHECK(w.props.counters().moves == 0);
		CHECK(w.props.counters().keepAlives == 1);   // at 5 s
		CHECK(w.sink.count(VPTRIG_EFFECT_MOVE) == 1);
		CHECK(w.props.stopAll());
		CHECK(w.props.live() == 0 && w.sink.count(VPTRIG_EFFECT_STOP) == 1);
	}
	{
		World w;
		w.bones.refuse.insert("SpearFX");
		c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
		c5r::unitanim::PoseProgram p = sample(1000, 1.0f);
		std::vector<PropFigure> figs(1, fig(0, 1, 0, atl, p, 0, 0));
		w.step(figs);
		w.step(figs);
		CHECK(w.props.live() == 0 && w.props.counters().noBone == 2);
		std::vector<std::string> lines = w.props.takeLines();
		CHECK(lines.size() == 1 && lines[0].find("SpearFX") != std::string::npos);
	}
	{
		World w;
		c5r::units::MemberArt atl = member("ATL", "fx_atl.ftsxml", 0.12f);
		c5r::unitanim::PoseProgram p = sample(1000, 1.0f);
		std::vector<PropFigure> figs(1, fig(0, 1, 0, atl, p, 0, 0));
		w.sink.drop = true;
		w.step(figs);
		CHECK(w.props.live() == 0 && w.props.counters().startRefused == 1);
		w.sink.drop = false;
		w.step(figs);
		CHECK(w.props.live() == 1 && w.props.counters().starts == 1);
		CHECK(w.sink.recs.size() == 1 && w.sink.recs[0].handle == 1);   // the refused start did not use up a handle
	}
}

// The emitter's prop API: refused inside a frame and before any frame; stamped with the last frame's id.
static void testEmitterApi()
{
	MemSink sink;
	TriggerEmitter em(sink);
	const float pos[3] = {1, 2, 3}, q[4] = {0, 0, 0, 1};
	CHECK(em.propStart(0, 1, 0, "ART_DEF_VEFFECT_TANK_TREADS", pos, q, 0.1f, 1400, 1, 0) == 0);   // no frame yet
	std::string why;
	em.beginFrame(5, kDt, why);
	CHECK(em.propStart(0, 1, 0, "ART_DEF_VEFFECT_TANK_TREADS", pos, q, 0.1f, 1400, 1, 0) == 0);   // inside a frame
	em.endFrame();
	const uint32_t h = em.propStart(0, 1, 0, "ART_DEF_VEFFECT_TANK_TREADS", pos, q, 0.1f, 1400, 1, 0);
	CHECK(h == 1);
	CHECK(em.propStart(0, 1, 0, "X_$(TERRAIN)", pos, q, 0.1f, 1400, 1, 0) == 0);
	CHECK(em.propStart(-1, 1, 0, "ART_DEF_VEFFECT_TANK_TREADS", pos, q, 0.1f, 1400, 1, 0) == 0);   // no owner (R7)
	CHECK(em.propStart(0, 1, 0, "ART_DEF_VEFFECT_TANK_TREADS", pos, q, 0.0f, 1400, 1, 0) == 0);    // scale 0
	const float nanPos[3] = {NAN, 0, 0};
	CHECK(!em.propMove(h, 0, 1, 0, nanPos, q));
	CHECK(em.propMove(h, 0, 1, 0, pos, q));
	CHECK(em.propStop(h, 0, 1, 0));
	CHECK(!em.propStop(0, 0, 1, 0));
	CHECK(sink.recs.size() == 3);
	for(const VPTrigRecord& r : sink.recs)
		CHECK(r.frameId == 5);
	CHECK(em.counters().propRefused == 7);
	CHECK(sink.bad == 0);
}

// foldXform: the extras' turn about the pivot, scale and lift, folded into the frame, give the bone exactly where
// ApplyUnitXforms puts the drawn point: w -> P + s Rz(d) (w - P) + lift z.
static void testFold()
{
	FakeBones b;
	b.local["B"] = {3, -2, 7};
	c5r::units::MemberArt m = member("M", "fx_atl.ftsxml", 0.5f);
	c5r::unitanim::PoseProgram p = sample(1000, 0);
	PropFigure f = fig(0, 0, 0, m, p, 10, 20, 0.3f);
	f.frame.z = 4;
	float w0[3], q0[4];
	std::string why;
	CHECK(b.boneWorld(f, "B", w0, q0, why));
	const float P[3] = {12, 18, 3}, d = 1.2f, s = 1.5f, lift = 2.0f;
	float want[3];
	const float c = cosf(d), sn = sinf(d);
	want[0] = P[0] + s * (c * (w0[0] - P[0]) - sn * (w0[1] - P[1]));
	want[1] = P[1] + s * (sn * (w0[0] - P[0]) + c * (w0[1] - P[1]));
	want[2] = P[2] + s * (w0[2] - P[2]) + lift;
	foldXform(f.frame, P, d, s, lift);
	float w1[3], q1[4];
	CHECK(b.boneWorld(f, "B", w1, q1, why));
	CHECK(fabsf(w1[0] - want[0]) < 1e-3f && fabsf(w1[1] - want[1]) < 1e-3f && fabsf(w1[2] - want[2]) < 1e-3f);
	CHECK(fabsf(f.frame.yaw - (0.3f + d)) < 1e-6f && fabsf(f.frame.scale - 0.75f) < 1e-6f);
	PropFigure g = fig(0, 0, 0, m, p, 10, 20, 0.3f);
	foldXform(g.frame, P, 0, 0.0f, 0);   // a bad scale: unchanged
	CHECK(g.frame.x == 10 && g.frame.scale == 0.5f);
}

int main(int argc, char** argv)
{
	(void)argc;
	(void)argv;
	testListed();
	testTreadLoops();
	testOverlapAndView();
	testFight();
	testLimits();
	testEmitterApi();
	testFold();
#ifdef PROPS_TEST_INJECT_FAIL
	static volatile bool injected = false;
	CHECK(injected);
	printf("FAIL injected\n");
#endif
	printf("test_walk_effects: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
