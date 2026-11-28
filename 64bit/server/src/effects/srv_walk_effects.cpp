// srv_walk_effects.cpp - the server's prop route (ticket 0795; srv_walk_effects.h). Hand-written for this repository.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "srv_walk_effects.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

#include "c5models/art.h"
#include "vp_walk_effects.h"

namespace srveffects {

void foldXform(c5r::effects::FigureFrame& f, const float pivot[3], float d, float s, float lift)
{
	if(!(s > 0) || !std::isfinite(s) || !std::isfinite(d) || !std::isfinite(lift))
		return;
	const float c = std::cos(d), sn = std::sin(d);
	const float tx = f.x - pivot[0], ty = f.y - pivot[1], tz = f.z - pivot[2];
	f.x = pivot[0] + s * (c * tx - sn * ty);
	f.y = pivot[1] + s * (sn * tx + c * ty);
	f.z = pivot[2] + s * tz + lift;
	f.yaw += d;
	f.scale = (f.scale > 0 && std::isfinite(f.scale) ? f.scale : 1.0f) * s;
}

bool PoserBones::boneWorld(const PropFigure& f, const std::string& bone, float pos[3], float orient[4], std::string& why)
{
	if(!f.member || !f.program)
	{
		why = "no member art or pose program";
		return false;
	}
	return p_.boneWorld(*f.member, *f.program, bone, f.frame, pos, orient, &why);
}

static bool sameNoCase(const std::string& a, const char* b)
{
	size_t i = 0;
	for(; i < a.size() && b[i]; ++i)
		if(std::toupper((unsigned char)a[i]) != std::toupper((unsigned char)b[i]))
			return false;
	return i == a.size() && b[i] == 0;
}

int WalkEffects::listed(const std::string& name)
{
	for(int i = 0; i < VP_WALK_EFFECT_COUNT; ++i)
		if(sameNoCase(name, kVpWalkEffectNames[i]))
			return i;
	return -1;
}

const std::vector<WalkEffects::PropTrig>& WalkEffects::propsOf(const c5m::TriggerSystem* ts)
{
	auto it = cache_.find(ts);
	if(it != cache_.end())
		return it->second;
	std::vector<PropTrig>& v = cache_[ts];
	for(const c5m::FtsTrigger& t : ts->triggers)
	{
		if(t.type != c5m::TriggerType::Effect || !(t.duration > 0) || !std::isfinite(t.time) || !std::isfinite(t.duration))
			continue;
		auto ev = t.attrs.find("event");
		if(ev == t.attrs.end())
			continue;
		const int n = listed(ev->second);
		if(n < 0)
			continue;
		PropTrig p;
		p.ec = t.ec;
		p.id = t.id;
		p.time = t.time;
		p.duration = t.duration;
		p.name = n;
		auto bo = t.attrs.find("bone");
		if(bo != t.attrs.end())
			p.bone = bo->second;
		v.push_back(p);
	}
	return v;
}

bool WalkEffects::stop(Live& l, const Key& k)
{
	if(em_.propStop(l.handle, std::get<0>(k), std::get<1>(k), std::get<2>(k)))
	{
		++c_.stops;
		return true;
	}
	++c_.stopRefused;
	return false;
}

static float turnOf(const float a[4], const float b[4])
{
	const float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
	return 1.0f - std::fabs(d);
}

void WalkEffects::frame(const std::vector<PropFigure>& figs, double dt)
{
	++frameNo_;
	++c_.frames;
	if(std::isfinite(dt) && dt > 0)
		now_ += dt;
	want_.clear();
	// 1. the active props (stock's overlap rule), one Want per key (the first trigger found names the record's identity)
	std::set<Key> seenKeys;
	for(const PropFigure& f : figs)
	{
		if(!f.member || !f.program)
			continue;
		++c_.figures;
		for(const c5r::unitanim::PoseNode& n : f.program->nodes)
		{
			if(n.kind != c5r::unitanim::PoseNode::Sample || !std::isfinite(n.t))
				continue;
			bool taken = false;
			for(const c5m::ResolvedTrigger& rt : f.member->files.timed_triggers)
			{
				const std::string file = c5m::basename_lower(rt.file.name);
				const c5m::TriggerSystem* ts = files_ ? files_(file) : nullptr;
				if(!ts)
				{
					++c_.noFile;
					if(fileSaid_.insert(file).second)
						lines_.push_back("LOUD: units: props (0795): the trigger file " + file + " of " + f.member->member +
						                 " is not known: its props are not drawn by the server");
					continue;
				}
				for(const PropTrig& t : propsOf(ts))
				{
					if(t.ec != n.ec || n.t < t.time - 1e-4f || n.t > t.time + t.duration + 1e-4f)
						continue;
					if(!taken && em_.takesClip(f.player, f.unit, n.ec))
					{
						taken = true;
						++c_.fightTaken;
					}
					if(taken)
						break;
					Key k(f.player, f.unit, f.figure, t.name, t.bone);
					if(!seenKeys.insert(k).second)
						continue;
					Want w;
					w.key = k;
					w.fig = &f;
					w.trig = &t;
					w.clipTime = n.t;
					want_.push_back(w);
				}
				if(taken)
					break;
			}
		}
	}
	c_.active += want_.size();
	// 2. who is posed this frame: new props first, then the longest unposed (posesPerFrame)
	std::vector<size_t> order(want_.size());
	for(size_t i = 0; i < order.size(); ++i)
		order[i] = i;
	auto posedOf = [this](const Want& w) -> uint64_t {
		auto it = live_.find(w.key);
		return it == live_.end() ? 0 : it->second.posed;
	};
	std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return posedOf(want_[a]) < posedOf(want_[b]); });
	size_t poses = 0;
	for(size_t oi : order)
	{
		const Want& w = want_[oi];
		auto it = live_.find(w.key);
		Live* l = it == live_.end() ? nullptr : &it->second;
		if(l)
			l->seen = frameNo_;
		if(p_.posesPerFrame && poses >= p_.posesPerFrame)
		{
			++c_.deferred;
			continue;   // a live prop keeps its pose; a new one waits for the next frame
		}
		if(!l && live_.size() >= p_.maxProps)
		{
			++c_.full;
			if(!fullSaid_)
			{
				fullSaid_ = true;
				lines_.push_back("LOUD: units: props (0795): " + std::to_string(p_.maxProps) + " props live: a prop of " +
				                 std::string(kVpWalkEffectNames[w.trig->name]) + " was not started (counted `full` from now on)");
			}
			continue;
		}
		float pos[3], q[4];
		std::string why;
		++poses;
		if(!bones_ || !bones_->boneWorld(*w.fig, w.trig->bone, pos, q, why))
		{
			++c_.noBone;
			const std::string said = (w.fig->member ? w.fig->member->member : std::string()) + "|" + w.trig->bone;
			if(boneSaid_.insert(said).second)
				lines_.push_back("LOUD: units: props (0795): the bone " + w.trig->bone + " of " +
				                 (w.fig->member ? w.fig->member->member : std::string("?")) + " cannot be posed (" +
				                 (bones_ ? why : std::string("no bone source")) + "): its " + kVpWalkEffectNames[w.trig->name] +
				                 " is not drawn while it cannot");
			continue;
		}
		if(!l)
		{
			const float sc = w.fig->frame.scale > 0 && std::isfinite(w.fig->frame.scale) ? w.fig->frame.scale : 1.0f;
			const uint32_t h = em_.propStart(w.fig->player, w.fig->unit, w.fig->figure, kVpWalkEffectNames[w.trig->name], pos, q,
			                                 sc, w.trig->ec, w.trig->id, w.clipTime);
			if(!h)
			{
				++c_.startRefused;
				continue;
			}
			Live nl;
			nl.handle = h;
			memcpy(nl.pos, pos, sizeof(nl.pos));
			memcpy(nl.orient, q, sizeof(nl.orient));
			nl.sent = now_;
			nl.posed = frameNo_;
			nl.seen = frameNo_;
			live_[w.key] = nl;
			++c_.starts;
			continue;
		}
		l->posed = frameNo_;
		const float dx = pos[0] - l->pos[0], dy = pos[1] - l->pos[1], dz = pos[2] - l->pos[2];
		const bool moved = dx * dx + dy * dy + dz * dz > p_.moveEpsilon * p_.moveEpsilon || turnOf(q, l->orient) > p_.turnEpsilon;
		const bool alive = now_ - l->sent >= p_.keepAlive;
		if(!moved && !alive)
			continue;
		if(em_.propMove(l->handle, w.fig->player, w.fig->unit, w.fig->figure, pos, q))
		{
			memcpy(l->pos, pos, sizeof(l->pos));
			memcpy(l->orient, q, sizeof(l->orient));
			l->sent = now_;
			++(moved ? c_.moves : c_.keepAlives);
		}
		else
			++c_.moveRefused;
	}
	// 3. every live prop not active this frame ends (its interval ended, the figure not drawn, a fight took the clip)
	std::set<std::tuple<int32_t, int32_t, int32_t>> drawn;
	for(const PropFigure& f : figs)
		drawn.insert(std::make_tuple(f.player, f.unit, f.figure));
	for(auto it = live_.begin(); it != live_.end();)
	{
		if(it->second.seen == frameNo_)
		{
			++it;
			continue;
		}
		const bool gone = !drawn.count(std::make_tuple(std::get<0>(it->first), std::get<1>(it->first), std::get<2>(it->first)));
		if(stop(it->second, it->first) && gone)
			++c_.stopsGone;
		it = live_.erase(it);   // a refused stop is not retried: the shell's cap or R6 ends it
	}
	c_.live = live_.size();
	c_.liveMax = (std::max)(c_.liveMax, c_.live);
}

bool WalkEffects::stopAll()
{
	bool ok = true;
	for(auto& kv : live_)
	{
		ok = stop(kv.second, kv.first) && ok;
		++c_.stopAll;
	}
	live_.clear();
	c_.live = 0;
	return ok;
}

}  // namespace srveffects
