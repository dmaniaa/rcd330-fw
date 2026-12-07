// File name is ours; stock name unknown.
//
// Hard-key focus of the IGDT screen key handlers. A new key press walks the
// layers from the top; the first screen whose handler returns bit 0 set takes
// the key's focus, and the key's later states go to that screen only while it
// is still on a layer. A key that no handler took (result 0) is re-posted to
// the filter chain by the caller.
//
// Threading: VDisplayTask thread only (no locks; handlers may take the page
// mutex, so the caller must not hold the IGDT mutex while dispatching).
#ifndef RCD330_HMI_DISPLAY_IGDT_IGDT_KEYFOCUS_H
#define RCD330_HMI_DISPLAY_IGDT_IGDT_KEYFOCUS_H

#include <stdint.h>

enum { IGDT_KEY_LAYER_COUNT = 29 };

// The handler argument: code = key << 8 | state (bit 7 is stock's layer flag
// 0x20, never set here). sub is stock's layer instance byte (ours 0xff).
struct IgdtKeyEvent {
    uint8_t screen;
    uint16_t code;
    uint8_t sub;
};
typedef unsigned (*IgdtScreenKeyHandler)(const IgdtKeyEvent* ev);

struct IgdtKeyFocus {
    uint16_t held_key;    // 0x00a0f76c: 0xffff none
    uint8_t first_state;  // 0x00a0f76e: state of the press that set held_key
    uint8_t focus;        // 0x00a0f76f: screen holding the key, 0xff none
};

void IgdtKeyFocusInit(IgdtKeyFocus& f);
// Returns true when the key must not be re-posted: taken by a handler, or
// dropped because another key is held. layers: screen per layer (0xff empty),
// handlers: per screen id (NULL none).
bool IgdtKeyFocusDispatch(IgdtKeyFocus& f, const uint8_t layers[IGDT_KEY_LAYER_COUNT],
                          const IgdtScreenKeyHandler handlers[256], uint8_t key, uint8_t state);
// 0x0031c5e0(key, 0xff): forgets the held key and its focus if it is `key`.
void IgdtKeyFocusRelease(IgdtKeyFocus& f, uint8_t key);

#endif // RCD330_HMI_DISPLAY_IGDT_IGDT_KEYFOCUS_H
