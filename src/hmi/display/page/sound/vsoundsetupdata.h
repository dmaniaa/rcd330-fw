#pragma once
#include <stdint.h>

class VSoundSetupData {
public:
    static VSoundSetupData* Instance();
    // Stock 0x001b47c0 checks the underlying setup pages.
    static bool BackToSource(bool media_setup, bool tuner_setup, int mode) {
        return (media_setup && (mode == 1 || mode == 2)) || (tuner_setup && mode >= 3 && mode <= 8);
    }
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
