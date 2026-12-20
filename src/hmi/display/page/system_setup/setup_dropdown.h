#pragma once
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"

namespace STDPlusLogicalControlLibrary {

// Common list construction from 0x26cac8 and 0x1f7f2c.
inline VDropdownCtrl* SetupDropdown(VBasePage* page, uint32_t listTag, uint32_t cursorTag,
                                   uint32_t visibility, const uint32_t* tags, const uint32_t* labels,
                                   int count, VSelectButtonCtrl** choices, int row, uint32_t label) {
    const int screen = page->GetScreenId();
    CompositeItem* cursor = ControlCreator::CreateComposite(page, screen, cursorTag, 401, 63, 376, 71, 3);
    IgdtButton* header = ControlCreator::CreateButton(page, screen, listTag-6, 22, 63+68*row, 758, 71, 1);
    if (header) {
        header->SetText(0, label);
        header->SetTextColor(0xff1a1a1a, 0x66666666);
    }
    ItemContainer rows;
    for (int i = 0; i < count; ++i) {
        choices[i] = ControlCreator::CreateSelectButton(screen, tags[i], 401, 63+68*i, 376, 71, 0);
        if (!choices[i]) continue;
        choices[i]->SetCursor(cursor);
        choices[i]->SetText(0, labels[i]);
        choices[i]->SetTextColor(0xff000000, 0x66666666);
        if (i) {
            uint32_t divider = (i+1 == count ? cursorTag : tags[i+1]) - 1;
            choices[i]->SetDivider(ControlCreator::CreateComposite(page, screen, divider, 412, 64+68*i, 354, 2, 1));
        }
        QObject::connect(choices[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), page, SLOT(OnSetupItemClicked(Item*)));
        rows.push_back(choices[i]);
    }
    StaticList* list = new StaticList(401, 63, 376, 408, rows, 0, listTag, 0, 68, -3);
    CompositeItem* bg = ControlCreator::CreateComposite(screen, listTag+1, 377, 40, 424, count*68+50, 3);
    VDropdownCtrl* dropdown = new VDropdownCtrl(rows.size(), list, visibility, visibility+1, bg, header);
    dropdown->SetDropDownType(1);
    dropdown->ShowDropDown(false, 0, true);
    return dropdown;
}

}
