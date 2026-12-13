#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEMAINPAGE_H

#include <stdint.h>

class VBasePage;
struct IgdtKeyEvent;

// Builds the Phone area screens and overlays. Screen IDs and layers come
// from the retail page table. The controls use the recreated panel layout.
VBasePage* CreatePhonePage(uint8_t screen);
bool IsPhonePage(uint8_t screen);
unsigned PhonePageIgdtKeyHandler(const IgdtKeyEvent* ev);

#endif
