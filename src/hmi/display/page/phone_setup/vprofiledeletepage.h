// Stock source: display/page/phone_setup/vprofiledeletepage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPROFILEDELETEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_SETUP_VPROFILEDELETEPAGE_H

#include <stdint.h>

#include <vector>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VProfileDelPage : public VBasePage {
    Q_OBJECT
public:
    VProfileDelPage();
    virtual ~VProfileDelPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    int GetDeleteProfileIndex() const;  // 0x0012b6ac

private slots:
    void OnBackButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDelButton(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem0Button(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem1Button(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem2Button(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItem3Button(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void UpdateListData();
    void DeleteProfile(int idx);

    int m_del_index;
    STDPlusLogicalControlLibrary::IgdtButton* m_rows[4];
    STDPlusLogicalControlLibrary::StaticList* m_list;
    std::vector<BtUserProfile> m_profiles;
};

#endif
