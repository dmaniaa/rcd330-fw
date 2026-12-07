// File name is ours; stock name unknown.
//
// STDPlusLogicalControlLibrary::SliderEngine: the QObject face of the
// kinetic-scroll engine (SliderEngineCore): the 120 ms hold timer and the
// OnScrollToUpdate slot ListCommon's SigScrollToUpdate drives (connected by
// ListBase 0x002d17fc).
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_SLIDERENGINE_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_SLIDERENGINE_H

#include <stdint.h>

#include <QtCore/QObject>

#include "display/controls/controlbase/sliderengine_core.h"

class QTimerEvent;

namespace STDPlusLogicalControlLibrary {

class SliderEngine : public QObject, public SliderEngineCore {
    Q_OBJECT
public:
    SliderEngine();
    virtual ~SliderEngine();

public slots:
    // Scroll position (pixels) -> start index (position / line height).
    void OnScrollToUpdate(int32_t startIndex);

protected:
    virtual void timerEvent(QTimerEvent* event);
    virtual int32_t StartTimer(int32_t interval_ms);
    virtual void KillTimer(int32_t id);
};

} // namespace STDPlusLogicalControlLibrary

#endif
