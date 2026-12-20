#pragma once
#include "display/page/base/basepage.h"

class VCarFsgOperate : public VBasePage {
    Q_OBJECT
public:
    VCarFsgOperate();
    virtual int GetScreenId() const { return 0x0c; }
private slots:
    void OnBtnOKClicked();
};
