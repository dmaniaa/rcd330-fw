// Stock source: display/page/diag/vdiag_displaytest.cpp
#include "display/page/diag/vdiag_displaytest.h"

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace {

const uint8_t kScrDiagDisplayTest = 0x25;
const uint32_t kStateDiagDisplayTest = 0x3000704u;
const uint8_t kCycleTicks = 200;

} // namespace

// 0x00205200 vdiag_displaytest::vdiag_displaytest
vdiag_displaytest::vdiag_displaytest()
    : m_style(0),
      m_ticks(0) {
    SetScreenId(kScrDiagDisplayTest);
}

// 0x00205274 vdiag_displaytest::~vdiag_displaytest
vdiag_displaytest::~vdiag_displaytest() {}

// 0x002052f8 vdiag_displaytest::Start
void vdiag_displaytest::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScrDiagDisplayTest, 0, this);
    m_style = 0;
    m_ticks = kCycleTicks;
    hmi_wrapper_igdt_set_state(kStateDiagDisplayTest, 0);
}

// Outside Ghidra export (0x00205334): vdiag_displaytest::End
void vdiag_displaytest::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrDiagDisplayTest, 0);
}

// Outside Ghidra export (0x00205358): vdiag_displaytest::TimeOut
void vdiag_displaytest::UpdateHeadlineDisplay() {
    uint8_t next_state = 0;
    if (DiagDisplayTestTick(&m_style, &m_ticks, &next_state)) {
        hmi_wrapper_igdt_set_state(kStateDiagDisplayTest, next_state);
    }
}

// Leaf stub at 0x002051f8 (outside Ghidra export): hmi_diag_display_test_event_handler
unsigned vdiag_displaytest::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
