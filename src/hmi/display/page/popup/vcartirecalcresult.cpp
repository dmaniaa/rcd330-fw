// Stock source: display/page/popup/vcartirecalcresult.cpp
#include "display/page/popup/vcartirecalcresult.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xa0;

} // namespace

// 0x00283924 scr_popup_car_tire_calc_result_event_handler
unsigned VCarTireCalcResultPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    if ((act == 4 || act == 5) &&
        (key == 1 || key == 2 || key == 4 || key == 5 || key == 6 ||
         (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2))) {
        VDisplayProxy::Instance()->ForceClosePage(0x94);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00283ba8 VCarTireCalcResultPage::VCarTireCalcResultPage
VCarTireCalcResultPage::VCarTireCalcResultPage()
    : m_background(0), m_textLine1(0), m_textLine2(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102310, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    m_textLine1 = new IgdtTextItem(0x8af);
    if (m_textLine1) m_textLine1->SetText("", 0);
    m_textLine2 = new IgdtTextItem(0x8b0);
    if (m_textLine2) m_textLine2->SetText("", 0);
    AddChild(m_textLine2);
    AddChild(m_textLine1);
}

// 0x0028386c VCarTireCalcResultPage::~VCarTireCalcResultPage
VCarTireCalcResultPage::~VCarTireCalcResultPage() {}

// 0x00283b80 VCarTireCalcResultPage::Start
void VCarTireCalcResultPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VCarTireCalcResultPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x002838fc VCarTireCalcResultPage::TouchScreenEvent
void VCarTireCalcResultPage::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    (void)x;
    (void)y;
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(0x94);
    }
}

// 0x002839d4 VCarTireCalcResultPage::InitDataToDynamicWare
void VCarTireCalcResultPage::InitDataToDynamicWare() {
    if (!m_textLine1 || !m_textLine2 || !m_background) return;
    m_textLine1->SetText("", 0);
    m_textLine2->SetText("", 0);
    const uint8_t result = VBAPProxy::Instance()->GetCarStatus().tpmsCalcResult;
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (result == 4) {
        if (lang != 1 && lang != 0 && lang != 2) {
            m_textLine1->SetText(0xaeeau);
            m_textLine2->SetText(0xaf75u);
            m_background->SetSize(800, 0x82);
            return;
        }
        m_textLine1->SetText(0xaeeau);
    } else {
        if (lang != 1 && lang != 0) {
            m_textLine1->SetText(0xae07u);
            m_textLine2->SetText(0xae92u);
            m_background->SetSize(800, 0x82);
            return;
        }
        m_textLine1->SetText(0xae07u);
    }
    m_background->SetSize(800, 0x5a);
}
