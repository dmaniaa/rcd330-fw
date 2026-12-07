// Stock source: display/controls/controlparts/vtunerpresetsbar.cpp
//
// STDPlusLogicalControlLibrary::VTunerPresetsBar: the tuner main page's
// preset banks. An elastic pager (three 800 px pages of five presets) and
// a bank switcher. Each preset is a VDynamicButton in two looks (group 0
// the normal button, group 1 the active preset's larger one, hidden until
// SetPresetActive); six groups of name composites and number texts
// (normal / large over the three branch states) follow the presets. A
// preset's position (0..14, page-major) is its index in every signal.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VTUNERPRESETSBAR_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VTUNERPRESETSBAR_H

#include <stdint.h>

#include <vector>

#include <QtCore/QString>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class IgdtTextItem;
class VCompositeTextCtrl;
class VElasticCtrl;
class VSwitcherCtrl;
class VTunerPresetsBarImpl_;

// Stock logs "m_pImpl_ == NULL" in most methods; ours creates the impl in
// the ctor and never clears it, so those logs are dropped.
class VTunerPresetsBar : public ComplexControl {
    Q_OBJECT
public:
    // Builds the presets from the tag lists of
    // ControlCreator::CreateTunerPresetsBar (PresetsBarTags) and adopts
    // elastic and switcher as children.
    VTunerPresetsBar(uint8_t screen_id, VElasticCtrl* elastic, VSwitcherCtrl* switcher,
                     const std::vector<uint32_t>& button_tags, const std::vector<uint32_t>& text_tags,
                     const std::vector<uint32_t>& num_tags);
    virtual ~VTunerPresetsBar();

    // The normal (group 0) / active (group 1) button of preset index.
    void SetStatus(int32_t index, int32_t state);
    void SetActivePresetStatus(int32_t index, int32_t state);
    // The preset's name in all six name groups (see the
    // VCompositeTextCtrl setters).
    void SetText(int32_t index, const char* utf8, int tabular);
    void SetText(int32_t index, const wchar_t* text, int tabular);
    void SetText(int32_t index, const QString& text, int tabular);
    void SetText(int32_t index, uint32_t str_id);
    // The first preset whose normal button is hidden (the active one), -1
    // when none.
    int32_t GetActiveIndex() const;
    // Shows preset index in its active look (others back to normal), or
    // back to normal.
    void SetPresetActive(int32_t index, bool active);
    void ClearPresetActive();
    // Name group / number group (0..5, unchecked as in stock) entry index;
    // NULL past the end. Names are ours.
    VCompositeTextCtrl* GetPresetText(int32_t group, int32_t index) const;
    IgdtTextItem* GetPresetNumber(int32_t group, int32_t index) const;
    void setTouchDisable(bool disable);
    bool getShiftingState() const;
    // Jumps the pager to bank index. Name is ours.
    void SetTunerIndex(int32_t index);
    // Stops the press timer. Name is ours (stock vtable slot 0x9c; see
    // VElasticCtrl::StopDragging for why it is not virtual here).
    void StopPressTimer();

signals:
    void SigBankIndicatorClicked(int32_t index);
    void SigBankSwitcherPress(Item* item);
    void SigBankIndexChanged(int32_t index);
    void SigPresetMoving(int32_t index);
    void SigPresetPress(int32_t index);
    void SigPresetRelease(int32_t index);
    void SigPresetClicked(int32_t index, int32_t x, int32_t y, int32_t type);
    void SigPresetLongPress(int32_t index);

protected slots:
    void OnPresetMoving(Item* item);
    void OnPresetPress(Item* item);
    void OnPresetRelease(Item* item);
    void OnPresetClicked(Item* item, int32_t, int32_t, int32_t type);
    void OnPresetLongPress(Item* item);
    void OnBankSwitcherClicked(Item* item, int32_t, int32_t, int32_t type);

private:
    // The preset index of a button or name composite; -1 when unknown.
    int32_t IndexOf(Item* item) const;
    // ShowGlow on group 2's name composite and number of the item's preset.
    void ShowPresetGlow(Item* item, bool show);

    VTunerPresetsBarImpl_* m_pImpl_;   // +0x5c
};

} // namespace STDPlusLogicalControlLibrary

#endif
