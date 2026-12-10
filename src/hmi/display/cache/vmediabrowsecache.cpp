// Stock source: display/cache/vmediabrowsecache.cpp
#include "display/cache/vmediabrowsecache.h"

#include <string.h>

namespace {

const uint16_t kWindow = 0x14;   // entries per MSG_MEDIA_BROWSE_LIST_UPDATE
const size_t kRecordSize = 0xa8; // one daemon entry record

int32_t ReadInt(const uint8_t* p) {
    int32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

} // namespace

// 0x002c19f0 VMediaBrowseCache::Instance
VMediaBrowseCache* VMediaBrowseCache::Instance() {
    static VMediaBrowseCache cache;
    return &cache;
}

// 0x002c1980 VMediaBrowseCache::VMediaBrowseCache
VMediaBrowseCache::VMediaBrowseCache()
    : m_client(0), m_req_start(0), m_req_count(0), m_cached_first(0), m_cached_last(0), m_total(0),
      m_first_index(0), m_cached_count(0), m_offset(0), m_forward(0), m_mode(0), m_kind(0), m_level(0),
      m_sub(0), m_device(0xff), m_stopped(0) {}

// 0x002c1930 VMediaBrowseCache::~VMediaBrowseCache
VMediaBrowseCache::~VMediaBrowseCache() {}

// Stock 0x002c1374 VMediaBrowseCache::GetEntry (vtable slot; no decompile export).
int VMediaBrowseCache::GetEntry(uint16_t index, uint16_t count, const MediaBrowseCacheEntry** out) const {
    if (out == 0 || m_cached_count == 0) return -1;
    if (static_cast<int>(index) + count > m_total) return -1;
    const size_t at = static_cast<uint16_t>(index + m_offset);
    // DEVIATION: stock indexes the vector unchecked; ours refuses a slot
    // past it (the vector is sized to the total, so only a corrupt offset).
    if (at >= m_entries.size()) return -1;
    *out = &m_entries[at];
    return 0;
}

// Stock 0x002c2fdc VMediaBrowseCache::AddOffset (vtable slot; no decompile export).
int VMediaBrowseCache::AddOffset(uint16_t* index) const {
    if (index == 0) return -1;
    *index = static_cast<uint16_t>(*index + m_offset);
    return 0;
}

// Stock 0x002c1564 VMediaBrowseCache::Clear (vtable slot; no decompile export).
void VMediaBrowseCache::Clear() {
    m_req_start = 0;
    m_req_count = 0;
    m_cached_first = 0;
    m_cached_last = 0;
    m_total = 0;
    m_first_index = 0;
    m_cached_count = 0;
    m_offset = 0;
    m_forward = 0;
    m_mode = 0;
    m_kind = 0;
    m_level = 0;
    m_sub = 0;
    m_device = 0xff;
    m_stopped = 0;
    m_entries.clear();
}

// Stock 0x002c1ac4 VMediaBrowseCache::Init (vtable slot; no decompile export).
int VMediaBrowseCache::Init(uint8_t device, uint16_t total, uint16_t mode) {
    m_device = device;
    m_total = total;
    m_mode = mode;
    if (total != 0) ResizeEntries();
    return 0;
}

// 0x002c1a38 VMediaBrowseCache::ResizeEntries
void VMediaBrowseCache::ResizeEntries() {
    MediaBrowseCacheEntry blank;
    memset(&blank, 0, sizeof(blank));
    m_entries.resize(m_total, blank);
}

// Store's copy loop (0x002c15dc, both modes).
void VMediaBrowseCache::CopyEntries(uint16_t start, uint16_t count, const uint8_t* entries) {
    if (entries == 0) return;
    for (uint16_t i = 0; i < count; ++i) {
        const uint16_t at = static_cast<uint16_t>(start + i);
        // DEVIATION: stock writes past the vector for a window beyond the
        // total; ours stops there.
        if (at >= m_entries.size()) return;
        const uint8_t* r = entries + static_cast<size_t>(i) * kRecordSize;
        MediaBrowseCacheEntry& e = m_entries[at];
        e.type = ReadInt(r);
        e.value4 = ReadInt(r + 4);
        e.value8 = ReadInt(r + 8);
        e.name_len = r[0x0c];
        e.value10 = ReadInt(r + 0x10);
        memcpy(e.name, r + 0x14, 0x91);
        e.index = at;
        e.valid = 1;
    }
}

// 0x002c15dc VMediaBrowseCache::Store
int VMediaBrowseCache::Store(uint16_t start, uint16_t count, int mode, const uint8_t* entries) {
    if (start > m_total) return -1;
    if (mode == 1) {
        if (m_req_start == 0 && m_req_count == 0) {
            m_req_start = start;
            m_req_count = count;
            m_cached_first = start;
            m_cached_last = static_cast<uint16_t>(start + count - 1);
        } else if (m_req_start != start) {
            return -1;
        }
        if (m_req_count != count) return -1;
        CopyEntries(start, count, entries);
        m_cached_count = static_cast<uint16_t>(m_cached_last + 1 - m_cached_first);
        m_first_index = m_cached_first;
        if (m_client != 0) m_client->CacheWindowChanged(m_first_index, m_cached_count < m_total);
        if (m_cached_count < m_total && m_stopped == 0) {
            m_forward = m_cached_first == 0 ? 1 : 0;
            const int last_index = m_total - 1;
            if (last_index == m_cached_last) {
                m_forward = 0;
            } else if (m_forward != 0) {
                const int next = m_cached_last + 1;
                const uint16_t n = (m_cached_last + 0x13 < last_index)
                                       ? kWindow
                                       : static_cast<uint8_t>(m_total - next);
                if (m_client != 0) {
                    m_client->RequestBrowseUpdate(m_device, static_cast<uint16_t>(next + 1),
                                                  static_cast<uint8_t>(n));
                }
                m_req_start = static_cast<uint16_t>(next);
                m_req_count = n;
                m_cached_last = static_cast<uint16_t>(m_cached_last + n);
                return m_forward != 0;
            }
            const int back = m_cached_first - kWindow;
            const uint16_t from = static_cast<uint16_t>(back < 0 ? 0 : back);
            const uint16_t n = static_cast<uint8_t>(m_cached_first - from);
            if (m_client != 0) {
                m_client->RequestBrowseUpdate(m_device, static_cast<uint16_t>(from + 1), static_cast<uint8_t>(n));
            }
            m_req_start = from;
            m_req_count = n;
            m_cached_first = from;
        }
    } else if (mode == 0) {
        if (start < m_cached_first || start > m_cached_last) return -1;
        if (static_cast<int>(m_cached_last - start) + 1 < count) return -1;
        CopyEntries(start, count, entries);
    }
    return m_forward != 0;
}

// Stock 0x002c13d8 VMediaBrowseCache::SetMode (vtable slot; no decompile export).
int VMediaBrowseCache::SetMode(uint16_t mode) {
    m_mode = mode;
    return 0;
}

// Stock 0x002c13e4 VMediaBrowseCache::SetPathKey (vtable slot; no decompile export).
int VMediaBrowseCache::SetPathKey(int32_t kind, int32_t level, int32_t sub) {
    m_kind = kind;
    m_level = level;
    m_sub = sub;
    return 0;
}

// Stock 0x002c14e8 VMediaBrowseCache::SubOffset (vtable slot; no decompile export).
int VMediaBrowseCache::SubOffset(uint16_t* index) const {
    if (index == 0) return -1;
    if (*index < m_offset) return -1;
    *index = static_cast<uint16_t>(*index - m_offset);
    return 0;
}

// Stock 0x002c1514 VMediaBrowseCache::SetEntryValue8 (vtable slot; no decompile export).
int VMediaBrowseCache::SetEntryValue8(uint16_t index, int32_t value) {
    if (index < m_first_index) return -1;
    if (index >= m_first_index + m_cached_count) return -1;
    m_entries[index].value8 = value;
    return 0;
}

// Stock 0x002c1554 VMediaBrowseCache::StopFetch (vtable slot; no decompile export).
int VMediaBrowseCache::StopFetch() {
    m_stopped = 1;
    return 0;
}
