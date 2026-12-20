#include "display/page/car/vcar_fsg_operate.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

// 0x00282cf4 VCarFsgOperate::VCarFsgOperate
// DEVIATION: only the unavailable option dialog used by System Setup.
// TODO(phase3f): select other messages from the vehicle restriction code.
VCarFsgOperate::VCarFsgOperate() {
    ControlCreator::CreateComposite(this, 0xc, 0x40100587, 0, 0, 800, 188, 3);
    ControlCreator::CreateComposite(this, 0xc, 0x40100588, 78, 60, 643, 3, 0);
    IgdtButton* ok = ControlCreator::CreateButton(this, 0xc, 0x40100589, 71, 57, 658, 69, 1);
    hmi_wrapper_igdt_set_text_id(0x11d, 0x152a5);
    hmi_wrapper_igdt_set_text_id(0x123, 0x15296);
    connect(ok, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnOKClicked()));
}

void VCarFsgOperate::OnBtnOKClicked() {
    VDisplayProxy::Instance()->RemovePage(0x0c);
}
