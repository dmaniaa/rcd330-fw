// File name is ours; stock name unknown.
#include "display/igdt/igdt_keyfocus.h"

namespace {

const uint16_t kNoKey = 0xffff;
const uint8_t kNone = 0xff;

IgdtKeyEvent MakeEvent(uint8_t screen, uint8_t key, uint8_t state) {
    IgdtKeyEvent ev;
    ev.screen = screen;
    ev.code = (uint16_t)(key << 8 | state);
    ev.sub = kNone;
    return ev;
}

// DEVIATION: stock checks the focus screen's own layer record (screen and
// instance byte); ours looks for the screen on any layer.
bool OnLayer(const uint8_t layers[IGDT_KEY_LAYER_COUNT], uint8_t screen) {
    for (int i = 0; i < IGDT_KEY_LAYER_COUNT; ++i) {
        if (layers[i] == screen) return true;
    }
    return false;
}

}  // namespace

void IgdtKeyFocusInit(IgdtKeyFocus& f) {
    f.held_key = kNoKey;
    f.first_state = 0;
    f.focus = kNone;
}

// TODO(phase3x): the focus hand-over a handler requests through
// 0x0031c5e0(key, screen) (0x00dfa084..0x00dfa088); no ported handler uses it.
// Stock 0x0031c1d0, merged into the 0x000657dc export (no origin tag).
bool IgdtKeyFocusDispatch(IgdtKeyFocus& f, const uint8_t layers[IGDT_KEY_LAYER_COUNT],
                          const IgdtScreenKeyHandler handlers[256], uint8_t key, uint8_t state) {
    if (f.held_key != kNoKey && f.held_key != key) return true;
    unsigned result = 0;
    if (f.held_key == key) {
        if (f.first_state == kNone) {
            result = 1;
        } else if (f.focus != kNone && OnLayer(layers, f.focus) && handlers[f.focus]) {
            const IgdtKeyEvent ev = MakeEvent(f.focus, key, state);
            result = handlers[f.focus](&ev);
        }
    } else {
        f.focus = kNone;
        f.held_key = key;
        f.first_state = state;
        for (int i = IGDT_KEY_LAYER_COUNT - 1; i >= 0; --i) {
            const uint8_t screen = layers[i];
            if (screen == kNone || !handlers[screen]) continue;
            const IgdtKeyEvent ev = MakeEvent(screen, key, state);
            result = handlers[screen](&ev);
            if (result & 1) {
                f.focus = screen;
                break;
            }
        }
    }
    if (state == 0) {
        f.held_key = kNoKey;
        f.focus = kNone;
    }
    return result != 0;
}

// 0x0031c5e0 IgdtKeyFocusRelease
void IgdtKeyFocusRelease(IgdtKeyFocus& f, uint8_t key) {
    if (f.held_key != key) return;
    f.held_key = kNoKey;
    f.first_state = 0;
    f.focus = kNone;
}
