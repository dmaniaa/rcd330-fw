// Stock source: display/controls/controlparts/slider.cpp
//
// STDPlusLogicalControlLibrary::Slider: drags a movable item (a list
// scrollbar's indicator button, the tuner frequency needle) inside a range
// rect. The slider's own position is the value point, clamped to
// [min_x, max_x] x [min_y, max_y]; the movable item follows it. A touch on
// the slider's touch group is forwarded to the movable (for its pressed
// look) and moves the value point by the finger's travel since the press.
//
// Threading: VDisplayTask thread only (touches arrive there).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_SLIDER_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_SLIDER_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

namespace STDPlusLogicalControlLibrary {

class Slider : public ItemBase {
    Q_OBJECT
public:
    // Takes ownership of movable. (x, y, w, h) is the value range in the
    // coordinates of the slider's position (absolute until it is parented).
    Slider(ItemBase* movable, uint32_t touch_id, int32_t x, int32_t y, int32_t w, int32_t h);
    virtual ~Slider();

    // Names ours (stock vtable slots +0xa4 / +0xa8 / +0xac).
    virtual void SetRange(int32_t x, int32_t y, int32_t w, int32_t h);
    // Any pointer may be NULL.
    virtual void GetRange(int32_t* x, int32_t* y, int32_t* w, int32_t* h) const;
    void SetOffset(int32_t off_x, int32_t off_y);
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);
    // Clamps (x, y) into the range, moves there and emits SigValueChanged
    // with the value (offset from the range origin).
    virtual void MoveTo(int32_t x, int32_t y);
    // Value forms of MoveTo / the position, relative to the range origin.
    // Names ours (slots +0xb8 / +0xbc / +0xc0).
    virtual void SetValue(int32_t x, int32_t y);
    virtual void GetValue(int32_t* x, int32_t* y) const;
    virtual void GetValueRange(int32_t* w, int32_t* h) const;
    // One axis (0 x, 1 y) of the above; other axes are ignored / -1.
    // Names ours.
    void SetAxisValue(int axis, int32_t value);
    int32_t GetAxisRange(int axis) const;
    // Moves reported since the press (Scrollbar skips that many
    // SigSliding). Names ours.
    int32_t GetMoveCount() const;
    void SetMoveCount(int32_t count);
    // Stock 0x002e10a4 writes the lock byte at +0x68: true keeps touches
    // from moving the slider (the media lists pass false).
    void SetLocked(bool locked);

signals:
    void SigStartSliding(Item* item, int32_t x, int32_t y);
    void SigSliding(Item* item, int32_t x, int32_t y);
    void SigEndSliding(Item* item, int32_t x, int32_t y);
    void SigValueChanged(int32_t x, int32_t y);

private:
    int32_t m_min_x, m_max_x;   // +0x44, +0x48
    int32_t m_min_y, m_max_y;   // +0x4c, +0x50
    int32_t m_off_x, m_off_y;   // +0x54, +0x58: movable position = value point - offset
    uint32_t m_touch_id;        // +0x5c
    ItemBase* m_movable;        // +0x60
    int32_t m_move_count;       // +0x64
    bool m_locked;              // +0x68: touches do not move the value point
};

} // namespace STDPlusLogicalControlLibrary

#endif
