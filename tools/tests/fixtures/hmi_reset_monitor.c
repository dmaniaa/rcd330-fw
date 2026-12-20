/* The stock vmf_rcv buffer holds only 288 bytes. App preferences need 753. */
#include <stdint.h>
#include <stdio.h>

int nw_vmf_connect(const char*, int, int, short, unsigned short);
int nw_vmf_register_msg_group(int, unsigned short, const unsigned char*);
int nw_vmf_receive(char, void*, unsigned short);

int main(void) {
    const uint8_t groups[] = {143, 140, 114, 113, 62, 34, 130, 196};
    uint8_t packet[4096];
    int handle = nw_vmf_connect("reset_monitor", 0, 0, 100, sizeof(packet));
    if (handle < 1 || nw_vmf_register_msg_group(handle, sizeof(groups), groups)) return 1;
    puts("ready");
    fflush(stdout);
    while (nw_vmf_receive(handle, packet, sizeof(packet)) > 0) {
        unsigned group = packet[20], sub = packet[21], len = packet[24] | packet[25] << 8;
        if (len > sizeof(packet) - 26) return 2;
        if ((group == 143 && sub != 34) || (group == 140 && sub != 1) ||
            (group == 114 && sub != 202) || (group == 62 && sub != 0)) continue;
        printf("%u %u ", group, sub);
        for (unsigned i = 0; i < len; ++i) printf("%02x", packet[26 + i]);
        putchar('\n');
        fflush(stdout);
    }
    return 3;
}
