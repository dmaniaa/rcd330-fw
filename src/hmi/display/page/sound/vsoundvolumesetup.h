#pragma once
#include "display/page/base/basepage.h"
#include "display/igdt/igdt_keyfocus.h"

class VExpandButtonCtrl;
class VIgdtListExpandSliderCtrl;
namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class VDropdownCtrl;
class VSelectButtonCtrl;
}

class VSoundVolumeSetup : public VBasePage {
    Q_OBJECT
public:
    VSoundVolumeSetup();
    virtual int GetScreenId() const { return 0xfe; }
    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnRowClicked(Item* item);
    void OnExpandClicked(int row);
    void OnValueChanged(int row, int32_t value);
    void OnChoiceClicked(Item* item);

private:
    void Select(int row, bool dismissMenu = false);
    void Layout();
    void Rotate(int step);
    void SetValue(int row, int value);
    STDPlusLogicalControlLibrary::CompositeItem* m_cursor;
    VExpandButtonCtrl* m_button[4];
    VIgdtListExpandSliderCtrl* m_slider[4];
    STDPlusLogicalControlLibrary::IgdtButton* m_level[3];
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_menu[3];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_option[3][3];
    bool m_visible[7];
    int m_edit, m_focus;
};
