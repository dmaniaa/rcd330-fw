#pragma once
#include "display/controls/controlparts/slider.h"
class VBasePage;

class VIgdtExpandSliderCtrl : public QObject {
    Q_OBJECT
public:
    VIgdtExpandSliderCtrl(VBasePage* page, int band, bool horizontal = false);
    void SetValue(int value);
    void SetRange(int min, int max);
    void Step(int delta);
    void Show(bool visible);
    void MoveTo(int y);
signals:
    void SigValue(int index, int32_t value);
private slots:
    void Minus() { Step(-1); }
    void Plus() { Step(1); }
    void Dragged();
    void EndDrag();
private:
    STDPlusLogicalControlLibrary::ItemBase* parts[4];
    STDPlusLogicalControlLibrary::Slider* slider;
    bool horizontal;
    int index, low, high, current;
};
