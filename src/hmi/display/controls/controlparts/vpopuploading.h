// Stock source: display/controls/controlparts/vpopuploading.cpp
//
// The "loading" banner of screen 0xed: an 800 x 90 composite background
// (node 0x40102777, added to the owner) and one text item (move group
// 0x40102778) showing string 0x19185. It hides itself 200 ms after it is
// shown (single-shot timer).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPOPUPLOADING_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPOPUPLOADING_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

class QTimer;
namespace STDPlusLogicalControlLibrary {
class ComplexControl;
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

// Global namespace in stock (typeinfo "13VPopupLoading").
class VPopupLoading : public STDPlusLogicalControlLibrary::ItemBase {
    Q_OBJECT
public:
    VPopupLoading(STDPlusLogicalControlLibrary::ComplexControl* owner, int32_t x, int32_t y, int32_t w, int32_t h,
                  uint32_t move_id, uint32_t visibility_id);
    virtual ~VPopupLoading();

    // Stock slot 0xa4 (name ours): show and (re)start the hide timer, or
    // hide and stop it.
    virtual void SetActive(bool active);
    // Stops the hide timer.
    virtual void OnStop();

private slots:
    void onTimeout();

private:
    STDPlusLogicalControlLibrary::ComplexControl* m_owner;     // +0x40
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text;        // +0x44
    STDPlusLogicalControlLibrary::CompositeItem* m_background; // +0x48, owned by m_owner
    QTimer* m_timer;                                           // +0x4c
};

#endif
