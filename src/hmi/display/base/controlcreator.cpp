// Stock source: display/base/controlcreator.cpp
#include "display/base/controlcreator.h"

#include <vector>

#include "display/controls/controlbase/complexcontrol.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vcompositetextctrl.h"
#include "display/controls/controlparts/vdynamicbutton.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/velasticctrl.h"
#include "display/controls/controlparts/vmoveableitem.h"
#include "display/controls/controlparts/vmultitextctrl.h"
#include "display/controls/controlparts/vswitcherctrl.h"
#include "display/controls/controlparts/vtunerpresetsbar.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/igdt_tables.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

#define CREATOR_LOG(fmt, ...)                                                                         \
    do {                                                                                              \
        log_simple("ERROR", fmt, __VA_ARGS__);                                                        \
        printlog(3, "ERROR", "display/base/controlcreator.cpp", __FUNCTION__, __LINE__, fmt, __VA_ARGS__); \
    } while (0)

namespace {

const char kNullFmt[] = " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)";

void RectToXYWH(const IgdtElementRect& r, int32_t* x, int32_t* y, int32_t* w, int32_t* h) {
    *x = r.left;
    *y = r.top;
    *w = r.right - r.left + 1;
    *h = r.bottom - r.top + 1;
}

IgdtImageItem* NewImageItem(const IgdtImagePart& p) {
    int32_t x, y, w, h;
    RectToXYWH(p.rect, &x, &y, &w, &h);
    if (p.dyn_id == 0 && p.tag_count == 1) return new IgdtImageItem(x, y, w, h, p.tags[0], p.move_id);
    return new IgdtImageItem(x, y, w, h, p.dyn_id, p.tags, p.tag_count, p.move_id);
}

IgdtTextItem* NewTextItem(const IgdtTextPart& p) {
    int32_t x, y, w, h;
    RectToXYWH(p.rect, &x, &y, &w, &h);
    return new IgdtTextItem(x, y, w, h, p.text_id, p.font, p.glow[0], p.glow[1], p.glow[2], p.dyn_tag, p.move_id);
}

// The composite's image items (CreateImage for each part).
bool BuildParts(const IgdtNode* root, ItemContainer* items) {
    IgdtImagePart parts[IGDT_COMPOSITE_MAX_PARTS];
    const int n = IgdtCollectCompositeParts(g_igdtTablesVw, root, parts, IGDT_COMPOSITE_MAX_PARTS);
    for (int i = 0; i < n; ++i) items->push_back(NewImageItem(parts[i]));
    return n > 0;
}

uint32_t DynamicOrZero(uint32_t tag) {
    return (tag & IGDT_TAG_DYNAMIC) ? tag : 0;
}

// Stock 0x002dc1c4 / 0x002de43c: dynamic state/branch status child becomes a
// VMoveableItem centered on SetSize when SetButtonCenterAligned is enabled.
void AttachButtonIcon(IgdtButton* btn, const IgdtNode* status_node) {
    if (!btn || !status_node || (status_node->tag & IGDT_TAG_DYNAMIC) == 0) return;
    const uint32_t kind = (status_node->tag & IGDT_TAG_KIND_MASK) >> 24;
    if (kind == IGDT_KIND_STATE || (kind == IGDT_KIND_BRANCH && status_node->child_count != 0)) {
        int32_t ix = 0, iy = 0, iw = 0, ih = 0;
        RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, status_node), &ix, &iy, &iw, &ih);
        btn->SetIcon(new VMoveableItem(ix, iy, iw, ih, status_node->tag));
    }
}

} // namespace

// No origin tag: GetElementRoot is IgdtFindNodeByTag (control_layout.cpp).
const IgdtNode* ControlCreator::GetElementRoot(uint8_t screen_id, uint32_t tag) {
    return IgdtFindNodeByTag(g_igdtTablesVw, screen_id, tag);
}

// No origin tag: GetElementRect is IgdtGetElementRect (control_layout.cpp).
bool ControlCreator::GetElementRect(const IgdtNode* node, int* x, int* y, int* w, int* h) {
    return IgdtCalcNodeRect(g_igdtTablesVw, node, x, y, w, h);
}

// 0x002d6f04 ControlCreator::CreateImage
IgdtImageItem* ControlCreator::CreateImage(const IgdtNode* node, uint32_t move_id) {
    IgdtImagePart p;
    if (!IgdtResolveImagePart(g_igdtTablesVw, node, move_id, &p)) return 0;
    return NewImageItem(p);
}

// 0x002d6c30 ControlCreator::CreateText
IgdtTextItem* ControlCreator::CreateText(const IgdtNode* node, uint32_t move_id) {
    IgdtTextPart p;
    if (!IgdtResolveTextPart(g_igdtTablesVw, node, move_id, &p)) return 0;
    return NewTextItem(p);
}

// 0x002dbd04 ControlCreator::CreateComposite
CompositeItem* ControlCreator::CreateComposite(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h,
                                               int form) {
    if (!root) {
        CREATOR_LOG(kNullFmt, "pRoot", "CreateComposite", __LINE__);
        return 0;
    }
    ItemContainer items;
    if (!BuildParts(root, &items)) return 0;
    return new CompositeItem(x, y, w, h, root->tag, 0, form, items, DynamicOrZero(root->tag));
}

// 0x002dbf64 ControlCreator::CreateCompositeBackground
CompositeBackground* ControlCreator::CreateCompositeBackground(const IgdtNode* root, int32_t x, int32_t y, int32_t w,
                                                               int32_t h, int form) {
    if (!root) return 0;
    ItemContainer items;
    if (!BuildParts(root, &items)) return 0;
    return new CompositeBackground(x, y, w, h, root->tag, 0, form, items, DynamicOrZero(root->tag));
}

// TODO(phase3): a background that is a branch of composites becomes stock's
// multi-variant background (ctor 0x002c84b8, SetSize 0x002c82c4); ours
// builds no background for it and logs.
// 0x002dd4e0 ControlCreator::CreateButton
IgdtButton* ControlCreator::CreateButton(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h, int form) {
    IgdtButtonNodes nodes;
    if (!IgdtParseButtonNodes(g_igdtTablesVw, root, &nodes)) {
        CREATOR_LOG(" ==== HMI ==== ERROR: CreateButton: 0x%08x is not a button (%s ->: %d)", root ? root->tag : 0u,
                    "CreateButton", __LINE__);
        return 0;
    }
    CompositeBackground* bg = 0;
    if (nodes.background_is_branch) {
        CREATOR_LOG(" ==== HMI ==== ERROR: CreateButton: branch background 0x%08x not supported (%s ->: %d)",
                    nodes.background->tag, "CreateButton", __LINE__);
    } else {
        bg = CreateCompositeBackground(nodes.background, x, y, w, h, form);
    }
    IgdtTextPart parts[8];
    const int n = IgdtCollectButtonTexts(g_igdtTablesVw, nodes, parts, 8);
    TextItemContainer texts;
    for (int i = 0; i < n; ++i) texts.push_back(NewTextItem(parts[i]));
    IgdtButton* btn = new IgdtButton(x, y, w, h, root->tag, nodes.visibility_id, nodes.touch_id, nodes.dyn_id, bg,
                                     texts, 0, DynamicOrZero(root->tag));
    AttachButtonIcon(btn, nodes.status_node);
    return btn;
}

// Name is ours: stock logs this walk as "CreateButton" / "ParseButtonStatus".
// 0x002dcc04 ControlCreator::CreateSelectButton
VSelectButtonCtrl* ControlCreator::CreateSelectButton(const IgdtNode* root, int32_t x, int32_t y, int32_t w,
                                                      int32_t h, int form) {
    IgdtButtonNodes nodes;
    uint32_t status[4];
    if (!IgdtParseSelectButtonNodes(g_igdtTablesVw, root, &nodes, status)) {
        CREATOR_LOG(" ==== HMI ==== ERROR: CreateButton: 0x%08x is not a select button (%s ->: %d)",
                    root ? root->tag : 0u, "CreateButton", __LINE__);
        return 0;
    }
    CompositeBackground* bg = 0;
    if (nodes.background_is_branch) {
        CREATOR_LOG(" ==== HMI ==== ERROR: CreateButton: branch background 0x%08x not supported (%s ->: %d)",
                    nodes.background->tag, "CreateButton", __LINE__);
    } else {
        bg = CreateCompositeBackground(nodes.background, x, y, w, h, form);
    }
    IgdtTextPart parts[8];
    const int n = IgdtCollectButtonTexts(g_igdtTablesVw, nodes, parts, 8);
    TextItemContainer texts;
    for (int i = 0; i < n; ++i) texts.push_back(NewTextItem(parts[i]));
    // Stock member order: status parts 0, 1, 3, 2.
    const uint32_t members[VSelectButtonCtrl::kStatusCount] = {status[0], status[1], status[3], status[2]};
    VSelectButtonCtrl* btn = new VSelectButtonCtrl(x, y, w, h, root->tag, nodes.visibility_id, nodes.touch_id,
                                                   nodes.dyn_id, bg, texts, 0, DynamicOrZero(root->tag), members, 0);
    AttachButtonIcon(btn, nodes.status_node);
    return btn;
}

// Name is ours.
// 0x002d71b0 ControlCreator::CreateDynamicItem
VDynamicItem* ControlCreator::CreateDynamicItem(const IgdtNode* node) {
    if (!node || node->child_count == 0) return 0;
    const uint32_t dyn_id = IgdtDynamicControlId(node, true);
    if (dyn_id == 0) return 0;
    int32_t x, y, w, h;
    RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, node), &x, &y, &w, &h);
    return new VDynamicItem(x, y, w, h, dyn_id, node->tag, VDynamicBase::DYN_NONE);
}

// 0x002d94c8 ControlCreator::CreateDynamicButton
VDynamicButton* ControlCreator::CreateDynamicButton(const IgdtNode* root) {
    if (!root || root->child_count == 0) return 0;
    const uint32_t dyn_id = IgdtDynamicControlId(root, false);
    if (dyn_id == 0) return 0;
    if (root->child_first < 0) {
        CREATOR_LOG(kNullFmt, "pData", "CreateDynamicButton", 0x3ad);
        return 0;
    }
    int32_t x, y, w, h;
    RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, root), &x, &y, &w, &h);
    std::vector<uint32_t> ids(root->child_count);
    int missing = 0;
    ids.resize(IgdtCollectDynamicButtonTouchIds(g_igdtTablesVw, root, &ids[0], (int)ids.size(), &missing));
    for (int i = 0; i < missing; ++i) CREATOR_LOG(kNullFmt, "pData->child", "CreateDynamicButton", 0x3b3);
    return new VDynamicButton(x, y, w, h, dyn_id, root->tag, ids);
}

// DEVIATION: stock grows its vectors one CreateText at a time; ours
// collects at most 16 texts (the largest group seen holds three) and logs
// when a group has more children. CreateMultiText (0x002ded20) is the same
// walk building a VMultiTextCtrl.
// One text item and id per text child of root. False (nothing to build)
// for NULL or a childless root, and, logged, for a root without children
// in the table.
// No origin tag: the child walk of ControlCreator::CreateCompositeText
// (0x002def60) and CreateMultiText (0x002ded20), which both log
// "CreateCompositeText". Name is ours.
static bool CollectTextItems(const IgdtNode* root, std::vector<IgdtTextItem*>* texts, std::vector<int>* ids) {
    if (!root || root->child_count == 0) return false;
    if (root->child_first < 0) {
        CREATOR_LOG(kNullFmt, "pData", "CreateCompositeText", 0x359);
        return false;
    }
    enum { kMaxTexts = 16 };
    IgdtTextPart parts[kMaxTexts];
    int part_ids[kMaxTexts];
    const int n = IgdtCollectCompositeTexts(g_igdtTablesVw, root, parts, part_ids, kMaxTexts);
    if (n == kMaxTexts && root->child_count > kMaxTexts) {
        // Ours: stock has no cap, so it has no message for this.
        log_simple("ERROR", " ==== HMI ==== ERROR: CreateCompositeText 0x%08x: %d children, kept %d texts", root->tag,
                   (int)root->child_count, n);
    }
    for (int i = 0; i < n; ++i) {
        texts->push_back(NewTextItem(parts[i]));
        ids->push_back(part_ids[i]);
    }
    return true;
}

// 0x002def60 ControlCreator::CreateCompositeText
VCompositeTextCtrl* ControlCreator::CreateCompositeText(const IgdtNode* root) {
    std::vector<IgdtTextItem*> texts;
    std::vector<int> ids;
    if (!CollectTextItems(root, &texts, &ids)) return 0;
    int32_t x, y, w, h;
    RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, root), &x, &y, &w, &h);
    return new VCompositeTextCtrl(x, y, w, h, root->tag, texts, ids);
}

// Name is ours. STOCK-QUIRK: its NULL log names CreateCompositeText.
// 0x002ded20 ControlCreator::CreateMultiText
VMultiTextCtrl* ControlCreator::CreateMultiText(const IgdtNode* root) {
    std::vector<IgdtTextItem*> texts;
    std::vector<int> ids;
    if (!CollectTextItems(root, &texts, &ids)) return 0;
    int32_t x, y, w, h;
    RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, root), &x, &y, &w, &h);
    return new VMultiTextCtrl(x, y, w, h, root->tag, texts, ids);
}

// 0x002d82b4 ControlCreator::CreateSwitcher
VSwitcherCtrl* ControlCreator::CreateSwitcher(const IgdtNode* root) {
    if (!root || root->child_count < 2) return 0;
    if (root->child_first < 0) {
        CREATOR_LOG(kNullFmt, "pData", "CreateSwitcher", 0x395);
        return 0;
    }
    const IgdtNode* ind_node = IgdtNodeChild(g_igdtTablesVw, root, 1);
    int32_t x, y, w, h;
    RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, ind_node), &x, &y, &w, &h);
    CompositeItem* indicator = CreateComposite(ind_node, x, y, w, h, ICF_LCR);
    RectToXYWH(IgdtGetElementRect(g_igdtTablesVw, root), &x, &y, &w, &h);
    return new VSwitcherCtrl(x, y, w, h, root->tag, indicator);
}

// DEVIATION: stock takes the rect, margin and page limit as one int[6]
// ({x, y, w, h, margin, max_pages}); ours passes them as arguments.
// 0x002dbb14 ControlCreator::CreateElastic
VElasticCtrl* ControlCreator::CreateElastic(const IgdtNode* root, int32_t x, int32_t y, int32_t w, int32_t h,
                                            int32_t margin, int32_t max_pages) {
    const int pages = ElasticPageCount(root, max_pages);
    if (pages == 0) return 0;
    if (root->child_first < 0) {
        CREATOR_LOG(kNullFmt, "pData", "CreateElastic", 0x380);
        return 0;
    }
    std::vector<ItemBase*> items;
    for (int i = 0; i < pages; ++i) {
        const IgdtNode* page = IgdtNodeChild(g_igdtTablesVw, root, i);
        items.push_back(new VMoveableItem(x + i * 800, y, w, h, page ? page->tag : 0));
    }
    return new VElasticCtrl(x, y, w, h, margin, root->tag, items);
}

// 0x002d81f4 ControlCreator::CreateComposite
CompositeItem* ControlCreator::CreateComposite(ComplexControl* parent, uint8_t screen_id, uint32_t tag, int32_t x,
                                               int32_t y, int32_t w, int32_t h, int form) {
    return ParentAddItem(parent, CreateComposite(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// 0x002d8258 ControlCreator::CreateComposite
CompositeItem* ControlCreator::CreateComposite(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y, int32_t w,
                                               int32_t h, int form) {
    return ParentAddItem(0, CreateComposite(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// 0x002d879c ControlCreator::CreateCompositeBackground
CompositeBackground* ControlCreator::CreateCompositeBackground(ComplexControl* parent, uint8_t screen_id,
                                                               uint32_t tag, int32_t x, int32_t y, int32_t w,
                                                               int32_t h, int form) {
    return ParentAddItem(parent, CreateCompositeBackground(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// Name is ours (the station list rows' backgrounds, no parent).
// 0x002d8800 ControlCreator::CreateCompositeBackground
CompositeBackground* ControlCreator::CreateCompositeBackground(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y,
                                                               int32_t w, int32_t h, int form) {
    return ParentAddItem(0, CreateCompositeBackground(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// 0x002d8f10 ControlCreator::CreateButton
IgdtButton* ControlCreator::CreateButton(ComplexControl* parent, uint8_t screen_id, uint32_t tag, int32_t x,
                                         int32_t y, int32_t w, int32_t h, int form) {
    return ParentAddItem(parent, CreateButton(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// Stock copies (x, y, w, h, form) into the int[5] that 0x002dd4e0 takes.
// 0x002d8f74 ControlCreator::CreateButton
IgdtButton* ControlCreator::CreateButton(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y, int32_t w, int32_t h,
                                         int form) {
    return ParentAddItem(0, CreateButton(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// 0x002d8c94 ControlCreator::CreateSelectButton
VSelectButtonCtrl* ControlCreator::CreateSelectButton(ComplexControl* parent, uint8_t screen_id, uint32_t tag,
                                                      int32_t x, int32_t y, int32_t w, int32_t h, int form) {
    return ParentAddItem(parent, CreateSelectButton(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// 0x002d8cf8 ControlCreator::CreateSelectButton
VSelectButtonCtrl* ControlCreator::CreateSelectButton(uint8_t screen_id, uint32_t tag, int32_t x, int32_t y,
                                                      int32_t w, int32_t h, int form) {
    return ParentAddItem(0, CreateSelectButton(GetElementRoot(screen_id, tag), x, y, w, h, form));
}

// One image part of (screen_id, tag), moving with the node's own tag.
// 0x002d7860 ControlCreator::CreateImage
IgdtImageItem* ControlCreator::CreateImage(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    const IgdtNode* node = GetElementRoot(screen_id, tag);
    return ParentAddItem(parent, CreateImage(node, node ? node->tag : 0));
}

// 0x002d78a0 ControlCreator::CreateImage
IgdtImageItem* ControlCreator::CreateImage(uint8_t screen_id, uint32_t tag) {
    const IgdtNode* node = GetElementRoot(screen_id, tag);
    return ParentAddItem(0, CreateImage(node, node ? node->tag : 0));
}

// Name is ours.
// 0x002d79b0 ControlCreator::CreateDynamicItem
VDynamicItem* ControlCreator::CreateDynamicItem(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    return ParentAddItem(parent, CreateDynamicItem(GetElementRoot(screen_id, tag)));
}

// 0x002d79e4 ControlCreator::CreateDynamicItem
VDynamicItem* ControlCreator::CreateDynamicItem(uint8_t screen_id, uint32_t tag) {
    return ParentAddItem(0, CreateDynamicItem(GetElementRoot(screen_id, tag)));
}

// Name is ours: stock inlines ParentAddItem (its log names it).
// 0x002d97e4 ControlCreator::CreateDynamicButton
VDynamicButton* ControlCreator::CreateDynamicButton(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    VDynamicButton* item = CreateDynamicButton(GetElementRoot(screen_id, tag));
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// Name is ours: stock inlines ParentAddItem (its log names it).
// 0x002d9b7c ControlCreator::CreateCompositeText
VCompositeTextCtrl* ControlCreator::CreateCompositeText(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    VCompositeTextCtrl* item = CreateCompositeText(GetElementRoot(screen_id, tag));
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// Name is ours: stock inlines ParentAddItem (its log names it).
// 0x002d7404 ControlCreator::CreateText
IgdtTextItem* ControlCreator::CreateText(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    const IgdtNode* node = GetElementRoot(screen_id, tag);
    IgdtTextItem* item = CreateText(node, node ? node->tag : 0);
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// Name is ours (neither this nor 0x002d7404 has a recovered name). Same
// body as 0x002d7404, except that it calls ParentAddItem 0x002db268 instead
// of inlining it; ours keeps it under its own name, since the two cannot
// share one C++ signature.
// 0x002d78d8 ControlCreator::CreateTextItem
IgdtTextItem* ControlCreator::CreateTextItem(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    const IgdtNode* node = GetElementRoot(screen_id, tag);
    return ParentAddItem(parent, CreateText(node, node ? node->tag : 0));
}

// 0x002d7918 ControlCreator::CreateText
IgdtTextItem* ControlCreator::CreateText(uint8_t screen_id, uint32_t tag) {
    const IgdtNode* node = GetElementRoot(screen_id, tag);
    return ParentAddItem(0, CreateText(node, node ? node->tag : 0));
}

// Name is ours.
// 0x002d9a68 ControlCreator::CreateMultiText
VMultiTextCtrl* ControlCreator::CreateMultiText(ComplexControl* parent, uint8_t screen_id, uint32_t tag) {
    return ParentAddItem(parent, CreateMultiText(GetElementRoot(screen_id, tag)));
}

// Name is ours. Still logs a NULL result through ParentAddItem.
// 0x002d9a9c ControlCreator::CreateMultiText
VMultiTextCtrl* ControlCreator::CreateMultiText(uint8_t screen_id, uint32_t tag) {
    return ParentAddItem(0, CreateMultiText(GetElementRoot(screen_id, tag)));
}

// 0x002d9c94 ControlCreator::CreateTunerPresetsBar
VTunerPresetsBar* ControlCreator::CreateTunerPresetsBar(uint8_t screen_id, const IgdtNode* bar,
                                                        const IgdtNode* switcher) {
    PresetsBarTags tags;
    if (!bar) {
        CREATOR_LOG(kNullFmt, "pElastic", "CreateTunerPresetsBar", 0x3dd);
    } else if (bar->child_first < 0) {
        CREATOR_LOG(kNullFmt, "pElastic->child", "CreateTunerPresetsBar", 0x3de);
    } else {
        IgdtCollectPresetsBarTags(g_igdtTablesVw, bar, &tags);
        for (int p = 0; p < 6; ++p) {
            for (int i = 0; i < tags.missing[p]; ++i) {
                CREATOR_LOG(kNullFmt, "pBtnState->child", "CreateTunerPresetsBar", 0x3fe + p);
            }
        }
    }
    // The elastic: (0, 0xc0, 800, 0xba), margin 0xae on screen 0xf9 (else
    // 0xa8), at most three pages.
    VElasticCtrl* elastic = CreateElastic(bar, 0, 0xc0, 800, 0xba, screen_id == 0xf9 ? 0xae : 0xa8, 3);
    if (!elastic) return 0;
    VSwitcherCtrl* sw = CreateSwitcher(switcher);
    if (!sw) {
        delete elastic;
        return 0;
    }
    return new VTunerPresetsBar(screen_id, elastic, sw, tags.buttons, tags.texts, tags.nums);
}

// 0x002dafec ControlCreator::CreateTunerPresetsBar
VTunerPresetsBar* ControlCreator::CreateTunerPresetsBar(ComplexControl* parent, uint8_t screen_id, uint32_t bar_tag,
                                                        uint32_t switcher_tag) {
    const IgdtNode* bar = GetElementRoot(screen_id, bar_tag);
    const IgdtNode* sw = GetElementRoot(screen_id, switcher_tag);
    return ParentAddItem(parent, CreateTunerPresetsBar(screen_id, bar, sw));
}

// 0x002db1d4 ControlCreator::ParentAddItem
IgdtImageItem* ControlCreator::ParentAddItem(ComplexControl* parent, IgdtImageItem* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db268 ControlCreator::ParentAddItem
IgdtTextItem* ControlCreator::ParentAddItem(ComplexControl* parent, IgdtTextItem* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db708 ControlCreator::ParentAddItem
VMultiTextCtrl* ControlCreator::ParentAddItem(ComplexControl* parent, VMultiTextCtrl* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002dba80 ControlCreator::ParentAddItem
VTunerPresetsBar* ControlCreator::ParentAddItem(ComplexControl* parent, VTunerPresetsBar* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db9ec ControlCreator::ParentAddItem
VDynamicItem* ControlCreator::ParentAddItem(ComplexControl* parent, VDynamicItem* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db390 ControlCreator::ParentAddItem
VSelectButtonCtrl* ControlCreator::ParentAddItem(ComplexControl* parent, VSelectButtonCtrl* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db0ac ControlCreator::ParentAddItem
CompositeItem* ControlCreator::ParentAddItem(ComplexControl* parent, CompositeItem* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db140 ControlCreator::ParentAddItem
CompositeBackground* ControlCreator::ParentAddItem(ComplexControl* parent, CompositeBackground* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}

// 0x002db2fc ControlCreator::ParentAddItem
IgdtButton* ControlCreator::ParentAddItem(ComplexControl* parent, IgdtButton* item) {
    if (!item) {
        CREATOR_LOG(kNullFmt, "pControl", "ParentAddItem", 0xd6);
    } else if (parent) {
        parent->AddChild(item);
    }
    return item;
}
