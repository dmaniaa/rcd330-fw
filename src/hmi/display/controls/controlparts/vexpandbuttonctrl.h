#pragma once
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
class VBasePage;

class VExpandButtonCtrl : public QObject {
    Q_OBJECT
public:
    VExpandButtonCtrl(VBasePage* page, int row);
    void SetText(uint32_t id) { if (button) button->SetText(0, id); }
    void SetValueText(const QString& text);
    void SetFocused(bool on) { if (button) button->SetSelected(on); }
    void SetExpanded(bool on);
    void MoveTo(int y);
    void Show(bool visible);
signals:
    void SigClicked(int row);
private slots:
    void Clicked() { emit SigClicked(index); }
private:
    int index;
    bool shown, expanded;
    STDPlusLogicalControlLibrary::IgdtButton* button;
    STDPlusLogicalControlLibrary::IgdtTextItem* value;
};
