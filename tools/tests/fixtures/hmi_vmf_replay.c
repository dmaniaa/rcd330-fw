/* Publishes one bounded, stock-format VMF record from a QEMU guest. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int nw_vmf_connect(const char* name, int, int, short timeout_ms, unsigned short buffer_size);
int nw_vmf_send(char handle, const void* packet);
int nw_vmf_disconnect(char handle);

int main(int argc, char** argv) {
    uint8_t packet[26 + 0xfee] = {2};
    if (argc < 3 || argc - 3 > 0xfee) return 2;
    for (int i = 1; i < argc; ++i) {
        char* end;
        const long value = strtol(argv[i], &end, 10);
        if (end == argv[i] || *end || value < 0 || value > 255) return 2;
        packet[i <= 2 ? 19 + i : 23 + i] = (uint8_t)value;
    }
    const unsigned len = (unsigned)(argc - 3);
    packet[24] = (uint8_t)len;
    packet[25] = (uint8_t)(len >> 8);
    const int handle = nw_vmf_connect("hmi_test_replay", 0, 0, 100, sizeof(packet));
    if (handle < 1) return 1;
    const int result = nw_vmf_send((char)handle, packet);
    nw_vmf_disconnect((char)handle);
    if (result != 0) return 1;
    puts("VMF record sent");
    return 0;
}
