// Stock source: display/controls/controlparts/vigdteditfieldctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VIGDTEDITFIELDCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VIGDTEDITFIELDCTRL_H

#include <stdint.h>

#include <QtCore/QString>
#include <QtCore/QTimer>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class IgdtTextItem;
class VDynamicItem;

class VIgdtEditFieldCtrl : public ComplexControl {
    Q_OBJECT
public:
    VIgdtEditFieldCtrl(IgdtTextItem* text, unsigned dtext_id, VDynamicItem* cursor, uint32_t max_len);
    virtual ~VIgdtEditFieldCtrl();

    void SetString(const QString& value);
    QString GetString() const { return m_str; }
    int GetCharCount() const { return m_str.size(); }
    void InsertChar(uint32_t ch);
    void Backspace();
    void ClearAll();
    void MoveCursorLeft();
    void MoveCursorRight();
    void End();

signals:
    void SigCharNum(int count);
    void SigKeyChar(uint32_t ch);
    void SigString(QString text);

public slots:
    void OnKeyClicked(uint32_t ch);
    void OnBackSpaceClick(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBackSpaceLongPress(Item* item, int32_t x, int32_t y);
    void OnPreClick(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnNextClick(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCursorTimeout();

private:
    void UpdateInputField();

    IgdtTextItem* m_text;
    unsigned m_dtext_id;
    VDynamicItem* m_cursor;
    QString m_str;
    int m_cursor_pos;
    uint32_t m_max_len;
    uint8_t m_blink_state;
    QTimer m_cursor_timer;
};

} // namespace STDPlusLogicalControlLibrary

#endif
