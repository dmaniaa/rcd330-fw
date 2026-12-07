// Stock source: control_logic/mode/amfm/vamfmcmdfilter.cpp
#include "control_logic/mode/amfm/vamfmcmdfilter.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"

namespace {

const uint8_t kCmdAmfm = 0x0c;

}  // namespace

// 0x000aaf68 VAMFMCmdFilter::VAMFMCmdFilter
VAMFMCmdFilter::VAMFMCmdFilter(IFilterActions* actions) : VBaseFilter(actions) {}

// The message passes on unchanged (stock copies it and re-stores para[0]
// and para[2]).
// DEVIATION: stock passes para[2] (and para[3] for 0x12) to the senders
// for 0x12, 0x17, 0x18 and 0x1a too; ours take no argument there (they
// build the stock payload from the proxy's own state).
// 0x000aac88 VAMFMCmdFilter::HandleCmdMsg
FILTER_MSG VAMFMCmdFilter::HandleCmdMsg(const FILTER_MSG& msg) {
    if (msg.para[0] != kCmdAmfm) return msg;
    VAMFMProxy* p = VAMFMProxy::Instance();
    const uint8_t arg = msg.para[2];
    switch (msg.para[1]) {
    case 0x00: p->OnSeekUpOpera(); break;
    case 0x01: p->OnSeekDnOpera(); break;
    case 0x02: p->OnSeekStopOpera(); break;
    case 0x03:
    case 0x20: p->OnSeekCancelOpera(); break;
    case 0x04:
        p->OnStationListTypeOpera(arg);
        p->OnGetCurrentInfoOpera();
        p->OnGetTunerListOpera();
        p->OnGetSeekmodeOpera();
        break;
    case 0x05: p->OnBandModeOpera(arg); break;
    case 0x06: p->OnManualSeekUpOpera(); break;
    case 0x07: p->OnManualSeekDnOpera(); break;
    case 0x08: p->OnManualRepeatSeekUpOpera(); break;
    case 0x09: p->OnManualRepeatSeekDnOpera(); break;
    case 0x0a: p->OnScanOpera(); break;
    case 0x0b:
    case 0x1f: p->OnScanStopOpera(); break;
    case 0x0c:
    case 0x1b: p->OnPrestSetOpera((char)arg); break;
    case 0x0d: p->OnPrestCallOpera((char)arg); break;
    case 0x0e: p->OnAutoStoreOpera(); break;
    case 0x0f: p->OnAutoStoreCancelOpera(); break;
    case 0x10: p->OnInitAutoStoreOpera(); break;
    case 0x11: p->OnInitAutoStoreCancelOpera(); break;
    case 0x12: p->OnSetFrequencyOpera(); break;
    case 0x13: p->OnDeletePresetOpera((char)arg); break;
    case 0x14: p->OnDeletePresetAllOpera(); break;
    case 0x15: p->OnSetSeekmodeOpera(arg); break;
    case 0x16: p->OnSetSortingSTLOpera(arg); break;
    case 0x17: p->OnStationOrPresetNextOpera(); break;
    case 0x18: p->OnStationOrPresetPreviousOpera(); break;
    case 0x19: p->OnStationListParamOpera(arg); break;
    case 0x1a: p->OnStationListOpera(); break;
    case 0x1c: p->OnStationlistBackOpera(); break;
    case 0x1d: p->OnParaSetStartOpera(); break;
    case 0x1e: p->OnParaSettedDataSendOpera(); break;
    default: break;
    }
    return msg;
}
