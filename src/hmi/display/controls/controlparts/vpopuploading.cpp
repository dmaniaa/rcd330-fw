// Stock source: display/controls/controlparts/vpopuploading.cpp
#include "display/controls/controlparts/vpopuploading.h"

#include <QtCore/QTimer>

#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "service/osal/osal_api.h"

#define VPOPUPLOADING_NULL_LOG(what, func, line)                                                        \
    do {                                                                                                \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, \
                   line);                                                                               \
        printlog(3, "ERROR", "display/controls/controlparts/vpopuploading.cpp", func, line,             \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);     \
    } while (0)

using STDPlusLogicalControlLibrary::ComplexControl;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemBase;

namespace {

const uint8_t kScreen = 0xed;
const uint32_t kBackgroundTag = 0x40102777;
const uint32_t kTextGroup = 0x40102778;
// STOCK-QUIRK: stock passes this tag-like value as the text id; it is not
// below 0xe3f, so the runtime text is never set and the item measures 0
// wide.
const unsigned kTextId = 0x05100041;
const uint32_t kLoadingStrId = 0x19185;
const int kHideMs = 200;

} // namespace

// 0x00337110 VPopupLoading::VPopupLoading
VPopupLoading::VPopupLoading(ComplexControl* owner, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id,
                             uint32_t visibility_id)
    : ItemBase(x, y, w, h, move_id, visibility_id), m_owner(owner), m_text(0), m_background(0), m_timer(0) {
    // ICF form 3 (left / centre / right) at (0, -3, 800, 90).
    m_background = ControlCreator::CreateComposite(owner, kScreen, kBackgroundTag, 0, -3, 800, 0x5a, 3);
    if (!m_background) {
        VPOPUPLOADING_NULL_LOG("m_pBackground", "VPopupLoading", 0x36);
    } else {
        m_background->SetVisibility(true);
    }
    m_text = new IgdtTextItem(0x18, 2, 0x2f0, 0x31, kTextId, 1, 0, 0, 0, 0, kTextGroup, kTextGroup);
    m_text->SetText(kLoadingStrId);
    // Stock starts the timer, then marks it single-shot (it is still only
    // fired once: QTimer checks the flag when it times out).
    m_timer = new QTimer(this);
    m_timer->start(kHideMs);
    m_timer->setSingleShot(true);
    connect(m_timer, SIGNAL(timeout()), this, SLOT(onTimeout()));
}

// DEVIATION: stock neither deletes m_text nor the timer (the timer is a
// QObject child); ours deletes m_text.
// 0x0033749c VPopupLoading::~VPopupLoading
VPopupLoading::~VPopupLoading() {
    delete m_text;
}

// STOCK-QUIRK: without a timer (never, after the constructor) it creates a
// repeating one that nothing is connected to.
// Stock 0x00337578 (no decompile export).
void VPopupLoading::SetActive(bool active) {
    if (active) {
        SetVisibility(true);
        if (m_timer) {
            m_timer->start();
        } else {
            m_timer = new QTimer(this);
            m_timer->start(kHideMs);
        }
        return;
    }
    SetVisibility(false);
    if (m_timer && m_timer->isActive()) m_timer->stop();
}

// Stock 0x00337608 (no decompile export; vtable slot 0xa8, which the
// moc slot calls).
void VPopupLoading::onTimeout() {
    SetVisibility(false);
}

// Stock 0x00337620 (no decompile export).
void VPopupLoading::OnStop() {
    if (m_timer && m_timer->isActive()) m_timer->stop();
}
