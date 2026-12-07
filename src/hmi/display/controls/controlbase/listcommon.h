// File name is ours; stock name unknown.
//
// STDPlusLogicalControlLibrary::ListCommon: the scroll position a list
// shares with its scrollbar and slider engine. ListBase::ScrollTo stores
// the position here and emits SigScrollToUpdate, which ListBase connects to
// itself, its Scrollbar and its SliderEngine (0x002d17fc).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_LISTCOMMON_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_LISTCOMMON_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

namespace STDPlusLogicalControlLibrary {

class ListCommon : public ItemBase {
    Q_OBJECT
public:
    ListCommon();

    // Stores pos and emits SigScrollToUpdate unless pos is unchanged and
    // no refresh is pending. Name ours (stock inlines it in ListBase::ScrollTo).
    void ScrollTo(int32_t pos);
    // A pending scrollbar refresh makes the next ScrollTo emit even for an
    // unchanged position.
    void SetScrollBarRefresh(bool refresh) { m_scrollbar_refresh = refresh; }
    int32_t GetPos() const { return m_pos; }

signals:
    void SigScrollToUpdate(int32_t);

private:
    int32_t m_pos;              // +0x40
    bool m_first_update;        // +0x44: set until the first ScrollTo
    bool m_scrollbar_refresh;   // +0x45
};

} // namespace STDPlusLogicalControlLibrary

#endif
