// Stock source: display/controls/controlparts/vloadingctrl.cpp
#include "display/controls/controlparts/vloadingctrl.h"

#include <QtCore/QTimer>

#include "display/igdt/extend/igdt_wrapper.h"
#include "service/osal/osal_api.h"

#define LOADING_NULL_LOG(what, func, line)                                                        \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/vloadingctrl.cpp", func, line,        \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace {

// x of the shown and the hidden control.
const int16_t kShownX = 0;
const int16_t kHiddenX = -10000;

} // namespace

// 0x002e7754 VLoadingCtrl::VLoadingCtrl
VLoadingCtrl::VLoadingCtrl(int32_t frames, int32_t period_ms, uint32_t pos_tag, uint32_t state_tag)
    : ItemBase(0, 0, 0, 0, 0, 0),
      m_active(false),
      m_timer(new QTimer(0)),
      m_frames(frames),
      m_period(period_ms),
      m_pos_tag(pos_tag),
      m_state_tag(state_tag),
      m_frame(0) {
    if (frames != 0) {
        if (!m_timer) {
            LOADING_NULL_LOG("m_loading", "VLoadingCtrl", 0x16);
        } else {
            m_timer->start(period_ms / frames);
        }
    }
    connect(m_timer, SIGNAL(timeout()), this, SLOT(OnLoadingAnim()));
    hmi_wrapper_igdt_set_state(m_state_tag, 0);
}

// 0x002e78f0 VLoadingCtrl::~VLoadingCtrl
VLoadingCtrl::~VLoadingCtrl() {
    delete m_timer;
    m_timer = 0;
}

// STOCK-QUIRK: showing moves the node to x 0 whatever its scene x was.
// Name is ours.
// 0x002e7a74 VLoadingCtrl::SetActive
void VLoadingCtrl::SetActive(bool active) {
    m_active = active;
    hmi_wrapper_igdt_set_x(m_pos_tag, kHiddenX);
    if (!m_active) {
        if (m_timer) m_timer->stop();
        return;
    }
    if (!m_timer) return;
    if (m_timer->isActive()) m_timer->stop();
    if (m_frames != 0) m_timer->start(m_period / m_frames);
    m_frame = 0;
    hmi_wrapper_igdt_set_x(m_pos_tag, kShownX);
}

// No origin tag: stock slot 0xa8 (0x002e7b18) is not exported. Name is ours.
void VLoadingCtrl::SetFrames(int32_t frames, int32_t period_ms) {
    m_frames = frames;
    m_period = period_ms;
}

// No origin tag: stock slot 0xac (0x002e7b24) is not exported. Name is ours.
bool VLoadingCtrl::IsActive() const {
    return m_active;
}

// No origin tag: stock slot 0x9c (0x002e7b2c) is not exported.
void VLoadingCtrl::StopTimer() {
    if (m_timer && m_timer->isActive()) m_timer->stop();
}

// Shows the current frame, steps to the next one and moves the node back
// on screen.
// No origin tag: stock slot 0xb0 (0x002e7a24) is not exported.
void VLoadingCtrl::OnLoadingAnim() {
    if (!m_active) return;
    hmi_wrapper_igdt_set_state(m_state_tag, (uint16_t)m_frame);
    ++m_frame;
    if (m_frames != 0) m_frame %= m_frames;
    hmi_wrapper_igdt_set_x(m_pos_tag, kShownX);
}
