// Stock source: display/base/controlcreator.cpp
//
// ControlCreator builds controls from the IGDT scene tree of a screen:
// a page passes the screen id, the root node tag and the rect stock
// hard-codes for it, e.g. vAppNoConnection (0x0033a660):
//
//   ControlCreator::CreateComposite(this, 4, 0x40100164, 0, 0x182, 800, 0x5e, ICF_9_PARTS);
//   IgdtButton* info = ControlCreator::CreateButton(this, 4, 0x40100166, 0, 0x18c, 800, 0x54, ICF_9_PARTS);
//
// The (parent, ...) forms add the new control to the parent
// (ComplexControl::AddChild), which binds its signals to the parent's On*
// slots. The node walks are in display/base/control_layout.
#ifndef RCD330_HMI_DISPLAY_BASE_CONTROLCREATOR_H
#define RCD330_HMI_DISPLAY_BASE_CONTROLCREATOR_H

#include <stdint.h>

#include "display/base/control_layout.h"

namespace STDPlusLogicalControlLibrary {
class ComplexControl;
class CompositeBackground;
class CompositeItem;
class IgdtButton;
class IgdtImageItem;
class IgdtTextItem;
class ItemBase;
class VCompositeTextCtrl;
class VDynamicButton;
class VDynamicItem;
class VElasticCtrl;
class VMultiTextCtrl;
class VSelectButtonCtrl;
class VSwitcherCtrl;
class VTunerPresetsBar;
} // namespace STDPlusLogicalControlLibrary

class ControlCreator {
public:
    typedef STDPlusLogicalControlLibrary::ComplexControl ComplexControl;
    typedef STDPlusLogicalControlLibrary::CompositeBackground CompositeBackground;
    typedef STDPlusLogicalControlLibrary::CompositeItem CompositeItem;
    typedef STDPlusLogicalControlLibrary::IgdtButton IgdtButton;
    typedef STDPlusLogicalControlLibrary::IgdtImageItem IgdtImageItem;
    typedef STDPlusLogicalControlLibrary::IgdtTextItem IgdtTextItem;
    typedef STDPlusLogicalControlLibrary::ItemBase ItemBase;
    typedef STDPlusLogicalControlLibrary::VCompositeTextCtrl VCompositeTextCtrl;
    typedef STDPlusLogicalControlLibrary::VDynamicButton VDynamicButton;
    typedef STDPlusLogicalControlLibrary::VDynamicItem VDynamicItem;
    typedef STDPlusLogicalControlLibrary::VElasticCtrl VElasticCtrl;
    typedef STDPlusLogicalControlLibrary::VMultiTextCtrl VMultiTextCtrl;
    typedef STDPlusLogicalControlLibrary::VSelectButtonCtrl VSelectButtonCtrl;
    typedef STDPlusLogicalControlLibrary::VSwitcherCtrl VSwitcherCtrl;
    typedef STDPlusLogicalControlLibrary::VTunerPresetsBar VTunerPresetsBar;

    // Scene lookup (IgdtFindNodeByTag / IgdtCalcNodeRect on the VW tables).
    static const IgdtNode* GetElementRoot(uint8_t screen_id, uint32_t tag);
    static bool GetElementRect(const IgdtNode* node, int* x, int* y, int* w, int* h);

    // One image part (image node, or a state node's images); move_id is the
    // nearest dynamic group above it. NULL when the node is neither.
    static IgdtImageItem* CreateImage(const IgdtNode* node, uint32_t move_id);
    // One text item (text node or composite text with glow).
    static IgdtTextItem* CreateText(const IgdtNode* node, uint32_t move_id);
    // A CompositeItem / CompositeBackground of the root's image parts laid
    // out at (x, y, w, h) with `form` (CompositeForm). NULL when the root
    // yields no parts.
    static CompositeItem* CreateComposite(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h, int form);
    static CompositeBackground* CreateCompositeBackground(const IgdtNode* root, int32_t x, int32_t y, int32_t w,
                                                          int32_t h, int form);
    // An IgdtButton from a button root (see IgdtParseButtonNodes); `form`
    // lays out its background. NULL when the root is not a button.
    static IgdtButton* CreateButton(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h, int form);

    // A VSelectButtonCtrl from a select-button root (see
    // IgdtParseSelectButtonNodes). NULL when the root is not one.
    static VSelectButtonCtrl* CreateSelectButton(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h,
                                                 int form);
    // A VDynamicItem from a branch or state node at the node's rect. NULL
    // for NULL, a childless node or any other kind.
    static VDynamicItem* CreateDynamicItem(const IgdtNode* node);
    // A VDynamicButton from a branch root at the root's rect (see
    // IgdtCollectDynamicButtonTouchIds). NULL for anything else.
    static VDynamicButton* CreateDynamicButton(const IgdtNode* root);
    // One VCompositeTextCtrl over every child of root that is a text.
    static VCompositeTextCtrl* CreateCompositeText(const IgdtNode* root);
    // The same walk as CreateCompositeText, building a VMultiTextCtrl.
    static VMultiTextCtrl* CreateMultiText(const IgdtNode* root);
    // A page indicator: child 1 of root is the indicator (an LCR
    // composite), root's rect the track; the touch id is root's tag.
    static VSwitcherCtrl* CreateSwitcher(const IgdtNode* root);
    // A pager over root's first min(child_count, max_pages) children, one
    // VMoveableItem per page at (x + i * 800, y, w, h).
    static VElasticCtrl* CreateElastic(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h,
                                       int32_t margin, int32_t max_pages);
    // Page forms: look up `tag` on screen_id, create, add to parent.
    static CompositeItem* CreateComposite(ComplexControl* parent, uint8_t screen_id, uint32_t tag, int32_t x,
                                          int32_t y, int32_t w, int32_t h, int form);
    // The same without a parent (the main page's push-up background).
    static CompositeItem* CreateComposite(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y, int32_t w,
                                          int32_t h, int form);
    // The same as a CompositeBackground (the media list rows' backgrounds).
    static CompositeBackground* CreateCompositeBackground(ComplexControl* parent, uint8_t screen_id, uint32_t tag,
                                                          int32_t x, int32_t y, int32_t w, int32_t h, int form);
    // A CompositeBackground without a parent (the station list rows).
    static CompositeBackground* CreateCompositeBackground(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y,
                                                          int32_t w, int32_t h, int form);
    static IgdtButton* CreateButton(ComplexControl* parent, uint8_t screen_id, uint32_t tag, int32_t x, int32_t y,
                                    int32_t w, int32_t h, int form);
    // The same without a parent (stock still logs a NULL result).
    static IgdtButton* CreateButton(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y, int32_t w, int32_t h,
                                    int form);

    static VSelectButtonCtrl* CreateSelectButton(ComplexControl* parent, uint8_t screen_id, uint32_t tag, int32_t x,
                                                 int32_t y, int32_t w, int32_t h, int form);
    // The same without a parent (stock still logs a NULL result).
    static VSelectButtonCtrl* CreateSelectButton(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y, int32_t w,
                                                 int32_t h, int form);
    static VDynamicItem* CreateDynamicItem(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    static VDynamicItem* CreateDynamicItem(uint8_t screen_id, uint32_t tag);
    static VDynamicButton* CreateDynamicButton(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    static VCompositeTextCtrl* CreateCompositeText(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    // CreateImage(node, node tag) on (screen_id, tag), added to parent.
    static IgdtImageItem* CreateImage(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    static IgdtImageItem* CreateImage(uint8_t screen_id, uint32_t tag);
    // CreateText(node, node tag) on (screen_id, tag), added to parent.
    static IgdtTextItem* CreateText(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    static IgdtTextItem* CreateText(uint8_t screen_id, uint32_t tag);
    // The same through ParentAddItem (a second stock body of it).
    static IgdtTextItem* CreateTextItem(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    // CreateMultiText on (screen_id, tag), added to parent (NULL: none).
    static VMultiTextCtrl* CreateMultiText(ComplexControl* parent, uint8_t screen_id, uint32_t tag);
    static VMultiTextCtrl* CreateMultiText(uint8_t screen_id, uint32_t tag);
    // The tuner presets bar: bar is the elastic's root (pages of preset
    // branches), switcher the bank switcher's root.
    static VTunerPresetsBar* CreateTunerPresetsBar(uint8_t screen_id, const IgdtNode* bar, const IgdtNode* switcher);
    static VTunerPresetsBar* CreateTunerPresetsBar(ComplexControl* parent, uint8_t screen_id, uint32_t bar_tag,
                                                   uint32_t switcher_tag);
    static VTunerPresetsBar* ParentAddItem(ComplexControl* parent, VTunerPresetsBar* item);
    // parent->AddChild(item) (NULL parent: nothing); returns item.
    static CompositeItem* ParentAddItem(ComplexControl* parent, CompositeItem* item);
    static CompositeBackground* ParentAddItem(ComplexControl* parent, CompositeBackground* item);
    static IgdtButton* ParentAddItem(ComplexControl* parent, IgdtButton* item);
    static VSelectButtonCtrl* ParentAddItem(ComplexControl* parent, VSelectButtonCtrl* item);
    static VDynamicItem* ParentAddItem(ComplexControl* parent, VDynamicItem* item);
    static IgdtTextItem* ParentAddItem(ComplexControl* parent, IgdtTextItem* item);
    static IgdtImageItem* ParentAddItem(ComplexControl* parent, IgdtImageItem* item);
    static VMultiTextCtrl* ParentAddItem(ComplexControl* parent, VMultiTextCtrl* item);
};

#endif
