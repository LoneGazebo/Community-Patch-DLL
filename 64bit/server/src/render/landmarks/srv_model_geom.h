// srv_model_geom.h - the server's reader of the geometry section (ticket 4879, epic 0561; research/05-graphics-
// composition/city-renderer.md 13): the CPU-built meshes' buffers (walls, the Great Wall, the road and rail bridge) the
// compositor copied from the EXE into Local\VPShellModelGeom.<pid> (shell_model_tap.h, VPModelGeom*). Written 2026-11-18
// for this repository (GPL-3.0-or-later).
//
// poll(): when the section's generation moved, the header and the entries are copied under the seqlock (seq even and
// unchanged around the copy); each valid entry the layer does not hold is checked (kind, stride, bounds, size) and its
// bytes copied, the seq checked unchanged again (else the poll stops and reads again later: torn), then handed to the
// layer, whose store checks the hash (ModelLayer::addGeometry); a refused entry is not read again until the compositor
// rewrites it (its entry generation).
//
// Ticket 0791 (D269 step E, research/07-architecture-decisions/architect-2026-11-25-retained-world.md 6.3, R2): a buffer
// the layer holds that is no longer an entry (the compositor freed it: unnamed for 18,000 Presents, or the least
// recently named one when the section is full) is KEPT, not released: the layer still holds it under the same hash, so
// the draw that names it again (the EXE draws the wall again, the compositor copies it again under the same content
// hash) is drawn by the server at once, with no "no geometry" tap and no key leaving and re-entering the identity set.
// The kept buffers are bounded by bytes (server.cfg render_models_geom_keep_mb, default kGeomKeepBytesDefault); past
// the bound the one that left the section first is released (counted, LOUD once). A kept buffer named by the section
// again is "returned" (counted). keepBytes 0 = the old rule: released when it leaves the section.
// Nothing of the game is written anywhere (D83): the bytes stay in the server's memory.
#pragma once
#include "srv_models_scene.h"
#include <windows.h>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace srvmodels {

// Ticket 0791: the kept buffers' bound. The section itself holds at most 32 MB by default (VPSHELL_MODELGEOM_KB_DEFAULT);
// a walled city and the Great Wall were 636 KB live (city-renderer.md 13.7), so 256 MB holds every CPU-built mesh of a
// huge map several times over [I]. In the server's 64-bit process only (and its device copies, made at first draw).
static const uint64_t kGeomKeepBytesDefault = 256ull << 20;
static const uint64_t kGeomKeepMbMax = 4096;   // render_models_geom_keep_mb's ceiling

struct GeomCounters
{
	uint64_t polls = 0, reads = 0, added = 0, released = 0, torn = 0;
	uint64_t refusedOversize = 0, refusedLayout = 0, refusedHash = 0, refusedBounds = 0;
	uint64_t copiedBytes = 0;
	bool open = false;
	uint32_t generation = 0, entries = 0;
	// ticket 0791: buffers kept when they left the section (total), kept ones the section named again (no copy, no
	// gap), kept ones released for the bound (LOUD), the kept buffers now and their bytes, the bytes' high-water mark
	uint64_t kept = 0, returned = 0, keptEvicted = 0;
	uint32_t keptNow = 0;
	uint64_t keptBytes = 0, keptBytesMax = 0;
};

class ModelGeomReader
{
public:
	// keepBytes (ticket 0791): the bound of the buffers kept after they left the section; 0 = release them at once
	explicit ModelGeomReader(uint32_t exePid, uint64_t keepBytes = kGeomKeepBytesDefault) : m_pid(exePid), m_keepBytes(keepBytes) {}
	~ModelGeomReader();
	ModelGeomReader(const ModelGeomReader&) = delete;
	ModelGeomReader& operator=(const ModelGeomReader&) = delete;
	// True when the layer's held buffers changed (added or released).
	bool poll(ModelLayer& layer);
	const GeomCounters& counters() const { return m_c; }
	uint64_t keepBytes() const { return m_keepBytes; }
	// The first refusal of each kind, for the log (cleared when read).
	std::string takeNote();

private:
	struct Kept
	{
		uint64_t bytes = 0;
		uint64_t order = 0;   // when it left the section (the oldest is released first past the bound)
	};
	bool open();
	uint32_t m_pid = 0;
	uint64_t m_keepBytes = kGeomKeepBytesDefault;
	HANDLE m_map = nullptr;
	const uint8_t* m_view = nullptr;
	size_t m_size = 0;
	uint32_t m_lastGen = 0;
	std::set<std::pair<uint64_t, uint32_t>> m_refused;   // (hash ^ kind, entry generation)
	std::map<std::pair<uint32_t, uint64_t>, Kept> m_kept;      // ticket 0791: (kind, hash) held, not an entry
	std::map<std::pair<uint32_t, uint64_t>, uint64_t> m_sizes;   // (kind, hash) -> bytes, of every entry seen
	uint64_t m_keptOrder = 0;
	bool m_evictNoted = false;
	GeomCounters m_c;
	std::string m_note;
};

}  // namespace srvmodels
