#include "control_logic/subsystem/audio/audio_queue.h"

// 0x000368ac AudioQueue::AudioQueue
// DEVIATION: fixed depth 2 (0x00036c10 in 0x00046a9c). The separate
// two-priority queue at +0x10 doesn't participate in source selection.
AudioQueue::AudioQueue() : m_primary(0), m_previous(0) {}

// 0x000467c4 AudioQueue::Registered
bool AudioQueue::Registered(uint8_t channel) {
    // All 17 registrations in 0x00046b80 use priority zero.
    return channel >= 1 && channel <= 17;
}

bool AudioQueue::IsPhone(uint8_t channel) {
    return channel == 9 || channel == 14 || channel == 17;
}

// 0x00038610 AudioQueue::Insert
void AudioQueue::Insert(uint8_t channel) {
    if (!Registered(channel) || channel == m_primary) return;
    m_previous = m_primary;
    m_primary = channel;
}

// 0x00037094 AudioQueue::Remove
void AudioQueue::Remove(uint8_t channel) {
    if (channel == m_primary) m_primary = m_previous;
    else if (channel != m_previous) return;
    m_previous = 0;
}

// 0x0004ae7c AudioQueue::Output
// Removing the final entry resets the output to the current tuner band
// (0x00037094), but leaves the history empty.
uint8_t AudioQueue::Output(uint8_t tuner_band) const {
    return m_primary ? m_primary : (tuner_band < 3 ? 1 : 2);
}

// 0x00036d84 AudioQueue::Secondary
uint8_t AudioQueue::Secondary(uint8_t output) const {
    const uint8_t channel = IsPhone(output) ? m_primary : m_previous;
    return channel ? channel : 1; // stock initializes both result slots to FM
}
