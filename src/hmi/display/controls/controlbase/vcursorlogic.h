// Stock source: display/controls/controlbase/vcursorlogic.cpp
//
// STDPlusLogicalControlLibrary::VCursorLogic: the rotary-encoder (RRE)
// cursor. One instance (static local at 0x009704d4, guard 0x009704d0) holds
// the control that currently owns the cursor (an RREOperation: a list, a
// button group) and forwards the encoder up / down / push to it. A focused
// control that becomes disabled clears the cursor (IgdtButton::SetState).
//
// Threading: used on the VDisplayTask thread only (pages and controls).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_VCURSORLOGIC_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_VCURSORLOGIC_H

#include <stdint.h>

namespace STDPlusLogicalControlLibrary {

// Stock interface (name ours; the vtable slots VCursorLogic calls): the
// control that receives the encoder while it holds the cursor.
class RREOperation {
public:
    virtual ~RREOperation() {}
    virtual void RREUpHandler() = 0;     // slot +0x00
    virtual void RREDnHandler() = 0;     // slot +0x04
    // key: the knob key event (3 press; 4, 6, 8, 10 the release kinds),
    // passed straight through from VCursorLogic.
    virtual void RREPushHandler(int32_t key) = 0;   // slot +0x08
    virtual void ClearCursor() = 0;      // slot +0x0c
};

class VCursorLogic {
public:
    static VCursorLogic* Instance();

    VCursorLogic();
    virtual ~VCursorLogic() {}

    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int32_t key);
    // Names ours (stock slots +0x0c..+0x18).
    virtual void SetRREOp(RREOperation* op);
    virtual RREOperation* TakeRREOp();
    virtual RREOperation* GetRREOp() const;
    virtual bool IsCursorShown() const;
    // Clears the owner's cursor; reset also hides it (flag +0x08).
    virtual void ClearCursor(bool reset);

private:
    RREOperation* m_rre_op;   // +0x04
    bool m_shown;             // +0x08: set by up/down, cleared by ClearCursor(true)
};

} // namespace STDPlusLogicalControlLibrary

#endif
