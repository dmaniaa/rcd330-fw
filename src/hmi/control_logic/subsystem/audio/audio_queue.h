#ifndef RCD330_HMI_AUDIO_QUEUE_H
#define RCD330_HMI_AUDIO_QUEUE_H

#include <stdint.h>

// VAudioProxy uses one priority with two history entries. Phone audio
// temporarily replaces the output without entering that history.
class AudioQueue {
public:
    AudioQueue();
    static bool Registered(uint8_t channel);
    static bool IsPhone(uint8_t channel);
    void Insert(uint8_t channel);
    void Remove(uint8_t channel);
    uint8_t Primary() const { return m_primary; }
    uint8_t Output(uint8_t tuner_band) const;
    uint8_t Secondary(uint8_t output) const;

private:
    uint8_t m_primary;
    uint8_t m_previous;
};

#endif
