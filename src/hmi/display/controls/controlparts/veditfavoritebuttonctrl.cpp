// Stock source: display/controls/controlparts/veditfavoritebuttonctrl.cpp
#include "display/controls/controlparts/veditfavoritebuttonctrl.h"

#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"

namespace STDPlusLogicalControlLibrary {

// 0x0030a8ec VEditFavoriteButtonCtrl::VEditFavoriteButtonCtrl
VEditFavoriteButtonCtrl::VEditFavoriteButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                                 uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                                 ButtonBackground* background, const TextItemContainer& texts,
                                                 const ImageItemContainer& imgs, const ImageItemContainer& glows,
                                                 ItemBase* cursor)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, texts, cursor, 0),
      m_img(imgs),
      m_glow(glows) {
    for (size_t i = 0; i < m_img.size(); ++i) {
        if (m_img[i]) m_img[i]->SetParent(this);
    }
    for (size_t i = 0; i < m_glow.size(); ++i) {
        if (m_glow[i]) m_glow[i]->SetParent(this);
    }
}

VEditFavoriteButtonCtrl::~VEditFavoriteButtonCtrl() {}

// Stock 0x003092b0 (VEditFavoriteButtonCtrl::SetText; no decompile export)
void VEditFavoriteButtonCtrl::SetText(int idx, uint32_t str_id) {
    IgdtButton::SetText(idx, str_id);
}

// Stock 0x003092bc (VEditFavoriteButtonCtrl::SetText; no decompile export)
void VEditFavoriteButtonCtrl::SetText(int idx, const char* utf8) {
    IgdtButton::SetText(idx, utf8);
}

// Stock 0x003092c8 (VEditFavoriteButtonCtrl::SetText; no decompile export)
void VEditFavoriteButtonCtrl::SetText(int idx, const wchar_t* wstr) {
    if (IgdtTextItem* txt = GetTextItem(idx)) txt->SetText(wstr, 0);
}

// 0x003092cc VEditFavoriteButtonCtrl::SetText
void VEditFavoriteButtonCtrl::SetText(const QString& first_name, const QString& last_name, const QString& number,
                                      int sort_type) {
    QString line1;
    QString line2;
    if (first_name.isEmpty() && last_name.isEmpty()) {
        line1 = number;
    } else if (first_name.isEmpty()) {
        line1 = last_name;
    } else if (last_name.isEmpty()) {
        line1 = first_name;
    } else if (sort_type == 0) {
        line1 = last_name;
        line2 = first_name;
    } else {
        line1 = first_name;
        line2 = last_name;
    }
    if (IgdtTextItem* t0 = GetTextItem(0)) t0->SetText(line1, 0);
    if (IgdtTextItem* t1 = GetTextItem(1)) t1->SetText(line2, 0);
}

// 0x0030a800 VEditFavoriteButtonCtrl::SetImg
void VEditFavoriteButtonCtrl::SetImg(int idx, uint32_t state_idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= m_img.size() || static_cast<size_t>(idx) >= m_glow.size()) return;
    if (m_img[idx]) m_img[idx]->SetDynIndex(static_cast<int>(state_idx));
    if (m_glow[idx]) m_glow[idx]->SetDynIndex(static_cast<int>(state_idx));
}

} // namespace STDPlusLogicalControlLibrary
