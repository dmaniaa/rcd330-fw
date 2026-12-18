#include "vigdtexpandsliderctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/page/base/basepage.h"
using namespace STDPlusLogicalControlLibrary;

// 0x002e7e18 VIgdtExpandSliderCtrl::VIgdtExpandSliderCtrl
VIgdtExpandSliderCtrl::VIgdtExpandSliderCtrl(VBasePage* page, int i, bool list)
    : QObject(page), horizontal(list), index(i), low(0), high(18), current(9) {
    static const uint32_t indicators[] = {0x4010300e, 0x4010301f, 0x40103031, 0x40103042};
    const uint32_t tag = list ? indicators[i] : 0x40102d40 + 10 * i;
    const int x = list ? 102 : 26 + 247 * i;
    const int y = list ? 124 + 68 * i : 69;
    if (list) {
        parts[0] = ControlCreator::CreateButton(page, 0xfe, tag + 1, 22, y, 80, 75, 0);
        parts[1] = ControlCreator::CreateButton(page, 0xfe, tag + 3, 700, y, 80, 75, 0);
        parts[2] = ControlCreator::CreateComposite(page, 0xfe, tag - 3, 22, y, 758, 75, 1);
        parts[3] = ControlCreator::CreateComposite(page, 0xfe, tag - 2, 102, y, 598, 75, 1);
    } else {
        parts[0] = ControlCreator::CreateButton(page, 0xf7, tag + 4, x + 152, 387, 86, 65, 3);
        parts[1] = ControlCreator::CreateButton(page, 0xf7, tag + 1, x + 152, 86, 86, 65, 3);
        parts[2] = parts[3] = 0;
    }
    if (parts[0]) connect(parts[0], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(Minus()));
    if (parts[1]) connect(parts[1], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(Plus()));
    IgdtButton* thumb = new IgdtButton(list ? 165 : x, y, list ? 86 : 185, list ? 75 : 94, tag, 0, tag,
        list ? 0x10010a0 + 11 * i : 0x1000fd5 + 6 * i, 0, (IgdtTextItem*)0, 0, tag);
    slider = new Slider(thumb, tag, x, y, list ? 512 : 0, list ? 0 : 306);
    page->AddChild(slider);
    SetValue(current);
    connect(slider, SIGNAL(SigSliding(Item*,int32_t,int32_t)), this, SLOT(Dragged()));
    connect(slider, SIGNAL(SigEndSliding(Item*,int32_t,int32_t)), this, SLOT(EndDrag()));
    if (parts[0]) connect(parts[0], SIGNAL(SigHold(Item*,int32_t,int32_t)), this, SLOT(Minus()));
    if (parts[1]) connect(parts[1], SIGNAL(SigHold(Item*,int32_t,int32_t)), this, SLOT(Plus()));
}

void VIgdtExpandSliderCtrl::SetRange(int min, int max) {
    if (max <= min) return;
    low = min;
    high = max;
    SetValue(current);
}

// 0x002e81fc VIgdtExpandSliderCtrl::SetIndicatorPos
void VIgdtExpandSliderCtrl::SetValue(int value) {
    current = qBound(low, value, high);
    const int span = high - low;
    slider->SetValue(horizontal ? ((current - low) * 512) / span : 0,
                     horizontal ? 0 : ((high - current) * 306) / span);
}

void VIgdtExpandSliderCtrl::Step(int delta) {
    const int before = current;
    SetValue(current + delta);
    if (current != before) emit SigValue(index, current);
}

// 0x002e859c VIgdtExpandSliderCtrl::OnIndicatorMove
void VIgdtExpandSliderCtrl::Dragged() {
    int32_t x, y;
    slider->GetValue(&x, &y);
    // Horizontal steps can span a fractional pixel. The vertical scale
    // has exactly 17 pixels per dB and rounds ties toward the top.
    if (horizontal)
        current = low + (x * (high - low) + 256) / 512;
    else
        current = high - (y + 8) / 17;
    emit SigValue(index, current);
}

// 0x002e8058 VIgdtExpandSliderCtrl::OnIndicatorMoveEnd
void VIgdtExpandSliderCtrl::EndDrag() {
    SetValue(current);
}

void VIgdtExpandSliderCtrl::Show(bool visible) {
    for (int i = 0; i < 4; ++i) if (parts[i]) parts[i]->SetVisibility(visible);
    hmi_wrapper_igdt_set_branch(horizontal ? 0x100109f + 11 * index : 0x1000fd4 + 6 * index, visible);
}

void VIgdtExpandSliderCtrl::MoveTo(int y) {
    for (int i = 0; i < 4; ++i) if (parts[i]) parts[i]->SetY(y);
    slider->SetRange(102, y, 512, 0);
    SetValue(current);
}
