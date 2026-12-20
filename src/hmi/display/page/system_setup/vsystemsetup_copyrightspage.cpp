#include "display/page/system_setup/setup_text.h"
#include "display/page/system_setup/vsystemsetup_copyrightspage.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
// 0x002387f0 VSystemCopyrightsPage::GetScrollBarCopyrights
Scrollbar* GetScrollBarCopyrights() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1000d5e, 0, 0x1000d5e, 0x1000d5e, 0, no_text, 0, 0);
    IgdtButton* down =
        new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1000d5f, 0, 0x1000d5f, 0x1000d5f, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100008c, 0, 0x4100008c, 0x1000d60, 0, no_text,
                                      0, 0x4100008c);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42105954, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42105955, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42105956, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* background =
        new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40102706, 0, track, no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40102705, 0x40102705, up, down, indicator, background, 0, 100, 6);
}

}

extern const char* const g_copyrightLines[2095];

// 0x00238c10 VSystemCopyrightsPage::VSystemCopyrightsPage
VSystemCopyrightsPage::VSystemCopyrightsPage() : VSetupTextPage(0xea, 2095) {
    hmi_wrapper_igdt_set_text_id(0xafe, 0x18922);
}

// 0x002383f8 VSystemCopyrightsPage::IgdtKeyHandler
unsigned VSystemCopyrightsPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xea, ev->code) : 0;
}

// 0x00238520 VSystemCopyrightsPage::BindDataToItem
QString VSystemCopyrightsPage::Line(int row) const {
    return QString::fromUtf8(g_copyrightLines[row]);
}

VSetupTextPage::VSetupTextPage(int screen, int count)
    : m_screen(screen), m_count(count), m_first(0), m_down(-1), m_start(0) {
    const bool ea = screen == 0xea;
    ControlCreator::CreateComposite(this, screen, ea ? 0x40102702 : 0x40102744, 2, 63, 725, 415, 3);
    IgdtButton* back;
    if (ea) {
        back = new IgdtButton(719, 1, 61, 61, 0, 0, 0x10001d, 0x1000391, 0, static_cast<IgdtTextItem*>(0), 0, 0);
        AddChild(back);
    } else {
        back = ControlCreator::CreateButton(this, screen, 0x40102747, 719, 1, 61, 61, 1);
    }
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateComposite(this, screen, ea ? 0x40100a32 : 0x4010274d, 0, 61, 800, 12, 1);
    TintSoundItems(ea ? 0x42101443 : 0x421059c6, 3, 0xffd88000);
    ControlCreator::CreateComposite(this, screen, ea ? 0x40102704 : 0x4010274e, 0, 63, 800, 418, 3);
    m_bar = ea ? GetScrollBarCopyrights() : Scrollbar::CreateDefault();
    if (m_bar) {
        AddChild(m_bar);
        connect(m_bar, SIGNAL(SigStartlistindex(Item*,int32_t,int32_t)), this, SLOT(OnScroll(Item*,int32_t,int32_t)));
    }
    for (int i = 0; i < 9; ++i) {
        m_lines[i] = new IgdtTextItem(61, 79 + i * 40, 607, 49, (ea ? 0xae3 : 0xb0e) + i, 11,
                                      0, 0, 0, (ea ? 0x45100adc : 0x45100b07) + i, 0);
        AddChild(m_lines[i]);
        m_lines[i]->SetColor(ea ? 0xff1a1a1a : 0xffffffff);
    }
}

// 0x002386d0 VSystemCopyrightsPage::Start
void VSetupTextPage::Start() {
    VBasePage::Start();
    if (m_bar) {
        m_bar->SetStep(1);
        m_bar->SetRange(m_count, 9);
        m_bar->SetVisibility(true);
    }
    UpdateList();
}

void VSetupTextPage::UpdateList() {
    for (int i = 0; i < 9; ++i) m_lines[i]->SetText(Line(m_first + i), 0);
    if (m_bar) m_bar->SetStartIndex(m_first);
}

void VSetupTextPage::OnScroll(Item*, int32_t first, int32_t) {
    first = SetupFirstLine(first, m_count);
    if (first == m_first) return;
    m_first = first;
    UpdateList();
}

// 0x00238710 VSystemCopyrightsPage::RREUpHandler
void VSetupTextPage::RREUpHandler() { OnScroll(0, m_first + 1, 0); }

// 0x00238778 VSystemCopyrightsPage::RREDnHandler
void VSetupTextPage::RREDnHandler() { OnScroll(0, m_first - 1, 0); }

void VSetupTextPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    VBasePage::TouchScreenHandler(x, y, type);
    if (type == 4) {
        m_down = x < 722 && y >= 63 ? y : -1;
        m_start = m_first;
    } else if (type == 3 && m_down >= 0) {
        OnScroll(0, m_start + (m_down - y) / 40, 0);
    } else if (type == 5) m_down = -1;
}

// 0x002386bc VSystemCopyrightsPage::OnBtnBackClicked
void VSetupTextPage::OnBtnBackClicked() {
    // Stock 0x0015d7bc returns to the main page before removing EC.
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (m_screen == 0xec) display->InsertPage(display->GetMainPage());
    display->RemovePage(m_screen);
}
