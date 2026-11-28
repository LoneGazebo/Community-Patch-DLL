// srv_model_r5.h - which PASSED records of a tap 0789's hand-over rule R5 leaves to the EXE (ticket 0845). Header only,
// included by the layer (srv_model_layer_c5r.cpp, drawsAtP) and by server/tests/render/cities/models_test.cpp (the layer
// is not in that test's link). Written 2026-11-27 for this repository (GPL-3.0-or-later);
// research/05-graphics-composition/city-renderer.md 13.12, model-store.md 1.
//
// R5 (architect-2026-11-25-retained-world.md 6.3) draws at frame P a PASSED record of tap C (C = P - 1) whose key is in
// the identity set P's drops use, on the premise that the compositor drops that key's draw at P (a hand-over: the EXE drew
// it at C, the server draws it at P). A passed record that carries none of NOT_IN_SET, BIT_OFF, UNHASHED and HELD (and is
// not DROPPED) had its key in the set under a latched bit at C and was passed all the same. For a CPU-built mesh (walls,
// the Great Wall, the road and rail bridge: an R32 draw the server draws from the copied buffers, city-renderer.md 13)
// that means one of its two buffers was not an entry of the compositor's geometry section (`cpu_nogeom`: freed by the
// section's LRU or idle rule and not yet copied again, or refused `full`), or the bound shaders' read-back differed
// (`mismatch`). Such a draw was not droppable at C, so at P the compositor passes it again (the entry still missing) or,
// once it is droppable, HOLDS it for one frame (ticket 0788: HoldSeenBefore is false for a key not droppable at C): the
// EXE draws it at P in every case, and R5 drew it a second time (the double of 13.12; 0791 made it last as long as the
// entry is missing, because the kept buffers keep the key in the set).
//
// The cost [C, unit_filter.cpp]: only with the hold off (C5_SHELL_MODEL_HOLD=0, diagnostic) or for a key the hold table
// had no slot for (g_holdFull, logged LOUD once) does the compositor drop the draw at the entry's return frame without a
// hold; that frame then lacks the mesh (the layer counts it, `r5cpu holes=`).
#pragma once

#include <stdint.h>

#include <unordered_set>

#include "shell_model_tap.h"

namespace srvmodels {

// The flags of a record the compositor passed although its key was droppable by the set and the latch at C
inline bool PassedInSetAndLatched(uint8_t flags)
{
	return (flags & (VPMTAP_DRAW_DROPPED | VPMTAP_DRAW_HELD | VPMTAP_DRAW_NOT_IN_SET | VPMTAP_DRAW_BIT_OFF | VPMTAP_DRAW_UNHASHED)) == 0;
}

// Ticket 0845: R5 leaves this record of tap C to the EXE (does not draw it at P): a CPU-built mesh's record passed although
// its key was in the set under a latched bit. Every other record (any record of a key a model file holds; a CPU-built
// one with NOT_IN_SET, BIT_OFF, UNHASHED or HELD; a DROPPED one) is decided by R5 exactly as before.
inline bool R5LeavesToExe(uint8_t flags, bool cpuBuilt) { return cpuBuilt && PassedInSetAndLatched(flags); }

// Ticket 0845: the cost counted exactly (`r5cpu holes=`): the keys whose passed record R5 left to the EXE in one accepted
// tap, and in the next accepted tap, when it is the very next Present, the records of those keys held DROPPED without
// HELD: the compositor dropped the key in that frame without its hold, and the server (which drew the earlier tap there)
// did not draw it. Per accepted tap: holesIn() for each of its CPU-built records, then next(), then leave() for each
// record R5 leaves to the EXE.
class R5CpuHoles
{
public:
	bool isHole(int64_t present, uint64_t key, uint8_t flags) const
	{
		return !m_left.empty() && present == m_present + 1 && (flags & VPMTAP_DRAW_DROPPED) && !(flags & VPMTAP_DRAW_HELD) &&
		       m_left.count(key) != 0;
	}
	void next(int64_t present)
	{
		m_left.clear();
		m_present = present;
	}
	void leave(uint64_t key) { m_left.insert(key); }
	void clear() { next(-1); }
	size_t left() const { return m_left.size(); }

private:
	std::unordered_set<uint64_t> m_left;
	int64_t m_present = -1;
};

}  // namespace srvmodels
