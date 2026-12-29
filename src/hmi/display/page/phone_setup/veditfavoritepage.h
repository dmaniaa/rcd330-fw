// Stock source: display/page/phone_setup/veditfavoritepage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VEDITFAVORITEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VEDITFAVORITEPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VEditFavoriteButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VEditFavoritePage : public VBasePage {
    Q_OBJECT
public:
    VEditFavoritePage();
    virtual ~VEditFavoritePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    uint8_t GetDeleteFavSlot() const;          // 0x00130800
    QString GetDeleteFavName() const;          // 0x00130438

private slots:
    void OnDelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnClickEditBtn(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void InitDataToDynamicWare();
    void UpdatePreset();

    uint8_t m_del_slot;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_del_all;
    STDPlusLogicalControlLibrary::VEditFavoriteButtonCtrl* m_tiles[4];
};

#endif
