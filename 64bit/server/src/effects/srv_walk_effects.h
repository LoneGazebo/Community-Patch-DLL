// srv_walk_effects.h - the server's prop route: the units' model-effect props (the landship's scrolling treads, the gunship's
// blades, the jets' engine fire, the SAM's rockets, held spears, bolts and arrows; shell/common/vp_walk_effects.h) drawn
// at the server's own figures, unit-owned, through route S's trigger stream (ticket 0795, fallback B of 0784, D268;
// research/05-graphics-composition/unit-server-scene.md 19.16). Hand-written for this repository.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The rule (stock's, unit-server-scene.md 19.14.2: the EXE's trigger walk fires every Effect trigger whose interval
// overlaps the frame, and re-posts a lasting bone effect every frame while one does):
//   - per drawn figure per frame, for each Sample node of its pose program (ec, clip time t), every Effect trigger of the
//     member's trigger files on that ec whose name is listed is ACTIVE when time <= t <= time + duration (duration > 0);
//     a clip the fight emitter sends itself for that unit (TriggerEmitter::takesClip: a running fight's Server-class
//     clips, a victory tail) is skipped;
//   - one prop per (player, unit, figure, name, bone) while any trigger of it is active (across the clip's loops and its
//     clip changes: one handle, so the tread's scroll never restarts): EffectStart with FOLLOWS at the bone's world
//     point and orientation (PropBones), at the member's scale, R7's unit-owned form (owner 0, fightSeq 0); EffectMove
//     when the pose moved more than moveEpsilon, turned, or keepAlive seconds passed (the shell's lasting cap counts
//     from the last record of a unit-owned effect); EffectStop when no trigger of it is active, the figure is not drawn
//     (culled, fogged, removed), or a fight takes its clip;
//   - the figure's frame is its drawn placement (UnitPlan::placement after prepare) with the unit extras' turn, scale and
//     lift (ApplyUnitXforms' rule) folded into it, so the bone is where the server draws the figure;
//   - at most maxProps live at once (the shell's table is shared with the fights' effects): a prop past it is not started,
//     counted `full` and named once in a LOUD line; at most posesPerFrame bone posings per frame: new props first, then
//     the props posed longest ago (the others keep their last pose for that frame), counted `deferred`.
// Records go out through the emitter's prop API after its endFrame, stamped with the same frame id (R1). Nothing throws;
// one thread (the frame job's). No EXE address (D83).
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "c5models/logic.h"
#include "c5r/effects/bone_pose.h"
#include "c5r/unitanim/pose_program.h"
#include "c5r/units/art.h"
#include "srv_trigger_emitter.h"

namespace srveffects {

// One figure the server draws this frame.
struct PropFigure
{
	int32_t player = -1, unit = -1, figure = -1;
	const c5r::units::MemberArt* member = nullptr;          // its trigger files and its Scale
	const c5r::unitanim::PoseProgram* program = nullptr;    // this frame's pose program (the controller's)
	c5r::effects::FigureFrame frame;                        // the drawn placement (x, y, z, yaw) and the member's Scale
};

// The unit extras' turn, scale and lift (srvunits::UnitXform with ApplyUnitXforms' pivot) folded into a figure's frame:
// w -> P + s Rz(d) (w - P) + lift z of the drawn point w = sc Rz(yaw) p + T is the frame (yaw + d, P + s Rz(d) (T - P) +
// lift z, sc s). d = the extra's yaw - the placement's yaw (0 without a heading).
void foldXform(c5r::effects::FigureFrame& f, const float pivot[3], float d, float s, float lift);

// The bone's world point and orientation (quaternion x, y, z, w; c5r::effects::rotationQuaternion's convention) of a
// figure; false: not known (why). The product's: c5r::effects::BonePoser (PoserBones below); the tests give their own.
class PropBones
{
public:
	virtual ~PropBones() {}
	virtual bool boneWorld(const PropFigure& f, const std::string& bone, float pos[3], float orient[4], std::string& why) = 0;
};

class PoserBones : public PropBones
{
public:
	explicit PoserBones(c5r::effects::BonePoser& p) : p_(p) {}
	bool boneWorld(const PropFigure& f, const std::string& bone, float pos[3], float orient[4], std::string& why) override;

private:
	c5r::effects::BonePoser& p_;
};

struct PropParams
{
	float moveEpsilon = 0.01f;        // world units: a smaller move of the bone's point is not sent
	float turnEpsilon = 1e-5f;        // 1 - |q . q'|: a smaller turn is not sent
	double keepAlive = 5.0;           // s: a move is sent at least this often (the shell's cap of a unit-owned effect)
	size_t maxProps = 768;            // live props at once (the shell's effect table holds 1024 with the fights')
	size_t posesPerFrame = 512;       // bone posings per frame (0 = no limit)
};

struct PropCounters
{
	uint64_t frames = 0, figures = 0;
	uint64_t active = 0;              // (prop, frame) pairs active
	uint64_t starts = 0, moves = 0, keepAlives = 0, stops = 0;
	uint64_t stopsGone = 0;           // of the stops: the figure was not drawn this frame (culled, fogged, removed)
	uint64_t startRefused = 0;        // the emitter or the sink refused a start (route S not taken, R3): tried again
	uint64_t moveRefused = 0, stopRefused = 0;
	uint64_t noBone = 0;              // an active prop whose bone could not be posed: not started this frame
	uint64_t noFile = 0;              // a member's trigger file not known to the trigger cache
	uint64_t fightTaken = 0;          // Sample nodes skipped because the fight emitter sends that clip
	uint64_t full = 0;                // props not started: maxProps live
	uint64_t deferred = 0;            // (prop, frame) pairs kept at their last pose (posesPerFrame)
	uint64_t stopAll = 0;             // props stopped by stopAll
	size_t live = 0, liveMax = 0;
};

class WalkEffects
{
public:
	explicit WalkEffects(TriggerEmitter& em, const PropParams& p = PropParams()) : em_(em), p_(p) {}
	// The member trigger files by name (the controller's LogicCache, as the routes'); null result: not known (counted).
	void setTriggerFiles(std::function<const c5m::TriggerSystem*(const std::string& file)> f) { files_ = std::move(f); }
	void setBones(PropBones* b) { bones_ = b; }
	// One frame, after the emitter's endFrame of the same frame (dt in seconds, >= 0). `figs`: every figure drawn.
	void frame(const std::vector<PropFigure>& figs, double dt);
	// Every live prop stopped (the route turned off, a reset); false when a stop was refused (the shell's R6 or its cap
	// then ends it).
	bool stopAll();
	size_t live() const { return live_.size(); }
	const PropCounters& counters() const { return c_; }
	std::vector<std::string> takeLines()
	{
		std::vector<std::string> v;
		v.swap(lines_);
		return v;
	}
	// The listed name's index in kVpWalkEffectNames (ASCII case ignored), -1 when not listed.
	static int listed(const std::string& name);

private:
	struct PropTrig
	{
		int32_t ec = 0, id = -1;
		float time = 0, duration = 0;
		int name = -1;                 // index in kVpWalkEffectNames
		std::string bone;
	};
	using Key = std::tuple<int32_t, int32_t, int32_t, int, std::string>;   // player, unit, figure, name, bone
	struct Live
	{
		uint32_t handle = 0;
		float pos[3] = {0, 0, 0};
		float orient[4] = {0, 0, 0, 1};
		double sent = 0;               // the clock of its last record
		uint64_t posed = 0;            // the frame of its last posing
		uint64_t seen = 0;             // the last frame it was active
	};
	struct Want
	{
		Key key;
		const PropFigure* fig = nullptr;
		const PropTrig* trig = nullptr;
		float clipTime = 0;
	};
	const std::vector<PropTrig>& propsOf(const c5m::TriggerSystem* ts);
	bool stop(Live& l, const Key& k);

	TriggerEmitter& em_;
	PropParams p_;
	std::function<const c5m::TriggerSystem*(const std::string&)> files_;
	PropBones* bones_ = nullptr;
	std::map<const c5m::TriggerSystem*, std::vector<PropTrig>> cache_;
	std::map<Key, Live> live_;
	std::set<std::string> boneSaid_, fileSaid_;
	bool fullSaid_ = false;
	uint64_t frameNo_ = 0;
	double now_ = 0;
	PropCounters c_;
	std::vector<std::string> lines_;
	std::vector<Want> want_;
};

}  // namespace srveffects
