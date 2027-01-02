// Stock source: display/page/etm/vetmaudiomanage.cpp
//
// Screen 0x2b: ETM Audio Management submenu (Volume Level, Sound settings, Loudness, Audio Framework Service).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOMANAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOMANAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMAudioManagePage : public VBasePage {
    Q_OBJECT
public:
    VETMAudioManagePage();
    virtual ~VETMAudioManagePage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnVolumeClicked();
    void OnBtnSoundClicked();
    void OnBtnLoudnessClicked();
    void OnBtnAudioClicked();

private:
    void InitScreen();

    uint8_t m_loudness;                                  // +0x68
    STDPlusLogicalControlLibrary::StaticList* m_list;    // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title; // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;// +0x74
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOMANAGE_H
