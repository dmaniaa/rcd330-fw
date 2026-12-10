// Stock source: display/controls/controlparts/igdttextitem.cpp
//
// STDPlusLogicalControlLibrary::IgdtTextItem: one IGDT text (runtime text
// id = text_layout index) with optional glow images shown while pressed.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_IGDTTEXTITEM_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_IGDTTEXTITEM_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/controls/controlbase/itembase.h"
#include "display/igdt/igdt_textbuf.h"   // IgdtWchar

namespace STDPlusLogicalControlLibrary {

// DEVIATION: stock derives from a text base class (ctor 0x002f9334) that
// also registers the item in a global list (0x00a0f590) and keeps three
// QStrings; ours derives from ItemBase.
class IgdtTextItem : public ItemBase {
    Q_OBJECT
public:
    // A text with no rect (pages add it with AddChild).
    explicit IgdtTextItem(unsigned text_id);
    // ControlCreator::CreateText. color_tag is the text's dynamic tag
    // (0 when static); glow_* are the composite text's glow images.
    // unused70: stock's +0x70 (0 from CreateText; VPopupLoading passes its
    // move group), which nothing reads. DEVIATION: stock takes it 5th
    // (before text_id); ours takes it last with a default of 0.
    IgdtTextItem(int32_t x, int32_t y, int32_t w, int32_t h, unsigned text_id, uint8_t font, uint32_t glow_l,
                 uint32_t glow_c, uint32_t glow_r, uint32_t color_tag, uint32_t move_id, uint32_t unused70 = 0);
    virtual ~IgdtTextItem();

    unsigned GetTextId() const { return m_text_id; }
    uint8_t GetFont() const { return m_font; }
    uint32_t GetStringId() const { return m_str_id; }
    // Stock slot 0x10c returns the shown text. DEVIATION: ours returns the
    // QString form only (empty while a string id is shown).
    QString GetText() const { return m_text; }

    // Shows string str_id (re-translated on a language change) and sizes
    // the item to its measured width (IGDT_MeasureText).
    virtual void SetText(uint32_t str_id);
    // Shows a UTF-8 string; tabular != 0 maps the digits to the tabular
    // digit glyphs (U+F830..U+F839).
    virtual void SetText(const char* utf8, int tabular = 0);
    // The QString / wchar_t forms of the above (stock slots 0xbc / 0xb8).
    // The QString form also sizes the item to the measured width while the
    // measure flag (+0x8c, set by both constructors) is on.
    virtual void SetText(const QString& text, int tabular);
    virtual void SetText(const wchar_t* text, int tabular);
    // Stock slot 0xc4 (0x002cf624): localized template str_id with %1 = arg1.
    virtual void SetTextArg(uint32_t str_id, const QString& arg1);
    // Stock slot 0xcc (0x002cf668): localized template str_id with %1..%3
    // = the strings a1..a3 (kIgdtNoArg = none). Not measured.
    virtual void SetTextArgIds(uint32_t str_id, uint32_t a1, uint32_t a2, uint32_t a3);
    void SetGlowIds(uint32_t glow_l, uint32_t glow_c, uint32_t glow_r);
    virtual void ShowGlow(bool show);
    virtual void SetColor(uint32_t argb);
    uint32_t GetColor() const { return m_color; }
    // Stock slot 0x100 (0x002cf8b4, no decompile export): text width delta.
    virtual void SetWidthDelta(int16_t delta);

private:
    // What the text base holds (+0x6c, stock slot 0xdc): 1 a string id
    // (+0x4c), 2 a QString (+0x50), 4 a template with string-id arguments;
    // 3 and 5 come from setters ours lacks.
    enum TextType { TEXT_NONE = 0, TEXT_STR_ID = 1, TEXT_STRING = 2, TEXT_ARG_IDS = 4 };

    void MeasureAndResize(const IgdtWchar* text);

    uint32_t m_str_id;     // base +0x4c
    QString m_text;        // base +0x50
    int m_text_type;       // base +0x6c
    uint32_t m_unused70;   // +0x70
    unsigned m_text_id;    // +0x74
    uint8_t m_font;        // +0x78
    uint32_t m_glow[3];    // +0x7c..+0x84
    uint32_t m_color_tag;  // +0x88
    bool m_measure;        // +0x8c
    uint32_t m_color;      // ours
};

} // namespace STDPlusLogicalControlLibrary

#endif
