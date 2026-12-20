#include "display/page/system_setup/setup_text.h"
#include "display/page/system_setup/vsystemsetup_internalversioninforpage.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>

// 0x0015d7d8 VSysteminternalVersionInforPage::VSysteminternalVersionInforPage
VSysteminternalVersionInforPage::VSysteminternalVersionInforPage() : VSetupTextPage(0xec, 32) {
    hmi_wrapper_igdt_set_text_utf8(0xb2e, "Internal version");
    VBAPProxy::Instance()->OnGetBapVersionInfo();
    VPowerProxy::Instance()->onSendGetVersionInfo();
    struct utsname kernel;
    // Stock 0x0015b520 extracts the release between the first and last hyphens.
    if (uname(&kernel) == 0) {
        char* first = strchr(kernel.release, '-');
        char* last = strrchr(kernel.release, '-');
        if (first && last != first) m_values[1] = QString::fromUtf8(first + 1, last - first - 1);
    }
    m_values[15] = "0.0.0";
    if (FILE* f = fopen("/proc/cmdline", "r")) {
        char token[256];
        while (fscanf(f, "%255s", token) == 1) {
            if (strncmp(token, "uboot_version=", 14) != 0) continue;
            if (char* end = strchr(token + 14, '-')) *end = 0;
            m_values[15] = QString::fromUtf8(token + 14);
            break;
        }
        fclose(f);
    }
}

unsigned VSysteminternalVersionInforPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xec, ev->code) : 0;
}

// 0x0015b730 VSysteminternalVersionInforPage::OnReceiveMsg
void VSysteminternalVersionInforPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    char text[sizeof(msg.data)];
    bool changed = false;
    for (int row = 0; row < 16; ++row) {
        if (!SetupVersionText(msg, row, text, sizeof(text))) continue;
        m_values[row] = QString::fromUtf8(text);
        changed = true;
    }
    if (!changed) return;
    UpdateList();
}

QString VSysteminternalVersionInforPage::Line(int row) const {
    static const char* const labels[] = {"VIP bootloader version:", "UImage version:", "BAP SSW version:",
        "BAP lib version:", "VIP app version:", "HMI spec version:", "Graphic version:", "Text table version:",
        "OPS chart version:", "Diag package version:", "Host app version:", "RACE version:", "TE driver version:",
        "ALPS version:", "NW SSW version:", "Uboot version:"};
    // Stock 0x0015a704 alternates labels and values. Unreported entries stay empty.
    return row % 2 ? m_values[row / 2] : QString::fromUtf8(labels[row / 2]);
}
