#include "vexpandbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/base/controlcreator.h"
#include "display/page/base/basepage.h"
using namespace STDPlusLogicalControlLibrary;

// 0x002f4090 VExpandButtonCtrl::VExpandButtonCtrl
VExpandButtonCtrl::VExpandButtonCtrl(VBasePage* page, int row) : QObject(page), index(row), shown(true), expanded(false) {
    static const uint32_t tags[] = {0x40103013, 0x40103024, 0x40103036, 0x40103047};
    const int y = 63 + 68 * row;
    button = ControlCreator::CreateButton(page, 0xfe, tags[row], 22, y, 758, 71, 1);
    if (button) {
        button->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(button, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(Clicked()));
    }
    value = new IgdtTextItem(616, y + 7, 140, 48, 0xe22 + 2 * row, 0,
                             0x42100670, 0x42100671, 0x42100672, 0x45100e0d + 2 * row, tags[row] + (row == 1 ? 6 : 5));
    value->SetColor(0xff1a1a1a);
    page->AddChild(value);
}

void VExpandButtonCtrl::MoveTo(int y) {
    if (button) button->SetY(y);
    value->SetY(y + 7);
}

void VExpandButtonCtrl::Show(bool visible) {
    if (button) button->SetVisibility(visible);
    shown = visible;
    SetExpanded(expanded);
}

// 0x002f4568 VExpandButtonCtrl::OnValueChange
void VExpandButtonCtrl::SetValueText(const QString& text) {
    static const int minimum[] = {5, 0, 0, 5};
    static const uint32_t states[] = {0x3001acc, 0x3001ad1, 0x3001ada, 0x3001adf};
    const int pos = qMax(0, text.toInt() - minimum[index]);
    hmi_wrapper_igdt_set_state(states[index], pos);
    hmi_wrapper_igdt_set_state(states[index] + 1, pos);
    value->SetText(text, 0);
}

// 0x002f526c VExpandButtonCtrl::SetExpanded
void VExpandButtonCtrl::SetExpanded(bool on) {
    expanded = on;
    value->SetVisibility(shown && expanded);
    hmi_wrapper_igdt_set_branch(0x10010a8 + 11 * index, shown && !expanded);
    hmi_wrapper_igdt_set_branch(0x10010a7 + 11 * index, shown && !expanded);
}
