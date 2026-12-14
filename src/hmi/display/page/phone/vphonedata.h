// Stock source: display/page/phone/vphonedata.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEDATA_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEDATA_H

#include <stdint.h>

#include <QtCore/QString>

uint32_t PhoneThemeTint();

class VPhoneData {
public:
    static VPhoneData* Instance();

    void SetPopupStatus(int status) { m_popup_status = status; }
    int GetPopupStatus() const { return m_popup_status; }
    void SetPhoneContactScrType(int type) { m_contact_scr_type = type; }
    int GetPhoneContactScrType() const { return m_contact_scr_type; }
    void SetPhoneCallStackScrType(int type) { m_callstack_scr_type = type; }
    int GetPhoneCallStackScrType() const { return m_callstack_scr_type; }
    void SetMultiReqFromMainDial(bool flag) { m_multi_req_from_dial = flag; }
    bool GetMultiReqFromMainDial() const { return m_multi_req_from_dial; }
    void SetUnknownNumFlag(bool flag) { m_unknown_num_flag = flag; }
    bool GetUnknownNumFlag() const { return m_unknown_num_flag; }
    void SetMailboxNumber(const QString& num) { m_mailbox = num; }
    QString GetMailboxNumber() const { return m_mailbox; }

    // Stock 0x00200730 (/ 0x002009f8; no decompile export)
    uint8_t GetPhoneContactPageId();
    uint8_t GetPhoneCallstackPageId();

    // Shared selection state between Phone/BT setup pages (stock VBTProxy fields).
    void SetFavoriteEditMode(bool active, int slot) {
        m_fav_edit_mode = active;
        m_fav_slot = slot;
    }
    bool IsFavoriteEditMode() const { return m_fav_edit_mode; }
    int GetFavoriteSlot() const { return m_fav_slot; }

    void SetSelectedDeviceId(uint8_t id) { m_selected_device_id = id; }
    uint8_t GetSelectedDeviceId() const { return m_selected_device_id; }

    void SetCallStackFilter(uint8_t filter) { m_callstack_filter = filter; }
    uint8_t GetCallStackFilter() const { return m_callstack_filter; }

    // Text speller / keypad input configuration (stock VKeypadData 0x001cd09c).
    void SetSpellerMode(int match_or_freetext, int title_type) {
        m_speller_mode = match_or_freetext;
        m_speller_title_type = title_type;
    }
    int GetSpellerMode() const { return m_speller_mode; }
    int GetSpellerTitleType() const { return m_speller_title_type; }

private:
    VPhoneData();

    int m_popup_status;
    int m_contact_scr_type;
    int m_callstack_scr_type;
    bool m_multi_req_from_dial;
    bool m_unknown_num_flag;
    QString m_mailbox;
    bool m_fav_edit_mode;
    int m_fav_slot;
    uint8_t m_selected_device_id;
    uint8_t m_callstack_filter;
    int m_speller_mode;
    int m_speller_title_type;
};

#endif
