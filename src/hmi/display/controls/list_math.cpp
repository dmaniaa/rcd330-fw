// File name is ours; stock name unknown.
#include "display/controls/list_math.h"

// Scrollbar::SetStartIndex (0x002e292c) without the "free start" flag
// (+0x84, never set by the tuner lists).
int ListScrollTo(int index, int count, int visible) {
    if (index < 0 || visible >= count) return 0;
    const int last = count - visible;
    return index < last ? index : last;
}

// Scrollbar::CalcIndicatorPos (0x002e2300): __aeabi_uidiv(h * first, count - visible).
int ScrollIndicatorPos(int first, int count, int visible, int track_h, int ind_h) {
    if (visible >= count) return 0;
    const unsigned range = (unsigned)(track_h - ind_h);
    return (int)(range * (unsigned)first / (unsigned)(count - visible));
}

// Scrollbar::OnIndStopDrag (0x002e27a8): signed __aeabi_idiv / idivmod.
int ScrollIndexFromDrag(int dy, int range_h, int count, int visible, int step) {
    const int range = count - visible;
    if (range <= 0) return 0;
    int v = 0;
    if (range_h != 0) {
        v = range * dy / range_h;
        if (step != 0) v = (v / step) * step + (step / 2 < v % step ? step : 0);
    }
    return v < range ? v : range;
}

// ListElem::OnScrollBarDisplayed (0x002d27b0): the jump table on the type.
int ListElemScrollbarWidth(int type, bool displayed) {
    switch (type) {
    case 0:
    case 2:
    case 10:
    case 13:
        return displayed ? 685 : 756;
    case 1:
    case 3:
        return displayed ? 685 : 758;
    case 4:
    case 5:
        return displayed ? 342 : 379;
    case 9:
        return displayed ? 248 : 319;
    case 11:
        return displayed ? 635 : 712;
    default:
        return -1;
    }
}

int PresetsBarIndexAt(int x, int bar_x, int slot_w, int slots) {
    if (slot_w <= 0 || slots <= 0 || x < bar_x) return -1;
    const int idx = (x - bar_x) / slot_w;
    return idx < slots ? idx : -1;
}

// The (1 << type) & 0x3f2f test StaticList repeats on every element
// (types >= 14 never match).
bool ListTypeAddsRow(int type) {
    return type >= 0 && type < 14 && ((1 << type) & 0x3f2f) != 0;
}

// The (1 << type) & 0xd0 test of StaticList::UpdateList (0x002d4564).
bool ListTypeAddsColumn(int type) {
    return type >= 0 && type < 14 && ((1 << type) & 0xd0) != 0;
}

// StaticList::UpdateList (0x002d4564): MoveTo(x, y), then advance.
void StaticListLayout(const ListRowGeom* rows, int n, int gap, int* out_x, int* out_y) {
    int x = 0;
    int y = 0;
    for (int i = 0; i < n; ++i) {
        out_x[i] = x;
        out_y[i] = y;
        if (ListTypeAddsRow(rows[i].type)) {
            x = 0;
            y += rows[i].h + gap;
        } else if (ListTypeAddsColumn(rows[i].type)) {
            x += rows[i].w;
        }
    }
}

// StaticList::GetListEntireHeight (0x002d2f58).
int StaticListEntireHeight(const ListRowGeom* rows, int n, int gap) {
    int h = 0;
    for (int i = 0; i < n; ++i) {
        if (ListTypeAddsRow(rows[i].type)) h += rows[i].h + gap;
    }
    return h;
}

// StaticList::GetItemY (0x002d3050), walking the original elements up to
// original[idx].
int StaticListItemY(const ListRowGeom* rows, int n, int idx, int gap) {
    int y = 0;
    for (int i = 0; i < n && i < idx; ++i) {
        if (rows[i].visible && ListTypeAddsRow(rows[i].type)) y += rows[i].h + gap;
    }
    return y;
}

// StaticList::GetFirstItemIteratorOnView (0x002d31b8).
int StaticListFirstOnView(const ListRowGeom* rows, int n, int scroll, int gap) {
    int left = scroll;
    int result = 0;
    if (left > 0) {
        int i = 0;
        do {
            if (i == n) return n;
            result = i + 1;
            if (ListTypeAddsRow(rows[i].type)) left -= rows[i].h + gap;
            i = result;
        } while (left > 0);
    }
    return result;
}

// StaticList::GetLastItemIteratorOnView (0x002d32bc).
int StaticListLastOnView(const ListRowGeom* rows, int n, int first, int height, int gap) {
    int left = height;
    int result = first;
    if (-gap < left) {
        int i = first;
        do {
            if (i == n) return n;
            result = i + 1;
            if (ListTypeAddsRow(rows[i].type)) left -= rows[i].h + gap;
            i = result;
        } while (-gap < left);
    }
    return result;
}

// StaticList::IsOnTheView (0x002d34b8), after the index and visibility checks.
bool StaticListIsOnTheView(int item_y, int scroll, int height, int gap) {
    return scroll <= item_y && item_y < scroll + height + gap;
}

// StaticList::UpdateList (0x002d4564): the 0x19b / 0x198 height branches.
bool StaticListEndScroll(int entire, int height, int scroll, int gap, int* out) {
    if (height == 0x19b) {
        if (entire - scroll < height + gap) {
            *out = entire - (height + gap);
            return true;
        }
    } else if (height == 0x198) {
        if (entire - scroll < height) {
            *out = entire - height;
            return true;
        }
    }
    return false;
}

// Name is ours: the clamp of 0x002e9770 / 0x002e4668.
int ClampToCount(int idx, int count) {
    if (idx >= count) idx = count - 1;
    return idx < 0 ? 0 : idx;
}

// Name is ours: the indicator step of VSwitcherCtrl::SetCount (0x002e9aa0).
double SwitcherIndicatorStep(int width, int count, int ind_w) {
    const double free_w = (double)width / (double)count - (double)ind_w;
    if (count == 1) return free_w * 0.5;
    return free_w / (double)(count - 1);
}

// Name is ours: RefreshIndicator, inlined in VSwitcherCtrl::SetIndex (0x002e9770).
int SwitcherIndicatorX(int index, int count, int width, double step) {
    if (count < 1) return 0;
    const int base = index * width / count;
    const int extra = count == 1 ? (int)step : (int)((double)index * step);
    return base + extra;
}

// Name is ours: the page-shift clamp of 0x002e5688 / 0x002e4c8c.
int ElasticClampShift(int dx, int first_x, int last_x, int last_w, int rel_x, int w, int margin) {
    const int left = rel_x + margin;
    if (left < dx + first_x) return left - first_x;
    const int right = rel_x + w - margin;
    if (dx + last_x + last_w < right) return right - (last_x + last_w);
    return dx;
}

// Name is ours: the step of VElasticCtrl::OnAdjusting (0x002e4c8c).
int ElasticAdjustStep(int d, int adjust_count, int factor, int delta) {
    int step = 0;
    // factor == 0 cannot happen through VElasticCtrl (SetFactor clamps to
    // 1, the default is 200); kept because stock tests it.
    if (adjust_count >= 1 && factor != 0) step = d * adjust_count / factor + delta;
    if (d >= 0) return step < d ? step : d;
    return step > d ? step : d;
}

// Name is ours: the index guard VTunerPresetsBar's slots need (stock has none).
bool PresetsBarSlotValid(int idx, int count) {
    return idx >= 0 && idx < count;
}

// No origin tag: the scroll maths of VDropdownCtrl::ShowDropDown (0x002dfe7c).
int DropdownScrollOffset(int index, int row_h, int item_y, int page_h, int rows_h) {
    int off = index * row_h - item_y;
    if (off < 0) off = 0;
    const int max = page_h - rows_h;
    if (max < off) off = max;
    return off;
}

namespace {

// The icon moves of updatelistbtndisplay: the first or second icon set at x
// (pressed icon 0x1e higher: y -14 instead of 0x10) with its index, or parked.
void PlaceIcons(MediaBrwListBtnLayout* l, int first, int32_t x, int index) {
    for (int i = 0; i < 3; ++i) {
        MediaBrwIconMove& m = l->icons[first + i];
        m.move = true;
        m.x = x;
        m.y = (first + i == kMediaFirstIconPressed) ? -14 : 0x10;
        m.set_index = true;
        m.index = index;
    }
}

void ParkIcons(MediaBrwListBtnLayout* l, int first) {
    for (int i = 0; i < 3; ++i) {
        MediaBrwIconMove& m = l->icons[first + i];
        m.move = true;
        m.x = 1000;
        m.y = 0;
        m.set_index = false;
        m.index = 0;
    }
}

} // namespace

// No origin tag: the decisions of VMediaBrwListBtnCtrl::updatelistbtndisplay
// (0x003026cc), which applies them.
MediaBrwListBtnLayout MediaBrwListBtnLayoutFor(int type, int sub_type, int first_index, int second_index) {
    MediaBrwListBtnLayout l;
    l.valid = false;
    for (int i = 0; i < kMediaIconCount; ++i) {
        l.icons[i].move = false;
        l.icons[i].x = l.icons[i].y = 0;
        l.icons[i].set_index = false;
        l.icons[i].index = 0;
    }
    l.move_text = false;
    l.text_x = 0;
    l.bg = 0;
    l.width_offset = 0;
    switch (type) {
    case 0:
        l.valid = true;
        l.width_offset = -55;   // 0xffc9
        if (sub_type == 0) {
            PlaceIcons(&l, kMediaFirstIconNormal, 0x10, first_index);
            ParkIcons(&l, kMediaSecondIconNormal);
        } else if (sub_type == 1 || sub_type == 2) {
            ParkIcons(&l, kMediaFirstIconNormal);
            PlaceIcons(&l, kMediaSecondIconNormal, 0x10, second_index);
            l.bg = sub_type == 1 ? 1 : 0;
        } else {
            return l;
        }
        l.move_text = true;
        l.text_x = 0x47;
        return l;
    case 1:
    case 2:
        l.valid = true;
        PlaceIcons(&l, kMediaFirstIconNormal, 0x47, first_index);
        PlaceIcons(&l, kMediaSecondIconNormal, 0x10, second_index);
        l.move_text = true;
        l.text_x = 0x7e;
        l.bg = type == 1 ? 1 : 0;
        l.width_offset = -110;  // 0xff92
        return l;
    case 3:
        l.valid = true;
        ParkIcons(&l, kMediaFirstIconNormal);
        ParkIcons(&l, kMediaSecondIconNormal);
        l.move_text = true;
        l.text_x = 0x18;
        return l;
    default:
        return l;
    }
}
