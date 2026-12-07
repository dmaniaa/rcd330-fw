// Stock source: display/controls/controlbase/vcursorlogic.cpp
#include "display/controls/controlbase/vcursorlogic.h"

#include "service/osal/osal_api.h"

#define CURSOR_NULL_LOG(what, func, line)                                                         \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlbase/vcursorlogic.cpp", func, line,         \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// DEVIATION: stock inlines the guarded static-local accessor into each
// caller (this copy sits in vtunermainpage.cpp); ours is one member.
// 0x0011d88c VCursorLogic::Instance
VCursorLogic* VCursorLogic::Instance() {
    static VCursorLogic s_instance;
    return &s_instance;
}

// 0x003057d8 VCursorLogic::VCursorLogic
VCursorLogic::VCursorLogic() : m_rre_op(0), m_shown(false) {}

// 0x00305740 VCursorLogic::RREUpHandler
void VCursorLogic::RREUpHandler() {
    if (!m_rre_op) {
        CURSOR_NULL_LOG("m_RREOp", "RREUpHandler", 0x3d);
        return;
    }
    m_rre_op->RREUpHandler();
    m_shown = true;
}

// 0x003056a8 VCursorLogic::RREDnHandler
void VCursorLogic::RREDnHandler() {
    if (!m_rre_op) {
        CURSOR_NULL_LOG("m_RREOp", "RREDnHandler", 0x4c);
        return;
    }
    m_rre_op->RREDnHandler();
    m_shown = true;
}

// 0x0030561c VCursorLogic::RREPushHandler
void VCursorLogic::RREPushHandler(int32_t key) {
    if (!m_rre_op) {
        CURSOR_NULL_LOG("m_RREOp", "RREPushHandler", 0x5c);
        return;
    }
    m_rre_op->RREPushHandler(key);
}

// Name is ours. No origin tag: stock VA 0x0030555c (vtable slot) is not a
// separate function in the decompilation export.
void VCursorLogic::SetRREOp(RREOperation* op) {
    m_rre_op = op;
}

// Name is ours. No origin tag: stock VA 0x00305564 (vtable slot) is not a
// separate function in the decompilation export.
RREOperation* VCursorLogic::TakeRREOp() {
    RREOperation* op = m_rre_op;
    m_rre_op = 0;
    return op;
}

// Name is ours. No origin tag: stock VA 0x003057f0 (vtable slot) is not a
// separate function in the decompilation export.
RREOperation* VCursorLogic::GetRREOp() const {
    return m_rre_op;
}

// Name is ours. No origin tag: stock VA 0x00305578 (vtable slot) is not a
// separate function in the decompilation export.
bool VCursorLogic::IsCursorShown() const {
    return m_shown;
}

// 0x00305580 VCursorLogic::ClearCursor
void VCursorLogic::ClearCursor(bool reset) {
    if (!m_rre_op) {
        CURSOR_NULL_LOG("m_RREOp", "ClearCursor", 0x90);
    } else {
        m_rre_op->ClearCursor();
    }
    if (reset) m_shown = false;
}

} // namespace STDPlusLogicalControlLibrary
