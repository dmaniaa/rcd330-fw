// Stock source: display/page/diag/vdiag_mqb_displaytest.cpp
#include "display/page/diag/vdiag_mqb_display_test.h"

#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace {

const uint8_t kScrMqbDisplayTest = 0x59;
const uint32_t kStateMqbDisplayTest = 0x3000da9u;

} // namespace

// 0x002a39ec vdiag_mqb_displaytest::vdiag_mqb_displaytest
vdiag_mqb_displaytest::vdiag_mqb_displaytest() {
    SetScreenId(kScrMqbDisplayTest);
}

// 0x002a3908 vdiag_mqb_displaytest::~vdiag_mqb_displaytest
vdiag_mqb_displaytest::~vdiag_mqb_displaytest() {}

void vdiag_mqb_displaytest::ApplyCurrentPattern() {
    const uint8_t pat = VDiagProxy::Instance()->GetDiagMQBDisplayTesttype();
    const int idx = DiagMqbDisplayTestStateIndex(pat);
    if (idx >= 0) {
        hmi_wrapper_igdt_set_state(kStateMqbDisplayTest, static_cast<uint16_t>(idx));
    }
}

// 0x002a38d8 vdiag_mqb_displaytest::Start
// DEVIATION: applies the selected pattern directly from Start() because this
// recreation does not dispatch stock's static IGDT presentation handler (0x002a3990).
void vdiag_mqb_displaytest::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScrMqbDisplayTest, 0, this);
    ApplyCurrentPattern();
}

// Outside Ghidra export (0x002a38c0): vdiag_mqb_displaytest::End
void vdiag_mqb_displaytest::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrMqbDisplayTest, 0);
}

void vdiag_mqb_displaytest::Resume() {
    VBasePage::Resume();
    ApplyCurrentPattern();
}

// Leaf stub at 0x002a39e4 (outside Ghidra export): hmi_mqb_display_test_event_handler
unsigned vdiag_mqb_displaytest::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
