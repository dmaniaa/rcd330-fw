// Stock source: display/controls/controlparts/vtunerpresetsbar.cpp
#include "display/controls/controlparts/vtunerpresetsbar.h"

#include <map>

#include <QtCore/QTimer>

#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vcompositetextctrl.h"
#include "display/controls/controlparts/vdynamicbutton.h"
#include "display/controls/controlparts/velasticctrl.h"
#include "display/controls/controlparts/vswitcherctrl.h"
#include "display/controls/list_math.h"
#include "service/osal/osal_api.h"

#define PRESETS_NULL_LOG(what, func, line)                                                        \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/vtunerpresetsbar.cpp", func, line,    \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {

const int kPresetsPerGroup = 15;
const int kButtonGroups = 2;
const int kTextGroups = 6;
const int kGlowGroup = 2;
const int kPressTimerMs = 120;

int GroupCount(size_t tags, int max_groups) {
    const int n = (int)(tags / kPresetsPerGroup);
    return n < max_groups ? n : max_groups;
}

} // namespace

// DEVIATION: stock keeps Item* -> index in a QHash and the lists in
// QVectors; ours uses std::map / std::vector.
class VTunerPresetsBarImpl_ {
public:
    VTunerPresetsBarImpl_(VTunerPresetsBar* bar, uint8_t screen_id, VElasticCtrl* elastic, VSwitcherCtrl* switcher,
                          const std::vector<uint32_t>& button_tags, const std::vector<uint32_t>& text_tags,
                          const std::vector<uint32_t>& num_tags);

    void AddButtonSignals(VTunerPresetsBar* bar, VDynamicButton* btn);

    QTimer m_timer;                                     // +0x00: press timer (120 ms, single shot)
    VElasticCtrl* m_pPresets;                           // +0x18
    VSwitcherCtrl* m_pSwitcher;                         // +0x1c
    std::vector<VDynamicButton*> m_buttons[kButtonGroups];      // +0x20: normal, active
    std::vector<VCompositeTextCtrl*> m_texts[kTextGroups];      // +0x28
    std::vector<IgdtTextItem*> m_nums[kTextGroups];             // +0x40
    std::map<Item*, int32_t> m_index;                   // +0x58
};

// No origin tag: ours, the five connects stock repeats per button group.
void VTunerPresetsBarImpl_::AddButtonSignals(VTunerPresetsBar* bar, VDynamicButton* btn) {
    QObject::connect(btn, "2SigMove(Item*,int32_t,int32_t)", bar, "1OnPresetMoving(Item*)");
    QObject::connect(btn, "2SigPress(Item*,int32_t,int32_t)", bar, "1OnPresetPress(Item*)");
    QObject::connect(btn, "2SigRelease(Item*,int32_t,int32_t,int32_t)", bar, "1OnPresetRelease(Item*)");
    QObject::connect(btn, "2SigClicked(Item*,int32_t,int32_t,int32_t)", bar,
                     "1OnPresetClicked(Item*,int32_t,int32_t,int32_t)");
    QObject::connect(btn, "2SigLongPress(Item*,int32_t,int32_t)", bar, "1OnPresetLongPress(Item*)");
}

// STOCK-QUIRK: the switcher's SigPress literal has spaces
// ("SigPress(Item*, int32_t, int32_t)"); Qt normalises it.
// 0x002ffef4 VTunerPresetsBarImpl_::VTunerPresetsBarImpl_
VTunerPresetsBarImpl_::VTunerPresetsBarImpl_(VTunerPresetsBar* bar, uint8_t screen_id, VElasticCtrl* elastic,
                                             VSwitcherCtrl* switcher, const std::vector<uint32_t>& button_tags,
                                             const std::vector<uint32_t>& text_tags,
                                             const std::vector<uint32_t>& num_tags)
    : m_timer(0), m_pPresets(elastic), m_pSwitcher(switcher) {
    if (!m_pPresets) {
        PRESETS_NULL_LOG("m_pPresets", "VTunerPresetsBarImpl_", 0x65);
    } else if (!m_pSwitcher) {
        PRESETS_NULL_LOG("m_pSwitcher", "VTunerPresetsBarImpl_", 0x66);
    } else {
        m_pSwitcher->SetCount(m_pPresets->GetCount());
        QObject::connect(m_pPresets, "2SigIndexChanged(int32_t)", m_pSwitcher, "1SetIndex(int32_t)");
        bar->AddChild(m_pPresets);
        bar->AddChild(m_pSwitcher);
        QObject::connect(m_pSwitcher, "2SigIndicatorClicked(int32_t)", bar, "2SigBankIndicatorClicked(int32_t)");
        QObject::connect(m_pSwitcher, "2SigIndicatorClicked(int32_t)", bar, "2SigBankIndexChanged(int32_t)");
        QObject::connect(m_pSwitcher, "2SigIndexChanged(int32_t)", bar, "2SigBankIndexChanged(int32_t)");
        QObject::connect(m_pSwitcher, "2SigPress(Item*, int32_t, int32_t)", bar, "2SigBankSwitcherPress(Item*)");
        QObject::connect(m_pSwitcher, "2SigClicked(Item*,int32_t,int32_t,int32_t)", bar,
                         "1OnBankSwitcherClicked(Item*,int32_t,int32_t,int32_t)");
    }
    // Only the first two button groups (passes 0 and 1) are built.
    const int button_groups = GroupCount(button_tags.size(), kTextGroups);
    for (int g = 0; g < button_groups && g < kButtonGroups; ++g) {
        for (int i = 0; i < kPresetsPerGroup; ++i) {
            m_buttons[g].push_back(
                ControlCreator::CreateDynamicButton(bar, screen_id, button_tags[g * kPresetsPerGroup + i]));
        }
    }
    for (int g = 0; g < kButtonGroups; ++g) {
        for (size_t i = 0; i < m_buttons[g].size(); ++i) {
            VDynamicButton* btn = m_buttons[g][i];
            if (!btn) {
                PRESETS_NULL_LOG("btn", "VTunerPresetsBarImpl_", g == 0 ? 0x7f : 0x8d);
                continue;
            }
            btn->SetVisibility(g == 0);
            AddButtonSignals(bar, btn);
            m_index[btn] = (int32_t)i;
        }
    }
    const int text_groups = GroupCount(text_tags.size(), kTextGroups);
    for (int g = 0; g < text_groups; ++g) {
        for (int i = 0; i < kPresetsPerGroup; ++i) {
            m_texts[g].push_back(
                ControlCreator::CreateCompositeText(bar, screen_id, text_tags[g * kPresetsPerGroup + i]));
        }
    }
    for (int g = 0; g < kTextGroups; ++g) {
        for (size_t i = 0; i < m_texts[g].size(); ++i) {
            if (m_texts[g][i]) m_index[m_texts[g][i]] = (int32_t)i;
        }
    }
    const int num_groups = GroupCount(num_tags.size(), kTextGroups);
    for (int g = 0; g < num_groups; ++g) {
        for (int i = 0; i < kPresetsPerGroup; ++i) {
            m_nums[g].push_back(ControlCreator::CreateText(bar, screen_id, num_tags[g * kPresetsPerGroup + i]));
        }
    }
    for (int g = 0; g < kTextGroups; ++g) {
        for (size_t i = 0; i < m_nums[g].size(); ++i) {
            if (!m_nums[g][i]) {
                PRESETS_NULL_LOG("num", "VTunerPresetsBarImpl_", 0xb1);
                continue;
            }
            m_nums[g][i]->SetText(QString::number((int)i + 1), 0);
        }
    }
    m_timer.setInterval(kPressTimerMs);
    m_timer.setSingleShot(true);
}

// 0x002fed30 VTunerPresetsBar::VTunerPresetsBar
VTunerPresetsBar::VTunerPresetsBar(uint8_t screen_id, VElasticCtrl* elastic, VSwitcherCtrl* switcher,
                                   const std::vector<uint32_t>& button_tags, const std::vector<uint32_t>& text_tags,
                                   const std::vector<uint32_t>& num_tags)
    : ComplexControl(0, 0, 0, 0, ItemContainer(), 0, 0), m_pImpl_(0) {
    m_pImpl_ = new VTunerPresetsBarImpl_(this, screen_id, elastic, switcher, button_tags, text_tags, num_tags);
}

// 0x002fe7a0 VTunerPresetsBar::~VTunerPresetsBar
VTunerPresetsBar::~VTunerPresetsBar() {
    delete m_pImpl_;
    m_pImpl_ = 0;
}

// No origin tag: ours, stock looks the Item up in its hash inline.
int32_t VTunerPresetsBar::IndexOf(Item* item) const {
    std::map<Item*, int32_t>::const_iterator it = m_pImpl_->m_index.find(item);
    return it == m_pImpl_->m_index.end() ? -1 : it->second;
}

// DEVIATION (Review Focus 5): stock indexes group 2 with the hash result
// unchecked; for an Item missing from the hash that is -1, which reads the
// QVector header word before the data as an item pointer. Ours skips any
// index outside the group (PresetsBarSlotValid).
// No origin tag: ours, the glow tail stock repeats in 0x002ff084,
// 0x002fee44, 0x002ff2c4 and 0x002ff5d0.
void VTunerPresetsBar::ShowPresetGlow(Item* item, bool show) {
    const int32_t idx = IndexOf(item);
    const std::vector<VCompositeTextCtrl*>& texts = m_pImpl_->m_texts[kGlowGroup];
    if (PresetsBarSlotValid(idx, (int)texts.size()) && texts[idx]) texts[idx]->ShowGlow(show);
    const std::vector<IgdtTextItem*>& nums = m_pImpl_->m_nums[kGlowGroup];
    if (PresetsBarSlotValid(idx, (int)nums.size()) && nums[idx]) nums[idx]->ShowGlow(show);
}

// Stock inlines VDynamicButton::SetState here.
// 0x002fdc54 VTunerPresetsBar::SetStatus
void VTunerPresetsBar::SetStatus(int32_t index, int32_t state) {
    const std::vector<VDynamicButton*>& b = m_pImpl_->m_buttons[0];
    if (!PresetsBarSlotValid(index, (int)b.size()) || !b[index]) {
        PRESETS_NULL_LOG("btn", "SetStatus", 0x15c);
        return;
    }
    b[index]->SetState(state);
}

// 0x002fdd00 VTunerPresetsBar::SetActivePresetStatus
void VTunerPresetsBar::SetActivePresetStatus(int32_t index, int32_t state) {
    const std::vector<VDynamicButton*>& b = m_pImpl_->m_buttons[1];
    if (!PresetsBarSlotValid(index, (int)b.size()) || !b[index]) {
        PRESETS_NULL_LOG("btn", "SetActivePresetStatus", 0x168);
        return;
    }
    b[index]->SetState(state);
}

// 0x002fddac VTunerPresetsBar::SetText
void VTunerPresetsBar::SetText(int32_t index, const char* utf8, int tabular) {
    for (int g = 0; g < kTextGroups; ++g) {
        const std::vector<VCompositeTextCtrl*>& t = m_pImpl_->m_texts[g];
        if (PresetsBarSlotValid(index, (int)t.size()) && t[index]) t[index]->SetText(utf8, tabular);
    }
}

// 0x002fde9c VTunerPresetsBar::SetText
void VTunerPresetsBar::SetText(int32_t index, const wchar_t* text, int tabular) {
    for (int g = 0; g < kTextGroups; ++g) {
        const std::vector<VCompositeTextCtrl*>& t = m_pImpl_->m_texts[g];
        if (PresetsBarSlotValid(index, (int)t.size()) && t[index]) t[index]->SetText(text, tabular);
    }
}

// 0x002fdf8c VTunerPresetsBar::SetText
void VTunerPresetsBar::SetText(int32_t index, const QString& text, int tabular) {
    for (int g = 0; g < kTextGroups; ++g) {
        const std::vector<VCompositeTextCtrl*>& t = m_pImpl_->m_texts[g];
        if (PresetsBarSlotValid(index, (int)t.size()) && t[index]) t[index]->SetText(text, tabular);
    }
}

// Note: stock slots 0x100 / 0x104 (0x002fe164 / 0x002fe254) forward to
// VCompositeTextCtrl 0x002f77f4 / 0x002f73d8; neither Tuner nor Car/Climate
// pages call them.
// No origin tag: stock slot 0xfc (0x002fe07c) is not exported.
void VTunerPresetsBar::SetText(int32_t index, uint32_t str_id) {
    for (int g = 0; g < kTextGroups; ++g) {
        const std::vector<VCompositeTextCtrl*>& t = m_pImpl_->m_texts[g];
        if (PresetsBarSlotValid(index, (int)t.size()) && t[index]) t[index]->SetText(str_id);
    }
}

// 0x002fe354 VTunerPresetsBar::GetActiveIndex
int32_t VTunerPresetsBar::GetActiveIndex() const {
    const std::vector<VDynamicButton*>& b = m_pImpl_->m_buttons[0];
    for (size_t i = 0; i < b.size(); ++i) {
        if (!b[i]) {
            PRESETS_NULL_LOG("btn", "GetActiveIndex", 0xef);
            continue;
        }
        if (!b[i]->IsVisible()) return (int32_t)i;
    }
    return -1;
}

// 0x002fe49c VTunerPresetsBar::SetPresetActive
void VTunerPresetsBar::SetPresetActive(int32_t index, bool active) {
    std::vector<VDynamicButton*>& normal = m_pImpl_->m_buttons[0];
    std::vector<VDynamicButton*>& large = m_pImpl_->m_buttons[1];
    if (!active) {
        if (!PresetsBarSlotValid(index, (int)normal.size())) return;
        VDynamicButton* btn = normal[index];
        if (!btn || btn->IsVisible()) return;
        btn->SetVisibility(true);
        if (PresetsBarSlotValid(index, (int)large.size()) && large[index]) large[index]->SetVisibility(false);
        return;
    }
    if (!PresetsBarSlotValid(index, (int)large.size())) return;
    VDynamicButton* target = large[index];
    if (!target || target->IsVisible()) return;
    for (size_t i = 0; i < normal.size(); ++i) {
        if ((int32_t)i == index || !normal[i] || normal[i]->IsVisible()) continue;
        normal[i]->SetVisibility(true);
        if (i < large.size() && large[i]) large[i]->SetVisibility(false);
    }
    target->SetVisibility(true);
    if (PresetsBarSlotValid(index, (int)normal.size()) && normal[index]) {
        normal[index]->SetVisibility(false);
    } else {
        PRESETS_NULL_LOG("btn", "SetPresetActive", 0x107);
    }
}

// 0x002feb74 VTunerPresetsBar::ClearPresetActive
void VTunerPresetsBar::ClearPresetActive() {
    std::vector<VDynamicButton*>& normal = m_pImpl_->m_buttons[0];
    std::vector<VDynamicButton*>& large = m_pImpl_->m_buttons[1];
    for (size_t i = 0; i < normal.size(); ++i) {
        if (!normal[i]) {
            PRESETS_NULL_LOG("btn", "ClearPresetActive", 299);
            continue;
        }
        if (normal[i]->IsVisible()) continue;
        normal[i]->SetVisibility(true);
        if (i < large.size() && large[i]) large[i]->SetVisibility(false);
    }
}

// STOCK-QUIRK: group is not range-checked (stock indexes its six lists
// with it unchecked); callers pass 0..5.
// 0x002fe6d8 VTunerPresetsBar::GetPresetText
VCompositeTextCtrl* VTunerPresetsBar::GetPresetText(int32_t group, int32_t index) const {
    if (index < 0) return 0;
    const std::vector<VCompositeTextCtrl*>& t = m_pImpl_->m_texts[group];
    return index < (int32_t)t.size() ? t[index] : 0;
}

// STOCK-QUIRK: group is not range-checked (stock indexes its six lists
// with it unchecked); callers pass 0..5.
// 0x002fe708 VTunerPresetsBar::GetPresetNumber
IgdtTextItem* VTunerPresetsBar::GetPresetNumber(int32_t group, int32_t index) const {
    if (index < 0) return 0;
    const std::vector<IgdtTextItem*>& t = m_pImpl_->m_nums[group];
    return index < (int32_t)t.size() ? t[index] : 0;
}

// 0x002fe744 VTunerPresetsBar::setTouchDisable
void VTunerPresetsBar::setTouchDisable(bool disable) {
    if (m_pImpl_->m_pPresets) m_pImpl_->m_pPresets->setTouchDisable(disable);
}

// 0x002fe774 VTunerPresetsBar::getShiftingState
bool VTunerPresetsBar::getShiftingState() const {
    return m_pImpl_ && m_pImpl_->m_pPresets && m_pImpl_->m_pPresets->getShiftingState();
}

// 0x002fdc38 VTunerPresetsBar::SetTunerIndex
void VTunerPresetsBar::SetTunerIndex(int32_t index) {
    if (m_pImpl_ && m_pImpl_->m_pPresets) m_pImpl_->m_pPresets->SetTunerIndex(index);
}

// No origin tag: stock slot 0x9c (0x002fe758) is not exported.
void VTunerPresetsBar::StopPressTimer() {
    if (m_pImpl_ && m_pImpl_->m_timer.isActive()) m_pImpl_->m_timer.stop();
}

// While the pager eases, a moved preset re-applies its state and lights
// its glow.
// 0x002ff2c4 VTunerPresetsBar::OnPresetMoving
void VTunerPresetsBar::OnPresetMoving(Item* item) {
    if (!m_pImpl_->m_pPresets) {
        PRESETS_NULL_LOG("m_pImpl_->m_pPresets", "OnPresetMoving", 0x1ce);
        return;
    }
    if (!m_pImpl_->m_pPresets->IsAdjusting()) return;
    VDynamicButton* btn = dynamic_cast<VDynamicButton*>(item);
    if (!btn) {
        PRESETS_NULL_LOG("btn", "OnPresetMoving", 0x1d2);
    } else {
        btn->SetState(btn->GetState());
    }
    emit SigPresetMoving(IndexOf(item));
    ShowPresetGlow(item, true);
}

// 0x002ff084 VTunerPresetsBar::OnPresetPress
void VTunerPresetsBar::OnPresetPress(Item* item) {
    m_pImpl_->m_timer.start();
    emit SigPresetPress(IndexOf(item));
    ShowPresetGlow(item, true);
}

// 0x002fee44 VTunerPresetsBar::OnPresetRelease
void VTunerPresetsBar::OnPresetRelease(Item* item) {
    m_pImpl_->m_timer.stop();
    emit SigPresetRelease(IndexOf(item));
    ShowPresetGlow(item, false);
}

// Ignored while the press timer runs.
// 0x002ff5d0 VTunerPresetsBar::OnPresetClicked
void VTunerPresetsBar::OnPresetClicked(Item* item, int32_t x, int32_t y, int32_t type) {
    if (m_pImpl_->m_timer.isActive()) return;
    emit SigPresetClicked(IndexOf(item), x, y, type);
    ShowPresetGlow(item, false);
}

// 0x002fe528 VTunerPresetsBar::OnPresetLongPress
void VTunerPresetsBar::OnPresetLongPress(Item* item) {
    if (m_pImpl_->m_timer.isActive()) return;
    emit SigPresetLongPress(IndexOf(item));
}

// A click on the switcher picks the bank under the finger, unless the
// pager is still sliding.
// 0x002fe5e8 VTunerPresetsBar::OnBankSwitcherClicked
void VTunerPresetsBar::OnBankSwitcherClicked(Item* item, int32_t x, int32_t, int32_t) {
    VSwitcherCtrl* sw = dynamic_cast<VSwitcherCtrl*>(item);
    if (!sw) return;
    if (!m_pImpl_->m_pPresets || m_pImpl_->m_pPresets->getShiftingState()) return;
    sw->updateIndex(x);
}

} // namespace STDPlusLogicalControlLibrary
