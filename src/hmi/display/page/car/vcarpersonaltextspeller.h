// Stock source: display/page/car/vcarpersonaltextspeller.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALTEXTSPELLER_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALTEXTSPELLER_H

#include "display/page/base/basepage.h"

class VCarPersonalTextSpeller : public VBasePage {
    Q_OBJECT
public:
    VCarPersonalTextSpeller();
    virtual ~VCarPersonalTextSpeller();

    virtual int GetScreenId() const { return 0x14; }
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALTEXTSPELLER_H
