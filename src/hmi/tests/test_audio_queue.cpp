#include "control_logic/subsystem/audio/audio_queue.h"
#include "tests/test_runner.h"

static void test_audio_queue() {
    AudioQueue q;
    CHECK_EQ(q.Primary(), 0);
    CHECK_EQ(q.Secondary(0), 1);
    for (int i = 1; i <= 17; ++i) CHECK_EQ(AudioQueue::Registered(i), true);
    q.Insert(1);
    q.Insert(5);
    q.Insert(5);
    q.Insert(18);
    CHECK_EQ(q.Primary(), 5);
    CHECK_EQ(q.Secondary(5), 1);
    CHECK_EQ(q.Secondary(9), 5);
    CHECK_EQ(q.Secondary(14), 5);
    CHECK_EQ(q.Secondary(17), 5);
    q.Insert(7);
    CHECK_EQ(q.Secondary(7), 5);
    q.Remove(1);
    CHECK_EQ(q.Primary(), 7);
    q.Remove(7);
    CHECK_EQ(q.Primary(), 5);
    q.Insert(16);
    q.Remove(5);
    CHECK_EQ(q.Secondary(9), 16);
    CHECK_EQ(q.Secondary(16), 1);
    CHECK_EQ(q.Output(3), 16);
    q.Remove(16);
    CHECK_EQ(q.Output(2), 1);
    CHECK_EQ(q.Output(3), 2);
    CHECK_EQ(q.Primary(), 0);
}

int main() {
    RUN_TEST(test_audio_queue);
    return test_summary();
}
