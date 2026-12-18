#include "display/page/sound/vsoundsetupdata.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/page/base/pagemanager.h"
#include "display/page/base/basepage.h"
#include "display/igdt/extend/igdt_wrapper.h"

// 0x00249a50 VSoundSetupData::Instance
VSoundSetupData* VSoundSetupData::Instance() {
    static VSoundSetupData data;
    return &data;
}

// 0x00249ab8 VSoundSetupData::SetSoundEntry
void VSoundSetupData::SetSoundEntry(int entry) {
    m_entry = entry;
}

// Shared inline colour selection in the Sound constructors.
void TintSoundItems(uint32_t first, int count, uint32_t pq) {
    const uint32_t tint = VAppConnectProxy::Instance()->GetRegionMode() != 2 ? 0xffe6be00 :
        VPowerProxy::Instance()->GetPlatformType() == 1 ? pq : 0xff1e5aff;
    for (int i = 0; i < count; ++i) hmi_wrapper_igdt_set_color(first + i, tint);
}

unsigned SoundKey(uint8_t screen, unsigned code) {
    const int key = code >> 8;
    if (key < 6 || key > 8) return 0;
    VBasePage* page = VPageManager::Instance()->FindPage(screen);
    if (page) {
        if (key == 7) page->RREUpHandler();
        else if (key == 8) page->RREDnHandler();
        else page->RREPushHandler(code & 15);
    }
    return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
}
