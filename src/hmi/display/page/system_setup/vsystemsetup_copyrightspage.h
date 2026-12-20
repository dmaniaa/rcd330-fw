#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"
#include <QtCore/QString>
namespace STDPlusLogicalControlLibrary { class Scrollbar; class IgdtTextItem; }

// Shared nine-line viewport used by the stock text lists on EA and EC.
class VSetupTextPage : public VBasePage {
    Q_OBJECT
public:
    VSetupTextPage(int screen, int count);
    virtual int GetScreenId() const { return m_screen; }
    virtual void Start();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);

private slots:
    void OnBtnBackClicked();
    void OnScroll(Item*, int32_t first, int32_t);

protected:
    void UpdateList();
    virtual QString Line(int row) const = 0;

private:
    int m_screen, m_count, m_first, m_down, m_start;
    STDPlusLogicalControlLibrary::Scrollbar* m_bar;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[9];
};

class VSystemCopyrightsPage : public VSetupTextPage {
public:
    VSystemCopyrightsPage();
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
private:
    virtual QString Line(int row) const;
};
