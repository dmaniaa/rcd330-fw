// Stock source: display/cache/vmediabrowsecache.cpp
//
// VMediaBrowseCache (typeinfo "17VMediaBrowseCache", vtable 0x0044b600,
// 0x38 bytes, singleton 0x002c19f0 at 0x00a0f55c): the entries of the
// folder the media browser (0x4f) shows for USB / SD / iPod. It holds one
// 0xac-byte record per folder entry and fetches the folder in windows of
// at most 20: each stored window asks the daemon for the next one
// (MSG_MEDIA_BROWSE_LIST_UPDATE) until the whole folder is cached.
//
// Its base (vtable 0x0044b730, 0x002c3024; name unknown) keeps the window
// bookkeeping as uint16 fields; ours folds it into this class.
//
// Portable C++98 (host-tested): the stock cache reads the window entries
// from VMediaProxy (0x000d5a4c), sends the update through VMediaProxy
// (0x000d6b94) and calls the browse page (FindPage(0x4f) 0x00113b74 /
// 0x00113c60). Ours gets the entries as an argument and reaches the proxy
// and the page through VMediaBrowseCacheClient (DEVIATION: testability).
//
// Threading: VDisplayTask thread only (the browse page).
#ifndef RCD330_HMI_DISPLAY_CACHE_VMEDIABROWSECACHE_H
#define RCD330_HMI_DISPLAY_CACHE_VMEDIABROWSECACHE_H

#include <stdint.h>

#include <vector>

// One cached folder entry (0xac bytes; the first 0xa8 are the daemon's
// MSG_MEDIA_APP_BROWSE_ENTRY_INFO_RET record). Field names are ours.
struct MediaBrowseCacheEntry {
    int32_t type;          // +0x00: 1 / 2 folder kinds, 3 file (see the page)
    int32_t value4;        // +0x04
    int32_t value8;        // +0x08 (slot 0x44 overwrites it)
    uint8_t name_len;      // +0x0c
    int32_t value10;       // +0x10
    uint8_t name[0x92];    // +0x14: 0x91 bytes copied, NUL kept
    uint16_t index;        // +0xa6: the entry's 0-based index in the folder
    uint8_t valid;         // +0xa8
};

// What the cache calls outside itself. Name is ours.
class VMediaBrowseCacheClient {
public:
    // VMediaProxy::OnBrowseUpdate(device, start (1-based), count).
    virtual void RequestBrowseUpdate(uint8_t device, uint16_t start, uint8_t count) = 0;
    // VMediaBrwPage::SetFirstIndexOffsetCb / SetCachingStatusCb, when the
    // browse page exists.
    virtual void CacheWindowChanged(uint16_t first_index, bool caching) = 0;

protected:
    ~VMediaBrowseCacheClient() {}
};

class VMediaBrowseCache {
public:
    // 0x002c19f0: the singleton (created on first use).
    static VMediaBrowseCache* Instance();

    VMediaBrowseCache();
    virtual ~VMediaBrowseCache();

    void SetClient(VMediaBrowseCacheClient* client) { m_client = client; }

    // Slot 0x18: entries [index, index + count) at *out (index is counted
    // after the leading offset). -1 when nothing is cached or past the end.
    virtual int GetEntry(uint16_t index, uint16_t count, const MediaBrowseCacheEntry** out) const;
    // Slot 0x1c (base 0x002c2fdc): adds the leading offset to *index.
    virtual int AddOffset(uint16_t* index) const;
    // Slot 0x20: forgets the folder (device 0xff).
    virtual void Clear();
    // Slot 0x24: a new folder of `total` entries on `device`.
    virtual int Init(uint8_t device, uint16_t total, uint16_t mode);
    // Slot 0x2c: stores `count` entries from `start` (0-based). mode 1: a
    // fetched window (the first, or the one requested last), which may
    // request the next window; mode 0: a refresh inside the cached range.
    // entries: count records of 0xa8 bytes. Returns 1 while a forward
    // fetch is pending, 0 when not, -1 for a window that does not fit.
    virtual int Store(uint16_t start, uint16_t count, int mode, const uint8_t* entries);
    // Slot 0x30: the uint16 at +0x16.
    virtual int SetMode(uint16_t mode);
    // Slot 0x34: the number of cached entries.
    virtual uint16_t GetCachedCount() const { return m_cached_count; }
    // Slot 0x38: the folder key of the path info (kind, level, sub).
    virtual int SetPathKey(int32_t kind, int32_t level, int32_t sub);
    // Slot 0x40: subtracts the leading offset from *index (-1 when below).
    virtual int SubOffset(uint16_t* index) const;
    // Slot 0x44: sets value8 of a cached entry.
    virtual int SetEntryValue8(uint16_t index, int32_t value);
    // Slot 0x48: no further windows are requested.
    virtual int StopFetch();

    uint16_t GetTotal() const { return m_total; }
    uint16_t GetFirstIndex() const { return m_first_index; }
    uint8_t GetDevice() const { return m_device; }

private:
    // 0x002c1a38: resizes the entry vector to the total.
    void ResizeEntries();
    void CopyEntries(uint16_t start, uint16_t count, const uint8_t* entries);

    VMediaBrowseCacheClient* m_client;
    // Base (0x002c3024) fields.
    uint16_t m_req_start;     // +0x04: the window asked for last
    uint16_t m_req_count;     // +0x06
    uint16_t m_cached_first;  // +0x08
    uint16_t m_cached_last;   // +0x0a
    uint16_t m_total;         // +0x0c
    uint16_t m_first_index;   // +0x0e
    uint16_t m_cached_count;  // +0x10
    uint16_t m_offset;        // +0x12: leading rows before the entries
    uint16_t m_forward;       // +0x14: fetching forward
    uint16_t m_mode;          // +0x16
    // VMediaBrowseCache fields.
    int32_t m_kind;           // +0x18
    int32_t m_level;          // +0x1c
    int32_t m_sub;            // +0x20
    uint8_t m_device;         // +0x24 (0xff: none)
    int32_t m_stopped;        // +0x28
    std::vector<MediaBrowseCacheEntry> m_entries;   // +0x2c
};

#endif
