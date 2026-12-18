#pragma once
#include <stdint.h>

class VSoundSetupData {
public:
    static VSoundSetupData* Instance();
    void SetSoundEntry(int entry);
    int GetSoundEntry() const { return m_entry; }
    bool IsCursorShown() const { return m_cursor; }
    void SetCursorShown(bool shown) { m_cursor = shown; }

private:
    VSoundSetupData() : m_cursor(false), m_entry(0) {}
    bool m_cursor;
    int m_entry;
};

void TintSoundItems(uint32_t first, int count, uint32_t pq = 0xffc00010);
unsigned SoundKey(uint8_t screen, unsigned code);
