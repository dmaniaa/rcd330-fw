#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

namespace STDPlusLogicalControlLibrary { class CompositeItem; }

class VSoundNormalVolumePopupPage : public VBasePage {
public:
    VSoundNormalVolumePopupPage();
    virtual int GetScreenId() const { return 0xde; }
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Stock 0x0014b9ec (no decompile export)
    static unsigned IgdtKeyHandler(const IgdtKeyEvent*) { return 0; }

private:
    void InitDataToDynamicWare();
    STDPlusLogicalControlLibrary::CompositeItem* m_valuefront;
    bool m_wide;
};
