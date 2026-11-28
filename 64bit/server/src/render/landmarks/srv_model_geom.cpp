// srv_model_geom.cpp - the geometry section's reader (ticket 4879; srv_model_geom.h, city-renderer.md 13). Written
// 2026-11-18 for this repository (GPL-3.0-or-later). Ticket 0791 (2026-11-26): buffers that leave the section are kept.
#include "srv_model_geom.h"
#include "shell_model_tap.h"
#include <cstdio>
#include <cstring>

namespace srvmodels {

namespace {
uint64_t Key(uint64_t hash, uint32_t kind) { return hash ^ ((uint64_t)kind << 62); }
}  // namespace

ModelGeomReader::~ModelGeomReader()
{
	if(m_view)
		UnmapViewOfFile(m_view);
	if(m_map)
		CloseHandle(m_map);
}

bool ModelGeomReader::open()
{
	if(m_view)
		return true;
	wchar_t n[64];
	_snwprintf_s(n, _countof(n), _TRUNCATE, VPSHELL_MODELGEOM_FMT, m_pid);
	m_map = OpenFileMappingW(FILE_MAP_READ, FALSE, n);
	if(!m_map)
		return false;   // the compositor makes it when it first sees a CPU-built mesh
	m_view = (const uint8_t*)MapViewOfFile(m_map, FILE_MAP_READ, 0, 0, 0);
	if(!m_view)
	{
		CloseHandle(m_map);
		m_map = nullptr;
		return false;
	}
	MEMORY_BASIC_INFORMATION mbi = {};
	VirtualQuery(m_view, &mbi, sizeof(mbi));
	m_size = mbi.RegionSize;
	m_c.open = true;
	return true;
}

std::string ModelGeomReader::takeNote()
{
	std::string s;
	s.swap(m_note);
	return s;
}

bool ModelGeomReader::poll(ModelLayer& layer)
{
	m_c.polls++;
	if(!open())
		return false;
	if(m_size < VPSHELL_MODELGEOM_DATA_OFFSET)
		return false;
	const VPModelGeomHeader* h = (const VPModelGeomHeader*)m_view;
	const uint32_t seq0 = h->seq;
	MemoryBarrier();
	if((seq0 & 1) || h->generation == m_lastGen)
		return false;
	VPModelGeomHeader hd;
	memcpy(&hd, h, sizeof(hd));
	if(hd.magic != VPSHELL_MODELGEOM_MAGIC || hd.version != VPSHELL_MODELGEOM_VERSION || hd.headerBytes != sizeof(VPModelGeomHeader) ||
	   hd.entryBytes != sizeof(VPModelGeomEntry) || hd.maxEntries != VPSHELL_MODELGEOM_MAX_ENTRIES ||
	   hd.dataOffset != VPSHELL_MODELGEOM_DATA_OFFSET || (uint64_t)hd.dataOffset + hd.dataBytes > m_size)
	{
		if(m_note.empty())
			m_note = "the geometry section's header does not hold (magic, version, sizes): nothing read";
		m_c.refusedBounds++;
		m_lastGen = hd.generation;
		return false;
	}
	std::vector<VPModelGeomEntry> es(VPSHELL_MODELGEOM_MAX_ENTRIES);
	memcpy(es.data(), m_view + sizeof(VPModelGeomHeader), es.size() * sizeof(VPModelGeomEntry));
	MemoryBarrier();
	if(h->seq != seq0)
	{
		m_c.torn++;
		return false;
	}
	m_c.reads++;
	bool changed = false;
	std::set<uint64_t> present;
	std::map<std::pair<uint32_t, uint64_t>, uint64_t> sizes;   // ticket 0791: this read's entries' bytes
	const uint8_t* data = m_view + hd.dataOffset;
	std::vector<uint8_t> buf;
	for(const VPModelGeomEntry& e : es)
	{
		if(e.kind != VPMGEOM_KIND_INDEX32 && e.kind != VPMGEOM_KIND_VERTEX)
			continue;
		present.insert(Key(e.hash, e.kind));
		sizes[{e.kind, e.hash}] = e.bytes;
		// ticket 0791: a kept buffer the section names again (the compositor copied it again: same content, same hash)
		auto kt = m_kept.find({e.kind, e.hash});
		if(kt != m_kept.end())
		{
			m_c.keptBytes -= kt->second.bytes;
			m_kept.erase(kt);
			if(layer.holdsGeometry(e.kind, e.hash))
				m_c.returned++;
		}
		if(layer.holdsGeometry(e.kind, e.hash) || m_refused.count({Key(e.hash, e.kind), e.generation}))
			continue;
		if((uint64_t)e.offset + e.bytes > hd.dataBytes)
		{
			m_c.refusedBounds++;
			m_refused.insert({Key(e.hash, e.kind), e.generation});
			if(m_note.empty())
				m_note = "an entry past the section's data (bounds): refused";
			continue;
		}
		buf.assign(data + e.offset, data + e.offset + e.bytes);
		MemoryBarrier();
		if(h->seq != seq0)
		{
			m_c.torn++;
			return changed;   // the compositor wrote meanwhile: read again at the next poll (m_lastGen not moved)
		}
		const c5r::Status st = layer.addGeometry(e.kind, e.hash, e.stride, buf.data(), buf.size());
		if(st.ok())
		{
			m_c.added++;
			m_c.copiedBytes += e.bytes;
			changed = true;
			continue;
		}
		m_refused.insert({Key(e.hash, e.kind), e.generation});
		if(st.code == c5r::Err::Unsupported)
			m_c.refusedOversize++;
		else if(st.str().find("hash") != std::string::npos)
			m_c.refusedHash++;
		else
			m_c.refusedLayout++;
		if(m_note.empty())
			m_note = "a geometry entry refused: " + st.str();
	}
	// held by the layer, no longer an entry: kept (ticket 0791), or released when nothing is kept (keepBytes 0)
	std::vector<std::pair<uint32_t, uint64_t>> held;
	layer.heldGeometry(held);
	{
		// a kept buffer the layer no longer holds (released by someone else: a new layer, an offline load) is forgotten
		const std::set<std::pair<uint32_t, uint64_t>> h(held.begin(), held.end());
		for(auto it = m_kept.begin(); it != m_kept.end();)
			if(!h.count(it->first))
			{
				m_c.keptBytes -= it->second.bytes;
				it = m_kept.erase(it);
			}
			else
				++it;
	}
	for(const auto& k : held)
	{
		if(present.count(Key(k.second, k.first)) || m_kept.count(k))
			continue;
		if(!m_keepBytes)
		{
			layer.releaseGeometry(k.first, k.second);
			m_c.released++;
			changed = true;
			continue;
		}
		Kept kp;
		auto sz = m_sizes.find(k);
		if(sz != m_sizes.end())
			kp.bytes = sz->second;
		else
		{
			// held before this reader saw it as an entry (a new EXE pid's reader, an offline load): its size from the layer
			std::vector<uint8_t> b;
			if(layer.geometryBytes(k.first, k.second, nullptr, &b))
				kp.bytes = b.size();
		}
		kp.order = ++m_keptOrder;
		m_kept[k] = kp;
		m_c.keptBytes += kp.bytes;
		m_c.kept++;
	}
	// the bound: past it the buffer that left the section first is released (the EXE's own draw stays; the server draws
	// it again once the compositor copies it again)
	while(m_c.keptBytes > m_keepBytes && !m_kept.empty())
	{
		auto oldest = m_kept.begin();
		for(auto it = m_kept.begin(); it != m_kept.end(); ++it)
			if(it->second.order < oldest->second.order)
				oldest = it;
		layer.releaseGeometry(oldest->first.first, oldest->first.second);
		m_c.keptBytes -= oldest->second.bytes;
		m_kept.erase(oldest);
		m_c.released++;
		m_c.keptEvicted++;
		changed = true;
		if(!m_evictNoted && m_note.empty())
		{
			m_evictNoted = true;
			char b[200];
			_snprintf_s(b, sizeof(b), _TRUNCATE,
			            "the kept CPU-built buffers passed their bound of %llu MB (render_models_geom_keep_mb): the oldest released "
			            "(ticket 0791, logged once)",
			            (unsigned long long)(m_keepBytes >> 20));
			m_note = b;
		}
	}
	m_sizes.swap(sizes);
	m_c.keptNow = (uint32_t)m_kept.size();
	if(m_c.keptBytes > m_c.keptBytesMax)
		m_c.keptBytesMax = m_c.keptBytes;
	m_lastGen = hd.generation;
	m_c.generation = hd.generation;
	m_c.entries = (uint32_t)present.size();
	return changed;
}

}  // namespace srvmodels
