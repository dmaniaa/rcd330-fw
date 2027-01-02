// Stock source: display/page/etm/vetmhmipicviewerpage.cpp
#include "display/page/etm/vetmhmipicviewerpage.h"

#include <QtCore/QMutex>
#include <QtCore/QMutexLocker>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

namespace {

const uint8_t kScrEtmHmiPicView = 0x38;
const uint16_t kEidxPicViewer = 0x41u;
const uint32_t kTagPicViewerTouch = 0x100003u;

struct PicCacheSlot {
    int32_t index;
    uint16_t w;
    uint16_t h;
    uint8_t* buf;
};

QMutex g_picViewerMutex;
PicCacheSlot g_picSlots[3] = {{-1, 0, 0, 0}, {-1, 0, 0, 0}, {-1, 0, 0, 0}};
VETMHmiPicViewPage* g_picViewerOwner = 0; // guards deferred-delete dtor from clobbering a live page

// 0x0022a5e0 scr_etm_hmi_pic_viewer_set_image_info
bool PicViewerRuntimeImageDraw(uint16_t eidx, void (*draw)(const IgdtRuntimeImage&, void*),
                               void* draw_ctx, void* ctx) {
    (void)ctx;
    if (eidx != kEidxPicViewer || !draw) return false;
    QMutexLocker lock(&g_picViewerMutex);
    if (!g_picViewerOwner) return false;
    for (int i = 0; i < 3; ++i) {
        if (g_picSlots[i].buf && g_picSlots[i].w > 0 && g_picSlots[i].h > 0) {
            IgdtRuntimeImage img = {g_picSlots[i].w, g_picSlots[i].h, g_picSlots[i].buf};
            draw(img, draw_ctx);
            return true;
        }
    }
    return false;
}

void FreePicSlotsLocked() {
    for (int i = 0; i < 3; ++i) {
        delete[] g_picSlots[i].buf;
        g_picSlots[i].buf = 0;
        g_picSlots[i].w = 0;
        g_picSlots[i].h = 0;
        g_picSlots[i].index = -1;
    }
}

} // namespace

// 0x0022b6d8 VETMHmiPicViewPage::VETMHmiPicViewPage
VETMHmiPicViewPage::VETMHmiPicViewPage()
    : m_count(0),
      m_index(0),
      m_paths(),
      m_rre_pushed(0) {
    SetScreenId(kScrEtmHmiPicView);
    {
        QMutexLocker lock(&g_picViewerMutex);
        FreePicSlotsLocked();
        g_picViewerOwner = this;
    }
    hmi_wrapper_igdt_set_runtime_image_callback(&PicViewerRuntimeImageDraw, 0);
    ControlCreator::CreateComposite(this, kScrEtmHmiPicView, 0x40100f4a, 0, 0, 800, 0x1e0, 3);
    GetPictureInfo();
    GetDisplayImageInfo();
}

// 0x0022a398 VETMHmiPicViewPage::~VETMHmiPicViewPage
VETMHmiPicViewPage::~VETMHmiPicViewPage() {
    {
        QMutexLocker lock(&g_picViewerMutex);
        if (g_picViewerOwner != this) return;
    }
    // Release g_picViewerMutex before taking IgdtLock inside clear_runtime_image_callback
    // to match PicViewerRuntimeImageDraw's IgdtLock -> g_picViewerMutex lock order.
    hmi_wrapper_igdt_clear_runtime_image_callback(&PicViewerRuntimeImageDraw, 0);
    QMutexLocker lock(&g_picViewerMutex);
    if (g_picViewerOwner != this) return;
    FreePicSlotsLocked();
    g_picViewerOwner = 0;
}

// 0x0022a6e0 VETMHmiPicViewPage::getPictureInfo
void VETMHmiPicViewPage::GetPictureInfo() {
    m_count = VETMData::Instance()->GetEtmHmiPicturePath(&m_paths);
}

// 0x0022a784 VETMHmiPicViewPage::getDisplayImageInfo
void VETMHmiPicViewPage::GetDisplayImageInfo() {
    // TODO(phase3i): decode JPEG/PNG/BMP files from m_paths via CxImage once ported.
    if (m_count <= 0) return;
    QMutexLocker lock(&g_picViewerMutex);
    if (g_picViewerOwner != this) return;
    g_picSlots[0].index = m_index;
}

void VETMHmiPicViewPage::Start() {
    SetActive(true);
    VBasePage::Start();
}

// 0x0022a244 VETMHmiPicViewPage::End
void VETMHmiPicViewPage::Stop() {
    VBasePage::Stop();
    {
        QMutexLocker lock(&g_picViewerMutex);
        if (g_picViewerOwner == this) FreePicSlotsLocked();
    }
}

// 0x0022a28c VETMHmiPicViewPage::IgdtTouchScreenHandler
bool VETMHmiPicViewPage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (tag != kTagPicViewerTouch) return false;
    if (ev.type == IGDT_TOUCH_RELEASE) {
        RREUpHandler();
    }
    return true;
}

// Vtable slot 0x10c at 0x0022b698 (outside Ghidra export): VETMHmiPicViewPage::RREUpHandler
void VETMHmiPicViewPage::RREUpHandler() {
    if (m_count <= 1) return;
    if (m_count == 2) {
        // STOCK-QUIRK: 0x0022b698 toggles m_index and returns (bx lr) without calling 0x0022a784 (GetDisplayImageInfo).
        m_index = 1 - m_index;
        return;
    }
    ++m_index;
    if (m_index >= m_count) m_index = 0;
    GetDisplayImageInfo();
}

// Vtable slot 0x110 at 0x0022b658 (outside Ghidra export): VETMHmiPicViewPage::RREDnHandler
void VETMHmiPicViewPage::RREDnHandler() {
    if (m_count <= 1) return;
    if (m_count == 2) {
        // STOCK-QUIRK: 0x0022b658 toggles m_index and returns (bx lr) without calling 0x0022a784 (GetDisplayImageInfo).
        m_index = 1 - m_index;
        return;
    }
    if (m_index == 0) m_index = m_count - 1;
    else --m_index;
    GetDisplayImageInfo();
}

// Vtable slot 0x114 at 0x0022a2d0 (outside Ghidra export): VETMHmiPicViewPage::RREPushHandler
void VETMHmiPicViewPage::RREPushHandler(int state) {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmHmiPicView) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    if (state == 3 || state == 5 || state == 7 || state == 9) {
        m_rre_pushed = 1;
    } else if (m_rre_pushed) {
        if (state == 4 || state == 6 || state == 8 || state == 10) {
            VDisplayProxy::Instance()->RemovePage(kScrEtmHmiPicView);
        }
        m_rre_pushed = 0;
    }
}

// 0x0022a52c VETMHmiPicViewPage::IgdtKeyHandler
unsigned VETMHmiPicViewPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmHmiPicView, ev->code);
}
