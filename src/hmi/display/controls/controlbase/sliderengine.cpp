// File name is ours; stock name unknown.
#include "display/controls/controlbase/sliderengine.h"

#include <QtCore/QEvent>

namespace STDPlusLogicalControlLibrary {

// No origin tag: 0x002c305c (the constructor) tags SliderEngineCore's; this
// one only adds the parentless QObject.
SliderEngine::SliderEngine() : QObject(0) {}

// 0x002c326c SliderEngine::~SliderEngine
SliderEngine::~SliderEngine() {
    if (m_timer != 0) {
        killTimer(m_timer);
        m_timer = 0;
    }
}

// 0x002c6464 SliderEngine::OnScrollToUpdate
void SliderEngine::OnScrollToUpdate(int32_t startIndex) {
    if (m_line_height == 0) return;
    SetStartIndex(startIndex / m_line_height);
}

// No origin tag: stock slot +0x1c (0x002c6224) is not exported.
void SliderEngine::timerEvent(QTimerEvent* event) {
    if (m_timer != event->timerId()) return;
    OnHoldTimer();
}

// No origin tag: ours, QObject::startTimer for SliderEngineCore.
int32_t SliderEngine::StartTimer(int32_t interval_ms) {
    return startTimer(interval_ms);
}

// No origin tag: ours, QObject::killTimer for SliderEngineCore.
void SliderEngine::KillTimer(int32_t id) {
    killTimer(id);
}

} // namespace STDPlusLogicalControlLibrary
