// LVGL 호스트: 도면의 위젯을 LVGL 객체로 만든다(스타일, 변수 묶기, 키보드·모달 연결)
#include "lvhost_in.h"
#include "higenis_fx.h"
#include "higenis_widgets.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

namespace lvhost {

// 변수: 도면의 변수마다 LVGL subject 하나. 위젯을 묶으면 값이 함께 바뀐다
std::map<std::string, lv_subject_t> g_subj;
std::map<std::string, std::vector<char>> g_strbuf;   // 문자열 변수의 버퍼(지금 값과 이전 값)
std::map<std::string, int> g_kind;                   // 변수 종류
static const Document* g_doc = nullptr;           // 만드는 중인 도면
std::map<int, int> g_baseFlags;   // 위젯 id → 덧씌우기 전의 플래그(kObjFlags 비트)

// kObjFlags·kObjStates와 같은 순서
const lv_obj_flag_t kLvFlags[] = {
    LV_OBJ_FLAG_CLICKABLE, LV_OBJ_FLAG_CLICK_FOCUSABLE, LV_OBJ_FLAG_CHECKABLE, LV_OBJ_FLAG_SCROLLABLE, LV_OBJ_FLAG_SCROLL_ELASTIC,
    LV_OBJ_FLAG_SCROLL_MOMENTUM, LV_OBJ_FLAG_SCROLL_ONE, LV_OBJ_FLAG_SCROLL_CHAIN_HOR, LV_OBJ_FLAG_SCROLL_CHAIN_VER, LV_OBJ_FLAG_SCROLL_ON_FOCUS,
    LV_OBJ_FLAG_SCROLL_WITH_ARROW, LV_OBJ_FLAG_SNAPPABLE, LV_OBJ_FLAG_PRESS_LOCK, LV_OBJ_FLAG_EVENT_BUBBLE, LV_OBJ_FLAG_GESTURE_BUBBLE,
    LV_OBJ_FLAG_ADV_HITTEST, LV_OBJ_FLAG_IGNORE_LAYOUT, LV_OBJ_FLAG_FLOATING, LV_OBJ_FLAG_OVERFLOW_VISIBLE,
    LV_OBJ_FLAG_USER_1, LV_OBJ_FLAG_USER_2, LV_OBJ_FLAG_USER_3, LV_OBJ_FLAG_USER_4};
const lv_state_t kLvStates[] = {LV_STATE_CHECKED, LV_STATE_DISABLED, LV_STATE_FOCUSED, LV_STATE_FOCUS_KEY, LV_STATE_EDITED, LV_STATE_HOVERED,
                                LV_STATE_PRESSED, LV_STATE_SCROLLED, LV_STATE_USER_1, LV_STATE_USER_2, LV_STATE_USER_3, LV_STATE_USER_4};
static_assert(sizeof kLvFlags / sizeof kLvFlags[0] == 23, "kObjFlags");
static_assert(sizeof kLvStates / sizeof kLvStates[0] == 12, "kObjStates");

// ───────────────────────── 스타일 ─────────────────────────
lv_part_t lvPart(int part) {
    static const lv_part_t parts[PT_COUNT] = {LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB, LV_PART_SELECTED, LV_PART_ITEMS, LV_PART_SCROLLBAR, LV_PART_CURSOR};
    return parts[std::clamp(part, 0, PT_COUNT - 1)];
}

// SP_FIRST_LV부터 차례로(속성 하나에 LVGL 속성 하나)
const lv_style_prop_t kLvProps[] = {
    LV_STYLE_PAD_TOP, LV_STYLE_PAD_BOTTOM, LV_STYLE_PAD_LEFT, LV_STYLE_PAD_RIGHT, LV_STYLE_PAD_ROW, LV_STYLE_PAD_COLUMN,
    LV_STYLE_MARGIN_TOP, LV_STYLE_MARGIN_BOTTOM, LV_STYLE_MARGIN_LEFT, LV_STYLE_MARGIN_RIGHT,
    LV_STYLE_BG_MAIN_STOP, LV_STYLE_BG_GRAD_STOP, LV_STYLE_BG_MAIN_OPA, LV_STYLE_BG_GRAD_OPA,
    LV_STYLE_BG_IMAGE_SRC, LV_STYLE_BG_IMAGE_OPA, LV_STYLE_BG_IMAGE_RECOLOR, LV_STYLE_BG_IMAGE_RECOLOR_OPA, LV_STYLE_BG_IMAGE_TILED,
    LV_STYLE_BORDER_OPA, LV_STYLE_BORDER_SIDE, LV_STYLE_BORDER_POST,
    LV_STYLE_OUTLINE_WIDTH, LV_STYLE_OUTLINE_COLOR, LV_STYLE_OUTLINE_OPA, LV_STYLE_OUTLINE_PAD,
    LV_STYLE_SHADOW_OFFSET_X, LV_STYLE_SHADOW_OFFSET_Y, LV_STYLE_SHADOW_SPREAD, LV_STYLE_SHADOW_COLOR, LV_STYLE_SHADOW_OPA,
    LV_STYLE_LINE_WIDTH, LV_STYLE_LINE_DASH_WIDTH, LV_STYLE_LINE_DASH_GAP, LV_STYLE_LINE_ROUNDED, LV_STYLE_LINE_COLOR, LV_STYLE_LINE_OPA,
    LV_STYLE_ARC_ROUNDED, LV_STYLE_ARC_OPA,
    LV_STYLE_TRANSFORM_WIDTH, LV_STYLE_TRANSFORM_HEIGHT, LV_STYLE_TRANSLATE_X, LV_STYLE_TRANSLATE_Y, LV_STYLE_TRANSFORM_SCALE_X, LV_STYLE_TRANSFORM_SCALE_Y,
    LV_STYLE_TRANSFORM_ROTATION, LV_STYLE_TRANSFORM_PIVOT_X, LV_STYLE_TRANSFORM_PIVOT_Y, LV_STYLE_TRANSFORM_SKEW_X, LV_STYLE_TRANSFORM_SKEW_Y,
    LV_STYLE_CLIP_CORNER, LV_STYLE_OPA_LAYERED, LV_STYLE_COLOR_FILTER_OPA, LV_STYLE_BLEND_MODE, LV_STYLE_BASE_DIR, LV_STYLE_ANIM_DURATION, LV_STYLE_TRANSITION};
static_assert(sizeof kLvProps / sizeof kLvProps[0] == SP_COUNT - SP_FIRST_LV, "kLvProps");

lv_style_prop_t lvStyleProp(int p) { return p >= SP_FIRST_LV && p < SP_COUNT ? kLvProps[p - SP_FIRST_LV] : LV_STYLE_PROP_INV; }

lv_style_value_t lvNum(int32_t v) { lv_style_value_t x{}; x.num = v; return x; }
lv_style_value_t lvCol(int rgb) { lv_style_value_t x{}; x.color = lv_color_hex((uint32_t)rgb & 0xFFFFFF); return x; }
lv_style_value_t lvPtr(const void* p) { lv_style_value_t x{}; x.ptr = p; return x; }

// 값 하나 → LVGL 속성(들). 글꼴은 위젯마다 물려받으므로 여기서 다루지 않는다
void lvPropsOf(int p, const StyleSet::Item& it, const std::function<void(lv_style_prop_t, lv_style_value_t)>& out) {
    const int v = it.v;
    switch (p) {
    case SP_BG_COLOR: out(LV_STYLE_BG_COLOR, lvCol(v)); break;
    case SP_BG_OPA: out(LV_STYLE_BG_OPA, lvNum(v)); break;
    case SP_BORDER_COLOR: out(LV_STYLE_BORDER_COLOR, lvCol(v)); break;
    case SP_BORDER_WIDTH: out(LV_STYLE_BORDER_WIDTH, lvNum(v)); break;
    case SP_RADIUS: out(LV_STYLE_RADIUS, lvNum(v)); break;
    case SP_TEXT_COLOR: out(LV_STYLE_TEXT_COLOR, lvCol(v)); break;
    case SP_PAD: for (lv_style_prop_t q : {LV_STYLE_PAD_TOP, LV_STYLE_PAD_BOTTOM, LV_STYLE_PAD_LEFT, LV_STYLE_PAD_RIGHT}) out(q, lvNum(v)); break;
    case SP_SHADOW: out(LV_STYLE_SHADOW_WIDTH, lvNum(v)); break;
    case SP_ARC_COLOR: out(LV_STYLE_ARC_COLOR, lvCol(v)); break;
    case SP_ARC_WIDTH: out(LV_STYLE_ARC_WIDTH, lvNum(v)); break;
    case SP_OPA: out(LV_STYLE_OPA, lvNum(v)); break;
    case SP_TEXT_OPA: out(LV_STYLE_TEXT_OPA, lvNum(v)); break;
    case SP_LETTER: out(LV_STYLE_TEXT_LETTER_SPACE, lvNum(v)); break;
    case SP_LINE: out(LV_STYLE_TEXT_LINE_SPACE, lvNum(v)); break;
    case SP_TALIGN: out(LV_STYLE_TEXT_ALIGN, lvNum(v == 1 ? LV_TEXT_ALIGN_LEFT : v == 2 ? LV_TEXT_ALIGN_CENTER : v == 3 ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_AUTO)); break;
    case SP_DECOR: out(LV_STYLE_TEXT_DECOR, lvNum((v & 1 ? LV_TEXT_DECOR_UNDERLINE : 0) | (v & 2 ? LV_TEXT_DECOR_STRIKETHROUGH : 0))); break;
    case SP_IMG_OPA: out(LV_STYLE_IMAGE_OPA, lvNum(v)); break;
    case SP_IMG_TINT: out(LV_STYLE_IMAGE_RECOLOR, lvCol(v)); break;
    case SP_IMG_TINT_OPA: out(LV_STYLE_IMAGE_RECOLOR_OPA, lvNum(v)); break;
    case SP_GRAD_COLOR: out(LV_STYLE_BG_GRAD_COLOR, lvCol(v)); break;
    case SP_GRAD_DIR: out(LV_STYLE_BG_GRAD_DIR, lvNum(v == 1 ? LV_GRAD_DIR_VER : v == 2 ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_NONE)); break;
    case SP_TEXT_FONT: case SP_FACE: break;
    case SP_BG_IMAGE_SRC:
        if (const lv_image_dsc_t* src = g_doc && !it.s.empty() ? hostImage(*g_doc, bgImageProxy(it.s)) : nullptr) out(LV_STYLE_BG_IMAGE_SRC, lvPtr(src));
        break;
    case SP_COLOR_FILTER_OPA:   // 어둡게: LVGL의 lv_color_filter_shade
        out(LV_STYLE_COLOR_FILTER_DSC, lvPtr(&lv_color_filter_shade));
        out(LV_STYLE_COLOR_FILTER_OPA, lvNum(v));
        break;
    case SP_TRANSITION: out(LV_STYLE_TRANSITION, lvPtr(higenis_transition_dsc((uint32_t)std::max(0, v)))); break;
    default:
        if (p >= SP_FIRST_LV && p < SP_COUNT) out(kLvProps[p - SP_FIRST_LV], stylePropInfo(p).kind == SK_COLOR ? lvCol(v) : lvNum(v));
    }
}

// 공유 스타일: 파트·상태마다 lv_style_t. 앞선 화면이 지워질 때까지 한 번 더 남겨 둔다
struct HostStyle { std::vector<std::pair<lv_style_selector_t, lv_style_t*>> parts; };
std::map<std::string, HostStyle> g_styleCur;
std::vector<std::shared_ptr<lv_style_t>> g_styleObjs, g_styleObjsPrev;

void rotateHostStyles() {
    g_styleObjsPrev = std::move(g_styleObjs);
    g_styleObjs.clear();
    g_styleCur.clear();
}

HostStyle* hostStyle(const std::string& name) {
    auto it = g_styleCur.find(name);
    if (it != g_styleCur.end()) return &it->second;
    const SharedStyle* s = g_doc ? findStyle(*g_doc, name) : nullptr;
    if (!s) return nullptr;
    HostStyle& hs = g_styleCur[name];
    std::map<uint32_t, lv_style_t*> bySel;
    for (const auto& i : s->v.items) {
        const int part = StyleSet::partOf(i.key), st = StyleSet::stateOf(i.key);
        const lv_style_selector_t sel = (lv_style_selector_t)lvPart(part) | (lv_style_selector_t)lvState(st);
        lv_style_t*& ls = bySel[sel];
        if (!ls) {
            auto sp = std::shared_ptr<lv_style_t>(new lv_style_t, [](lv_style_t* x) { lv_style_reset(x); delete x; });
            lv_style_init(sp.get());
            g_styleObjs.push_back(sp);
            ls = sp.get();
            hs.parts.push_back({sel, ls});
        }
        lvPropsOf(StyleSet::propOf(i.key), i, [&](lv_style_prop_t q, lv_style_value_t v) { lv_style_set_prop(ls, q, v); });
    }
    return &hs;
}

// 물려받는 스타일부터 붙인다(나중에 붙인 것이 이긴다)
void addHostStyle(lv_obj_t* o, const std::string& name, int depth) {
    const SharedStyle* s = g_doc ? findStyle(*g_doc, name) : nullptr;
    if (!s || depth > 16) return;
    if (!s->parent.empty()) addHostStyle(o, s->parent, depth + 1);
    if (HostStyle* hs = hostStyle(name))
        for (auto& [sel, ls] : hs->parts) lv_obj_add_style(o, ls, sel);
}
void removeHostStyle(lv_obj_t* o, const std::string& name, int depth) {
    const SharedStyle* s = g_doc ? findStyle(*g_doc, name) : nullptr;
    if (!s || depth > 16) return;
    if (HostStyle* hs = hostStyle(name))
        for (auto& [sel, ls] : hs->parts) lv_obj_remove_style(o, ls, sel);
    if (!s->parent.empty()) removeHostStyle(o, s->parent, depth + 1);
}

// 위젯의 스타일 값을 LVGL 객체에(로컬 스타일). 공유 스타일에 연결했으면 그것을 붙이고 다른 값만
void applyStyles(const Screen& scr, const Widget& w, lv_obj_t* o, const StyleSet& set) {
    const bool linked = g_doc && !w.styleName.empty() && findStyle(*g_doc, w.styleName);
    const StyleSet shared = linked ? effectiveStyle(*g_doc, w.styleName) : StyleSet();
    if (linked) addHostStyle(o, w.styleName, 0);
    // 글꼴: 정한 파트·상태마다 물려받기까지 풀어서
    std::vector<std::pair<int, int>> fonts;
    for (const auto& i : set.items) {
        const int p = StyleSet::propOf(i.key);
        if (p != SP_TEXT_FONT && p != SP_FACE) continue;
        const std::pair<int, int> ps{StyleSet::partOf(i.key), StyleSet::stateOf(i.key)};
        if (std::find(fonts.begin(), fonts.end(), ps) == fonts.end()) fonts.push_back(ps);
    }
    for (auto [part, st] : fonts) {
        int size, face;
        resolveFont(scr, w, st, size, face, part);
        const lv_style_selector_t sel = (lv_style_selector_t)lvPart(part) | (lv_style_selector_t)lvState(st);
        lv_obj_set_style_text_font(o, fontFor(size, face), sel);
        // LVGL은 상태에 따른 글꼴 변화만으로는 글자 배치를 다시 하지 않는다.
        // 배치 속성인 translate_y를 0으로 함께 지정하면 모양은 그대로인 채 다시 배치한다 (내보낸 코드도 같다)
        if (st != ST_DEFAULT) lv_obj_set_style_translate_y(o, 0, sel);
    }
    for (const auto& i : set.items) {
        const int part = StyleSet::partOf(i.key), st = StyleSet::stateOf(i.key), p = StyleSet::propOf(i.key);
        if (part == PT_MAIN && (p == SP_ARC_COLOR || p == SP_ARC_WIDTH) && !styleApplies(p, w.type)) continue;
        const lv_style_selector_t sel = (lv_style_selector_t)lvPart(part) | (lv_style_selector_t)lvState(st);
        if (!(linked && sameItem(&i, shared.find(i.key))))
            lvPropsOf(p, i, [&](lv_style_prop_t q, lv_style_value_t v) { lv_obj_set_local_style_prop(o, q, v, sel); });
        // 바·슬라이더의 모서리, 아크의 두께는 값 부분(INDICATOR)에도 함께
        const lv_style_selector_t ind = (lv_style_selector_t)LV_PART_INDICATOR | (lv_style_selector_t)lvState(st);
        if (part == PT_MAIN && p == SP_RADIUS && radiusOnIndicator(w.type) && !set.has(st, SP_RADIUS, PT_INDICATOR)) lv_obj_set_style_radius(o, i.v, ind);
        if (part == PT_MAIN && p == SP_ARC_WIDTH && !set.has(st, SP_ARC_WIDTH, PT_INDICATOR)) lv_obj_set_style_arc_width(o, i.v, ind);
    }
}

int flagBits(lv_obj_t* o) {
    int b = 0;
    for (int i = 0; i < kObjFlagCount; i++) if (lv_obj_has_flag(o, kLvFlags[i])) b |= 1 << i;
    return b;
}
int stateBits(lv_obj_t* o) {
    int b = 0;
    for (int i = 0; i < kObjStateCount; i++) if (lv_obj_has_state(o, kLvStates[i])) b |= 1 << i;
    return b;
}

lv_obj_t* childParent(const Widget* parent, lv_obj_t* o) {
    return parent && parent->type == WType::Win ? higenis_win_content(o) : o;
}

namespace {
const Screen* g_scrModel = nullptr;                 // 만드는 중인 시트
std::vector<std::unique_ptr<std::string>> g_fmts;   // 라벨 틀(묶인 동안 살아 있어야 한다)
std::vector<std::shared_ptr<void>> g_keep;          // LVGL이 주소만 들고 있는 것(버튼 지도, 선의 점, 그림 목록, 캔버스 버퍼, 표시할 날짜)

template <class T>
T* keep(std::shared_ptr<T> p) {
    g_keep.push_back(p);
    return p.get();
}

// 새 위젯: 형식마다 다른 설정(내보낸 코드와 같은 순서로)
lv_obj_t* createMore(const Widget& w, lv_obj_t* par) {
    lv_obj_t* o = nullptr;
    switch (w.type) {
    case WType::AnimImg: {
        o = lv_animimg_create(par);
        auto frames = std::make_shared<std::vector<const void*>>();
        for (const std::string& n : imageNames(w))
            if (const lv_image_dsc_t* src = g_doc ? hostImage(*g_doc, imageProxy(w, n)) : nullptr) frames->push_back(src);
        keep(frames);
        if (!frames->empty()) {
            lv_animimg_set_src(o, frames->data(), frames->size());
            lv_animimg_set_duration(o, (uint32_t)std::max(50, w.x2.animMs));
            lv_animimg_set_repeat_count(o, w.checked ? LV_ANIM_REPEAT_INFINITE : 1);
            lv_image_set_src(o, (*frames)[0]);
            if (g_simOn) lv_animimg_start(o);   // 편집 화면에서는 첫 장에 멈춰 둔다
        }
        break;
    }
    case WType::ButtonMatrix: {
        o = lv_buttonmatrix_create(par);
        auto strs = std::make_shared<std::vector<std::string>>();
        std::vector<BmCell> cells;
        for (const auto& row : splitCells(w.text2)) {
            if (!strs->empty()) strs->push_back("\n");
            for (const std::string& c : row) {
                cells.push_back(bmCell(c));
                strs->push_back(cells.back().hidden ? " " : cells.back().text);   // 빈 글자는 지도의 끝이므로 숨은 칸은 띄어쓰기
            }
        }
        auto map = std::make_shared<std::vector<const char*>>();
        for (const std::string& t : *strs) map->push_back(t.c_str());
        map->push_back("");
        keep(strs);
        lv_buttonmatrix_set_map(o, keep(map)->data());
        if (w.checked) {
            lv_buttonmatrix_set_button_ctrl_all(o, LV_BUTTONMATRIX_CTRL_CHECKABLE);
            lv_buttonmatrix_set_one_checked(o, true);
        }
        for (size_t k = 0; k < cells.size(); k++) {   // 칸마다: 너비, 숨김, 누를 수 없음, 켜고 끄기
            const BmCell& c = cells[k];
            if (c.width > 1) lv_buttonmatrix_set_button_width(o, (uint32_t)k, (uint32_t)c.width);
            int ctrl = 0;
            if (c.hidden) ctrl |= LV_BUTTONMATRIX_CTRL_HIDDEN;
            if (c.disabled) ctrl |= LV_BUTTONMATRIX_CTRL_DISABLED;
            if (c.checkable) ctrl |= LV_BUTTONMATRIX_CTRL_CHECKABLE;
            if (c.checked) ctrl |= LV_BUTTONMATRIX_CTRL_CHECKED;
            if (ctrl) lv_buttonmatrix_set_button_ctrl(o, (uint32_t)k, (lv_buttonmatrix_ctrl_t)ctrl);
        }
        break;
    }
    case WType::Calendar: {
        o = lv_calendar_create(par);
        Ymd t;
        if (!parseDate(w.text, t)) t = {2026, 1, 1};
        higenis_calendar_setup(o, w.x2.calHeader, (uint32_t)t.y, (uint32_t)t.m, (uint32_t)t.d);
        const std::vector<Ymd> hs = parseDates(w.text2);
        if (!hs.empty()) {
            auto arr = std::make_shared<std::vector<lv_calendar_date_t>>();
            for (const Ymd& h : hs) arr->push_back({(uint16_t)h.y, (uint8_t)h.m, (uint8_t)h.d});
            lv_calendar_set_highlighted_dates(o, keep(arr)->data(), arr->size());
        }
        if (w.checked) higenis_calendar_korean(o);
        break;
    }
    case WType::Canvas: {
        o = lv_canvas_create(par);
        const int W = std::clamp(w.w, 1, 2048), H = std::clamp(w.h, 1, 2048);
        lv_draw_buf_t* b = lv_draw_buf_create((uint32_t)W, (uint32_t)H, g_depth == 16 ? LV_COLOR_FORMAT_RGB565 : LV_COLOR_FORMAT_ARGB8888, 0);
        if (b) {
            keep(std::shared_ptr<lv_draw_buf_t>(b, [](lv_draw_buf_t* p) { lv_draw_buf_destroy(p); }));
            lv_canvas_set_draw_buf(o, b);
            lv_canvas_fill_bg(o, lv_color_hex((uint32_t)w.color), LV_OPA_COVER);
        }
        break;
    }
    case WType::ImageButton: {
        o = lv_imagebutton_create(par);
        const lv_image_dsc_t* rel = g_doc && !w.text.empty() ? hostImage(*g_doc, imageProxy(w, w.text)) : nullptr;
        const lv_image_dsc_t* pr = g_doc && !w.text2.empty() ? hostImage(*g_doc, imageProxy(w, w.text2)) : nullptr;
        if (rel) lv_imagebutton_set_src(o, LV_IMAGEBUTTON_STATE_RELEASED, nullptr, rel, nullptr);
        if (rel || pr) lv_imagebutton_set_src(o, LV_IMAGEBUTTON_STATE_PRESSED, nullptr, pr ? pr : rel, nullptr);
        static const lv_imagebutton_state_t more[] = {LV_IMAGEBUTTON_STATE_CHECKED_RELEASED, LV_IMAGEBUTTON_STATE_CHECKED_PRESSED, LV_IMAGEBUTTON_STATE_DISABLED};
        for (int k = 0; k < 3; k++) {   // 켜짐, 켜짐 눌림, 비활성(text3 줄마다)
            const std::string n = lineAt(w.text3, k);
            if (const lv_image_dsc_t* src = g_doc && !n.empty() ? hostImage(*g_doc, imageProxy(w, n)) : nullptr) lv_imagebutton_set_src(o, more[k], nullptr, src, nullptr);
        }
        if (w.checked) lv_obj_add_flag(o, LV_OBJ_FLAG_CHECKABLE);
        break;
    }
    case WType::Line: {
        o = lv_line_create(par);
        auto pts = std::make_shared<std::vector<lv_point_precise_t>>();
        for (const LinePt& p : linePoints(w.text2)) pts->push_back({(lv_value_precise_t)p.x, (lv_value_precise_t)p.y});
        lv_line_set_points(o, keep(pts)->data(), (uint32_t)pts->size());
        lv_obj_set_style_line_width(o, std::max(1, w.value), 0);
        lv_obj_set_style_line_color(o, lv_color_hex((uint32_t)w.color), 0);
        lv_obj_set_style_line_rounded(o, w.checked, 0);
        break;
    }
    case WType::List:
        o = higenis_list_create(par);
        for (const std::string& l : splitLines(w.text2)) {
            if (l.rfind("# ", 0) == 0) { higenis_list_add_text(o, l.c_str() + 2); continue; }
            const std::vector<uint32_t> cps = fontgen::decode(l);
            if (!cps.empty() && symbolOf(cps[0])) {   // 맨 앞 기호는 아이콘
                const std::string icon = fontgen::encode(cps[0]);
                std::string rest = l.substr(icon.size());
                if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
                higenis_list_add_button(o, icon.c_str(), rest.c_str());
            } else higenis_list_add_button(o, nullptr, l.c_str());
        }
        break;
    case WType::Menu: o = higenis_menu_create(par, w.text.c_str(), std::max(16, w.x2.tabSize), w.checked); break;
    case WType::MenuPage: {   // 메뉴 안에만 놓인다(canHold)
        const Widget* pw = g_scrModel ? findWidget(*g_scrModel, w.parent) : nullptr;
        o = pw && pw->type == WType::Menu ? higenis_menu_add_page(par, w.text.c_str()) : lv_obj_create(par);
        break;
    }
    case WType::Msgbox: {
        o = lv_msgbox_create(par);
        if (!w.text.empty()) lv_msgbox_add_title(o, w.text.c_str());
        if (!w.text2.empty()) lv_msgbox_add_text(o, w.text2.c_str());
        for (const std::string& b : splitLines(w.text3)) if (!b.empty()) lv_msgbox_add_footer_button(o, b.c_str());
        higenis_msgbox_setup(o, w.checked, w.x2.btnClose != 0);
        break;
    }
    case WType::Span: {
        o = lv_spangroup_create(par);
        for (const SpanPart& p : spanParts(w)) {
            lv_style_t* st = higenis_span_add(o, p.text.c_str());
            if (p.color >= 0) lv_style_set_text_color(st, lv_color_hex((uint32_t)p.color));
            if (p.size > 0) {   // 크기만 조각마다, 글꼴 모양은 위젯을 따른다
                int size = 14, face = 0;
                if (g_scrModel) resolveFont(*g_scrModel, w, ST_DEFAULT, size, face);
                lv_style_set_text_font(st, fontFor(p.size, face));
            }
            if (p.decor) lv_style_set_text_decor(st, (lv_text_decor_t)((p.decor & 1 ? LV_TEXT_DECOR_UNDERLINE : 0) | (p.decor & 2 ? LV_TEXT_DECOR_STRIKETHROUGH : 0)));
        }
        if (w.x2.spanOverflow) lv_spangroup_set_overflow(o, LV_SPAN_OVERFLOW_ELLIPSIS);
        if (w.x2.spanLines) lv_spangroup_set_max_lines(o, w.x2.spanLines);
        if (w.x2.spanIndent) lv_spangroup_set_indent(o, w.x2.spanIndent);
        higenis_span_done(o);
        break;
    }
    case WType::Spinbox: {
        o = lv_spinbox_create(par);
        const int digits = std::clamp(w.x2.digits, 1, 10), dec = std::clamp(w.x2.decimals, 0, digits - 1);
        lv_spinbox_set_digit_format(o, (uint32_t)digits, (uint32_t)(dec ? digits - dec : 0));
        lv_spinbox_set_range(o, w.minv, w.maxv);
        lv_spinbox_set_value(o, w.value);
        lv_spinbox_set_rollover(o, w.checked);
        if (w.x2.step > 1) lv_spinbox_set_step(o, (uint32_t)w.x2.step);
        break;
    }
    case WType::Table: {
        o = lv_table_create(par);
        const auto rows = splitCells(w.text2);
        size_t cols = 1;
        for (const auto& r : rows) cols = std::max(cols, r.size());
        lv_table_set_column_count(o, (uint32_t)cols);
        lv_table_set_row_count(o, (uint32_t)std::max<size_t>(1, rows.size()));
        const std::vector<int> widths = tableWidths(w, (int)cols);
        for (size_t c = 0; c < cols; c++) lv_table_set_column_width(o, (uint32_t)c, widths[c]);
        for (size_t r = 0; r < rows.size(); r++)
            for (size_t c = 0; c < rows[r].size(); c++) {
                if (rows[r][c] == "<" && c > 0) { lv_table_set_cell_ctrl(o, (uint32_t)r, (uint32_t)c - 1, LV_TABLE_CELL_CTRL_MERGE_RIGHT); continue; }   // 왼쪽 칸과 합치기
                lv_table_set_cell_value(o, (uint32_t)r, (uint32_t)c, rows[r][c].c_str());
            }
        break;
    }
    case WType::Tileview: o = lv_tileview_create(par); break;
    case WType::Tile: {   // 타일 뷰 안에만 놓인다(canHold). 가로(세로)로 한 줄, 이웃 타일 쪽으로만 넘긴다
        const Widget* pw = g_scrModel ? findWidget(*g_scrModel, w.parent) : nullptr;
        if (pw && pw->type == WType::Tileview && lv_obj_check_type(par, &lv_tileview_class)) {
            const TilePos t = tilePos(*g_scrModel, *pw, w.id);
            o = lv_tileview_add_tile(par, (uint8_t)t.col, (uint8_t)t.row, (lv_dir_t)t.dir);
        } else o = lv_obj_create(par);
        break;
    }
    case WType::Win: o = higenis_win_create(par, w.text.c_str(), std::max(16, w.x2.tabSize), w.checked); break;
    default: o = lv_obj_create(par); break;
    }
    return o;
}

const lv_align_t kAlign[9] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_MID, LV_ALIGN_TOP_RIGHT,
                              LV_ALIGN_LEFT_MID, LV_ALIGN_CENTER, LV_ALIGN_RIGHT_MID,
                              LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_MID, LV_ALIGN_BOTTOM_RIGHT};

// 스케일: 270° 눈금 21개(주 눈금 5마다, 라벨), 바늘
static void buildScale(lv_obj_t* o, const Widget& w) {
    static const lv_scale_mode_t modes[] = {LV_SCALE_MODE_ROUND_INNER, LV_SCALE_MODE_ROUND_OUTER, LV_SCALE_MODE_HORIZONTAL_BOTTOM,
                                            LV_SCALE_MODE_HORIZONTAL_TOP, LV_SCALE_MODE_VERTICAL_LEFT, LV_SCALE_MODE_VERTICAL_RIGHT};
    const bool round = w.x2.sclMode < 2;
    lv_scale_set_mode(o, modes[std::clamp(w.x2.sclMode, 0, 5)]);
    lv_scale_set_range(o, w.minv, w.maxv);
    lv_scale_set_total_tick_count(o, (uint32_t)std::max(2, w.x2.ticks));
    lv_scale_set_major_tick_every(o, (uint32_t)std::max(1, w.x2.major));
    lv_scale_set_label_show(o, w.x2.sclLabels != 0);
    if (round) {
        lv_scale_set_angle_range(o, (uint32_t)w.x2.sclAngle);
        lv_scale_set_rotation(o, w.x2.sclRot);
    }
    const std::vector<std::string> labels = splitLines(w.text2);
    if (!labels.empty()) {   // 굵은 눈금마다 이 글자를 차례로
        auto strs = std::make_shared<std::vector<std::string>>(labels);
        auto ptrs = std::make_shared<std::vector<const char*>>();
        for (const std::string& t : *strs) ptrs->push_back(t.c_str());
        ptrs->push_back(nullptr);
        keep(strs);
        lv_scale_set_text_src(o, keep(ptrs)->data());
    }
    for (const ScaleSection& sec : scaleSections(w.text3)) higenis_scale_section(o, sec.minv, sec.maxv, (uint32_t)sec.color);
    if (w.checked && round) {
        const int val = std::clamp(w.value, std::min(w.minv, w.maxv), std::max(w.minv, w.maxv));
        const lv_image_dsc_t* nd = g_doc && !w.text.empty() ? hostImage(*g_doc, imageProxy(w, w.text)) : nullptr;
        if (nd) {   // 이미지 바늘: 오른쪽을 향한 그림. 회전축이 스케일 가운데에 오게 놓는다
            int L, T, p0;
            needleSize(w, L, T, p0);
            lv_obj_t* needle = lv_image_create(o);
            lv_image_set_src(needle, nd);
            lv_obj_align(needle, LV_ALIGN_CENTER, L / 2 - p0, 0);
            lv_image_set_pivot(needle, p0, T / 2);
            lv_scale_set_image_needle_value(o, needle, val);
        } else {
            lv_obj_t* needle = lv_line_create(o);
            lv_obj_set_style_line_width(needle, 4, 0);
            lv_obj_set_style_line_color(needle, lv_color_hex((uint32_t)w.color), 0);
            lv_obj_set_style_line_rounded(needle, true, 0);
            lv_scale_set_line_needle_value(o, needle, std::max(8, std::min(w.w, w.h) / 2 - 18), val);
        }
    }
}

lv_obj_t* createObj(const Widget& w, lv_obj_t* par) {
    lv_obj_t* o = nullptr;
    switch (w.type) {
    case WType::Container: o = lv_obj_create(par); break;
    case WType::Label: {
        o = lv_label_create(par);
        lv_label_set_text(o, w.text.c_str());
        static const lv_label_long_mode_t modes[] = {LV_LABEL_LONG_MODE_WRAP, LV_LABEL_LONG_MODE_DOTS, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, LV_LABEL_LONG_MODE_CLIP, LV_LABEL_LONG_MODE_SCROLL};
        // 흐르는 글자는 편집 중에는 멈춰 두고 시운전에서만 흐른다
        const int lm = labelScrolls(w) && !g_simOn ? 3 : w.x2.longMode;
        if (lm) lv_label_set_long_mode(o, modes[std::clamp(lm, 0, 4)]);
        if (w.x2.recolor) lv_label_set_recolor(o, true);
        if (w.x2.fx && !labelScrolls(w)) higenis_fx(o, w.x2.fx, w.x2.fxSize, w.x2.fxDx, w.x2.fxDy, (uint32_t)w.x2.fxColor, w.x2.fxOpa);
        break;
    }
    case WType::Button: {
        o = lv_button_create(par);
        lv_obj_t* l = lv_label_create(o);
        lv_label_set_text(l, w.text.c_str());
        lv_obj_center(l);
        break;
    }
    case WType::Switch: o = lv_switch_create(par); if (w.checked) lv_obj_add_state(o, LV_STATE_CHECKED); break;
    case WType::Checkbox:
        o = lv_checkbox_create(par);
        lv_checkbox_set_text(o, w.text.c_str());
        if (w.checked) lv_obj_add_state(o, LV_STATE_CHECKED);
        break;
    case WType::Slider: {
        o = lv_slider_create(par);
        static const lv_slider_mode_t sm[] = {LV_SLIDER_MODE_NORMAL, LV_SLIDER_MODE_SYMMETRICAL, LV_SLIDER_MODE_RANGE};
        if (w.x2.barMode) lv_slider_set_mode(o, sm[std::clamp(w.x2.barMode, 0, 2)]);
        lv_slider_set_range(o, w.minv, w.maxv);
        lv_slider_set_value(o, w.value, LV_ANIM_OFF);
        if (w.x2.barMode == 2) lv_slider_set_start_value(o, w.x2.startValue, LV_ANIM_OFF);
        break;
    }
    case WType::Bar: {
        o = lv_bar_create(par);
        static const lv_bar_mode_t bm[] = {LV_BAR_MODE_NORMAL, LV_BAR_MODE_SYMMETRICAL, LV_BAR_MODE_RANGE};
        if (w.x2.barMode) lv_bar_set_mode(o, bm[std::clamp(w.x2.barMode, 0, 2)]);
        lv_bar_set_range(o, w.minv, w.maxv);
        lv_bar_set_value(o, w.value, LV_ANIM_OFF);
        if (w.x2.barMode == 2) lv_bar_set_start_value(o, w.x2.startValue, LV_ANIM_OFF);
        break;
    }
    case WType::Arc:
        o = lv_arc_create(par);
        if (w.x2.arcMode) lv_arc_set_mode(o, w.x2.arcMode == 1 ? LV_ARC_MODE_SYMMETRICAL : LV_ARC_MODE_REVERSE);
        lv_arc_set_bg_angles(o, (lv_value_precise_t)w.x2.arcBgStart, (lv_value_precise_t)w.x2.arcBgEnd);
        if (w.x2.arcRot) lv_arc_set_rotation(o, w.x2.arcRot);
        lv_arc_set_range(o, w.minv, w.maxv);
        lv_arc_set_value(o, w.value);
        if (w.checked) {   // 게이지: 손잡이 없이 보기만
            lv_obj_remove_style(o, nullptr, LV_PART_KNOB);
            lv_obj_set_clickable(o, false);
        }
        break;
    case WType::Dropdown: {
        o = lv_dropdown_create(par);
        lv_dropdown_set_options(o, w.text2.c_str());
        if (w.value > 0) lv_dropdown_set_selected(o, (uint32_t)w.value);
        static const lv_dir_t dirs[] = {LV_DIR_BOTTOM, LV_DIR_TOP, LV_DIR_LEFT, LV_DIR_RIGHT};
        static const char* syms[] = {LV_SYMBOL_DOWN, LV_SYMBOL_UP, LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT};
        if (w.x2.ddDir) {   // 화살표도 펼치는 쪽으로
            lv_dropdown_set_dir(o, dirs[std::clamp(w.x2.ddDir, 0, 3)]);
            lv_dropdown_set_symbol(o, syms[std::clamp(w.x2.ddDir, 0, 3)]);
        }
        break;
    }
    case WType::Roller:
        o = lv_roller_create(par);
        lv_roller_set_options(o, w.text2.c_str(), w.x2.rollInf ? LV_ROLLER_MODE_INFINITE : LV_ROLLER_MODE_NORMAL);
        lv_roller_set_selected(o, (uint32_t)std::max(0, w.value), LV_ANIM_OFF);
        break;
    case WType::Textarea:
        o = lv_textarea_create(par);
        lv_textarea_set_one_line(o, w.checked);
        if (w.x2.pwd) lv_textarea_set_password_mode(o, true);
        if (w.x2.maxLen) lv_textarea_set_max_length(o, (uint32_t)w.x2.maxLen);
        if (!w.text3.empty()) {   // 받을 글자: LVGL은 주소만 들고 있다
            auto acc = std::make_shared<std::string>(w.text3);
            lv_textarea_set_accepted_chars(o, keep(acc)->c_str());
        }
        lv_textarea_set_placeholder_text(o, w.text2.c_str());
        lv_textarea_set_text(o, w.text.c_str());
        break;
    case WType::Led:
        o = lv_led_create(par);
        lv_led_set_color(o, lv_color_hex((uint32_t)w.color));
        if (w.checked) lv_led_on(o); else lv_led_off(o);
        break;
    case WType::Spinner: o = lv_spinner_create(par); break;
    case WType::Image:
        o = lv_image_create(par);
        if (const lv_image_dsc_t* src = g_doc ? hostImage(*g_doc, w) : nullptr) lv_image_set_src(o, src);
        if (w.x2.pivotX != 50 || w.x2.pivotY != 50) lv_image_set_pivot(o, w.w * w.x2.pivotX / 100, w.h * w.x2.pivotY / 100);
        if (w.x2.imgRot) lv_image_set_rotation(o, w.x2.imgRot * 10);
        if (w.x2.imgScale != 100) lv_image_set_scale(o, (uint32_t)(256 * w.x2.imgScale / 100));
        break;
    case WType::Modal: o = lv_obj_create(par); break;
    case WType::Tabview: {
        o = lv_tabview_create(par);
        static const lv_dir_t pos[] = {LV_DIR_TOP, LV_DIR_BOTTOM, LV_DIR_LEFT, LV_DIR_RIGHT};
        if (w.x2.tabPos >= 4) lv_obj_add_flag(lv_tabview_get_tab_bar(o), LV_OBJ_FLAG_HIDDEN);   // 탭 바 없이 밀어서 넘기기
        else {
            lv_tabview_set_tab_bar_position(o, pos[std::clamp(w.x2.tabPos, 0, 3)]);
            lv_tabview_set_tab_bar_size(o, w.x2.tabSize);
        }
        break;
    }
    case WType::Keyboard:
        o = lv_keyboard_create(par);
        {
            static const lv_keyboard_mode_t km[] = {LV_KEYBOARD_MODE_TEXT_LOWER, LV_KEYBOARD_MODE_NUMBER, LV_KEYBOARD_MODE_TEXT_UPPER, LV_KEYBOARD_MODE_SPECIAL};
            lv_keyboard_set_mode(o, km[std::clamp(w.value, 0, 3)]);
        }
        lv_keyboard_set_textarea(o, nullptr);   // 만들 때 화면의 첫 텍스트 영역에 붙지 않게. 연결은 다 만든 뒤에
        break;
    case WType::Qrcode: {
        o = lv_qrcode_create(par);
        lv_qrcode_set_size(o, std::max(8, std::min(w.w, w.h)));
        lv_qrcode_set_dark_color(o, lv_color_hex((uint32_t)w.color));
        lv_qrcode_set_light_color(o, lv_color_white());
        const std::string& t = w.text.empty() ? std::string(" ") : w.text;
        lv_qrcode_update(o, t.data(), (uint32_t)t.size());
        break;
    }
    case WType::Scale:
        o = lv_scale_create(par);
        buildScale(o, w);
        break;
    case WType::Chart: {
        o = lv_chart_create(par);
        lv_chart_set_type(o, w.value == 1 ? LV_CHART_TYPE_BAR : LV_CHART_TYPE_LINE);
        const std::vector<std::vector<int>> series = chartSeries(w);
        size_t n = 1;
        for (const auto& v : series) n = std::max(n, v.size());
        lv_chart_set_point_count(o, (uint32_t)n);
        lv_chart_set_axis_range(o, LV_CHART_AXIS_PRIMARY_Y, w.minv, w.maxv);
        if (w.x2.divH != 3 || w.x2.divV != 5) lv_chart_set_div_line_count(o, (uint32_t)w.x2.divH, (uint32_t)w.x2.divV);
        for (size_t i = 0; i < series.size(); i++) {
            lv_chart_series_t* ser = lv_chart_add_series(o, lv_color_hex((uint32_t)chartColor(w, (int)i)), LV_CHART_AXIS_PRIMARY_Y);
            for (int v : series[i]) lv_chart_set_next_value(o, ser, v);
        }
        break;
    }
    case WType::TabPage:   // 탭 뷰 안에만 놓인다(canHold). 아니면 빈 상자로
        o = lv_obj_check_type(par, &lv_tabview_class) ? lv_tabview_add_tab(par, w.text.c_str()) : lv_obj_create(par);
        break;
    default: o = createMore(w, par); break;
    }
    return o;
}

// 키보드: 텍스트 영역을 누르면 그 텍스트 영역에 붙는다(auto면 보였다가 끝나면 숨는다)
static void kbLinkCb(lv_event_t* e) {
    lv_obj_t* kb = (lv_obj_t*)lv_event_get_user_data(e);
    if (lv_event_get_code(e) == LV_EVENT_FOCUSED) lv_keyboard_set_textarea(kb, (lv_obj_t*)lv_event_get_target(e));
}
static void kbAutoCb(lv_event_t* e) {
    lv_obj_t* kb = (lv_obj_t*)lv_event_get_user_data(e);
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_FOCUSED) {
        lv_keyboard_set_textarea(kb, (lv_obj_t*)lv_event_get_target(e));
        lv_obj_remove_flag(kb, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(kb);
    } else if (code == LV_EVENT_DEFOCUSED || code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
    }
}

// 모달: 어두운 막 자체를 누르면 닫는다(안의 판을 누른 것은 판에서 끝난다)
void modalOutsideCb(lv_event_t* e) {
    lv_obj_t* t = (lv_obj_t*)lv_event_get_target(e);
    if (t == lv_event_get_current_target(e)) lv_obj_add_flag(t, LV_OBJ_FLAG_HIDDEN);
}

void applyCommon(const Screen& scr, const Widget& w, lv_obj_t* o) {
    if (w.type == WType::Modal) {   // 화면 전체를 덮는다
        lv_obj_set_size(o, LV_PCT(100), LV_PCT(100));
        lv_obj_set_pos(o, 0, 0);
    } else if (!isPage(w.type)) {   // 페이지는 담는 위젯이 크기와 자리를 정한다
        if (w.autoSize) lv_obj_set_size(o, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        else lv_obj_set_size(o, w.x2.uw ? lv_pct(w.x2.pcw) : w.w, w.x2.uh ? lv_pct(w.x2.pch) : w.h);
        lv_obj_align(o, kAlign[w.align], w.x2.ux ? lv_pct(w.x2.pcx) : w.x, w.x2.uy ? lv_pct(w.x2.pcy) : w.y);   // 배치 안에서는 LVGL이 자리를 정한다
    }
    if (w.x2.minW) lv_obj_set_style_min_width(o, w.x2.minW, 0);
    if (w.x2.maxW) lv_obj_set_style_max_width(o, w.x2.maxW, 0);
    if (w.x2.minH) lv_obj_set_style_min_height(o, w.x2.minH, 0);
    if (w.x2.maxH) lv_obj_set_style_max_height(o, w.x2.maxH, 0);
    if (isFlexBox(w)) {
        static const lv_flex_flow_t flow[2][5] = {{LV_FLEX_FLOW_ROW, LV_FLEX_FLOW_ROW, LV_FLEX_FLOW_COLUMN, LV_FLEX_FLOW_ROW_WRAP, LV_FLEX_FLOW_COLUMN_WRAP},
                                                  {LV_FLEX_FLOW_ROW_REVERSE, LV_FLEX_FLOW_ROW_REVERSE, LV_FLEX_FLOW_COLUMN_REVERSE, LV_FLEX_FLOW_ROW_WRAP_REVERSE, LV_FLEX_FLOW_COLUMN_WRAP_REVERSE}};
        static const lv_flex_align_t mainA[] = {LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_SPACE_AROUND};
        static const lv_flex_align_t crossA[] = {LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END};
        lv_obj_set_flex_flow(o, flow[w.x2.flexRev ? 1 : 0][std::clamp(w.x2.flex, 0, 4)]);
        const lv_flex_align_t cr = crossA[std::clamp(w.x2.flexCross, 0, 2)];
        lv_obj_set_flex_align(o, mainA[std::clamp(w.x2.flexMain, 0, 5)], cr, w.x2.flexTrack ? mainA[std::clamp(w.x2.flexTrack - 1, 0, 5)] : cr);
        lv_obj_set_style_pad_row(o, w.x2.flexGap, 0);
        lv_obj_set_style_pad_column(o, w.x2.flexGap, 0);
    } else if (isGridBox(w)) {   // 트랙 설명은 LVGL이 주소만 들고 있으므로 남겨 둔다
        auto dsc = [](const std::string& t) {
            auto v = std::make_shared<std::vector<int32_t>>();
            for (const GridTrack& k : parseTracks(t)) v->push_back(k.kind == 0 ? k.v : k.kind == 1 ? LV_GRID_FR(k.v) : LV_GRID_CONTENT);
            v->push_back(LV_GRID_TEMPLATE_LAST);
            return keep(v);
        };
        static const lv_grid_align_t al[] = {LV_GRID_ALIGN_START, LV_GRID_ALIGN_CENTER, LV_GRID_ALIGN_END, LV_GRID_ALIGN_SPACE_EVENLY, LV_GRID_ALIGN_SPACE_AROUND, LV_GRID_ALIGN_SPACE_BETWEEN};
        lv_obj_set_grid_dsc_array(o, dsc(w.text2)->data(), dsc(w.text3)->data());
        lv_obj_set_grid_align(o, al[std::clamp(w.x2.gridColAlign, 0, 5)], al[std::clamp(w.x2.gridRowAlign, 0, 5)]);
        lv_obj_set_style_pad_row(o, w.x2.flexGap, 0);
        lv_obj_set_style_pad_column(o, w.x2.flexGap, 0);
    }
    if (const Widget* fp = flexParentOf(scr, w)) {
        if (isFlexBox(*fp)) {
            if (w.x2.grow) lv_obj_set_flex_grow(o, (uint8_t)w.x2.grow);
            if (w.x2.newTrack) lv_obj_add_flag(o, LV_OBJ_FLAG_FLEX_IN_NEW_TRACK);
        } else {   // Grid 셀: 트랙 수 안으로
            static const lv_grid_align_t cal[] = {LV_GRID_ALIGN_START, LV_GRID_ALIGN_CENTER, LV_GRID_ALIGN_END, LV_GRID_ALIGN_STRETCH};
            const int nc = (int)parseTracks(fp->text2).size(), nr = (int)parseTracks(fp->text3).size();
            const int col = std::clamp(w.x2.cellCol, 0, nc - 1), row = std::clamp(w.x2.cellRow, 0, nr - 1);
            lv_obj_set_grid_cell(o, cal[std::clamp(w.x2.cellX, 0, 3)], col, std::clamp(w.x2.cellColSpan, 1, nc - col),
                                 cal[std::clamp(w.x2.cellY, 0, 3)], row, std::clamp(w.x2.cellRowSpan, 1, nr - row));
        }
    }
    if (w.hidden) lv_obj_set_hidden(o, true);
    if (wantsClick(w)) lv_obj_set_clickable(o, true);
    if (w.type == WType::Image) lv_obj_set_style_border_post(o, true, 0);   // 액자: 테두리를 그림 위에
    // 플래그: LVGL 기본 위에 켬·끔을 덧씌운다. 덧씌우기 전을 기억해 속성 패널이 기본값을 보인다
    g_baseFlags[w.id] = flagBits(o);
    for (int i = 0; i < kObjFlagCount; i++) {
        if (w.x2.flagsOn & (1 << i)) lv_obj_add_flag(o, kLvFlags[i]);
        else if (w.x2.flagsOff & (1 << i)) lv_obj_remove_flag(o, kLvFlags[i]);
    }
    for (int i = 0; i < kObjStateCount; i++)
        if ((w.x2.states & (1 << i)) && !(i == OS_CHECKED && checkedIsField(w.type))) lv_obj_add_state(o, kLvStates[i]);
    if (w.x2.sbMode) lv_obj_set_scrollbar_mode(o, (lv_scrollbar_mode_t)(w.x2.sbMode - 1));
    if (w.x2.scrDir) {
        static const lv_dir_t dirs[] = {LV_DIR_NONE, LV_DIR_LEFT, LV_DIR_RIGHT, LV_DIR_TOP, LV_DIR_BOTTOM, LV_DIR_HOR, LV_DIR_VER, LV_DIR_ALL};
        lv_obj_set_scroll_dir(o, dirs[std::clamp(w.x2.scrDir - 1, 0, 7)]);
    }
    if (w.x2.snapX) lv_obj_set_scroll_snap_x(o, (lv_scroll_snap_t)(w.x2.snapX - 1));
    if (w.x2.snapY) lv_obj_set_scroll_snap_y(o, (lv_scroll_snap_t)(w.x2.snapY - 1));
    applyStyles(scr, w, o, w.style);
}

// 상태 조건. 편집 화면에서는 HIDDEN 조건을 걸지 않는다(위젯을 고를 수 있게)
void bindStates(const Widget& w, lv_obj_t* o, bool editing) {
    for (int k = 0; k < SB_COUNT; k++) {
        const StateBind& b = w.sb[k];
        auto it = b.var.empty() ? g_subj.end() : g_subj.find(b.var);
        if (it == g_subj.end() || (editing && k == SB_HIDDEN)) continue;
        lv_subject_t* s = &it->second;
        const int32_t v = b.val;
        if (sbIsState(k)) {
            const lv_state_t st = k == SB_CHECKED ? LV_STATE_CHECKED : LV_STATE_DISABLED;
            switch (b.op) {
            case SBO_NE: lv_obj_bind_state_if_not_eq(o, s, st, v); break;
            case SBO_GT: lv_obj_bind_state_if_gt(o, s, st, v); break;
            case SBO_GE: lv_obj_bind_state_if_ge(o, s, st, v); break;
            case SBO_LT: lv_obj_bind_state_if_lt(o, s, st, v); break;
            case SBO_LE: lv_obj_bind_state_if_le(o, s, st, v); break;
            default: lv_obj_bind_state_if_eq(o, s, st, v); break;
            }
        } else {
            const lv_obj_flag_t f = k == SB_HIDDEN ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_CLICKABLE;
            switch (b.op) {
            case SBO_NE: lv_obj_bind_flag_if_not_eq(o, s, f, v); break;
            case SBO_GT: lv_obj_bind_flag_if_gt(o, s, f, v); break;
            case SBO_GE: lv_obj_bind_flag_if_ge(o, s, f, v); break;
            case SBO_LT: lv_obj_bind_flag_if_lt(o, s, f, v); break;
            case SBO_LE: lv_obj_bind_flag_if_le(o, s, f, v); break;
            default: lv_obj_bind_flag_if_eq(o, s, f, v); break;
            }
        }
    }
}

lv_subject_t* subjOf(const std::string& n, int* kind = nullptr) {
    auto it = n.empty() ? g_subj.end() : g_subj.find(n);
    if (it == g_subj.end()) return nullptr;
    if (kind) *kind = g_kind[n];
    return &it->second;
}

// 값 말고 다른 것: 범위, 선택지, 색 (내보낸 코드와 같은 higenis_widgets 도우미)
void bindExtras(const Widget& w, lv_obj_t* o) {
    int k1 = -1, k2 = -1, k3 = -1, k4 = -1;
    lv_subject_t* mn = subjOf(w.bindMin, &k1);
    lv_subject_t* mx = subjOf(w.bindMax, &k2);
    if (rangeBindable(w.type) && ((mn && k1 == VK_INT) || (mx && k2 == VK_INT)))
        higenis_bind_range(o, k1 == VK_INT ? mn : nullptr, k2 == VK_INT ? mx : nullptr);
    lv_subject_t* op = subjOf(w.bindOpts, &k3);
    if (optsBindable(w.type) && op && k3 == VK_STRING) higenis_bind_options(o, op);
    lv_subject_t* co = subjOf(w.bindColor, &k4);
    if (co && k4 == VK_COLOR) {
        static const lv_style_prop_t props[] = {LV_STYLE_BG_COLOR, LV_STYLE_TEXT_COLOR, LV_STYLE_BORDER_COLOR};
        higenis_bind_style_color(o, co, props[std::clamp(w.bindColorProp, 0, 2)], 0);
    }
}

void bindWidget(const Widget& w, lv_obj_t* o) {
    bindExtras(w, o);
    int kind = VK_INT;
    lv_subject_t* s = subjOf(w.bind, &kind);
    if (!s || !bindFits(w.type, kind) || (w.type == WType::Label && kind == VK_COLOR)) return;
    switch (w.type) {
    case WType::Label:
        g_fmts.push_back(std::make_unique<std::string>(bindFormat(w, kind)));
        lv_label_bind_text(o, s, g_fmts.back()->c_str());
        break;
    case WType::Slider: lv_slider_bind_value(o, s); break;
    case WType::Bar: if (kind == VK_FLOAT) higenis_bind_value_float(o, s); else lv_bar_bind_value(o, s); break;
    case WType::Arc: if (kind == VK_FLOAT) higenis_bind_value_float(o, s); else lv_arc_bind_value(o, s); break;
    case WType::Spinbox: lv_spinbox_bind_value(o, s); break;
    case WType::Textarea: higenis_textarea_bind_text(o, s); break;
    case WType::Roller: lv_roller_bind_value(o, s); break;
    case WType::Dropdown: lv_dropdown_bind_value(o, s); break;
    case WType::Switch: case WType::Checkbox: lv_obj_bind_checked(o, s); break;
    case WType::Scale:   // 바늘(스케일의 마지막 자식)이 변수 값을 따라간다
        if (w.checked && w.x2.sclMode < 2 && lv_obj_get_child_count(o) > 0) {
            lv_obj_t* needle = lv_obj_get_child(o, -1);
            higenis_scale_bind_needle(o, needle, lv_obj_check_type(needle, &lv_image_class) ? 0 : std::max(8, std::min(w.w, w.h) / 2 - 18), s);
        }
        break;
    default: break;
    }
}
}  // namespace

lv_state_t lvState(int s) {
    static const lv_state_t st[ST_COUNT] = {LV_STATE_DEFAULT, LV_STATE_PRESSED, LV_STATE_CHECKED, LV_STATE_FOCUSED, LV_STATE_DISABLED,
                                            LV_STATE_HOVERED, LV_STATE_FOCUS_KEY, LV_STATE_EDITED, LV_STATE_SCROLLED,
                                            LV_STATE_USER_1, LV_STATE_USER_2, LV_STATE_USER_3, LV_STATE_USER_4};
    return st[std::clamp(s, 0, ST_COUNT - 1)];
}

void initSubjects(const Document& d) {
    for (auto& [n, s] : g_subj) lv_subject_deinit(&s);
    g_subj.clear();
    g_strbuf.clear();
    g_kind.clear();
    g_fmts.clear();
    g_keep.clear();
    for (const Var& v : d.vars) {
        if (v.name.empty() || g_subj.count(v.name)) continue;
        lv_subject_t& s = g_subj[v.name];
        g_kind[v.name] = v.kind;
        switch (v.kind) {
        case VK_FLOAT: {
            const double lo = std::min(v.fmin, v.fmax), hi = std::max(v.fmin, v.fmax);
            lv_subject_init_float(&s, (float)std::clamp(v.finit, lo, hi));
            lv_subject_set_min_value_float(&s, (float)lo);
            lv_subject_set_max_value_float(&s, (float)hi);
            break;
        }
        case VK_STRING: {
            const size_t n = (size_t)std::max(2, v.len);
            std::vector<char>& b = g_strbuf[v.name];
            b.assign(n * 2, 0);
            const std::string init = unescNl(v.sinit).substr(0, n - 1);
            lv_subject_init_string(&s, b.data(), b.data() + n, n, init.c_str());
            break;
        }
        case VK_COLOR: lv_subject_init_color(&s, lv_color_hex((uint32_t)v.init & 0xFFFFFF)); break;
        default: {
            const int lo = v.kind == VK_BOOL ? 0 : std::min(v.minv, v.maxv), hi = v.kind == VK_BOOL ? 1 : std::max(v.minv, v.maxv);
            lv_subject_init_int(&s, std::clamp(v.init, lo, hi));
            lv_subject_set_min_value_int(&s, lo);
            lv_subject_set_max_value_int(&s, hi);
            break;
        }
        }
    }
}

// sel < 0: 장치처럼(모달은 닫히고 탭은 처음 탭). sel >= 0: 편집 화면(고른 위젯이 든 모달과 탭을 펼친다)
lv_obj_t* makeScreen(const Document& d, int si, const fontgen::Plan& pl, std::map<int, lv_obj_t*>& objs, int sel) {
    const Screen& s = d.screens[si];
    g_doc = &d;
    g_scrModel = &s;
    rotateHostStyles();
    lv_obj_t* scr = lv_obj_create(nullptr);
    if (pl.base[si]) lv_obj_set_style_text_font(scr, fontFor(14), 0);
    if (s.bgSet) lv_obj_set_style_bg_color(scr, lv_color_hex((uint32_t)s.bg), 0);
    objs.clear();
    objs[0] = scr;
    for (const Widget& w : s.widgets) {
        auto it = objs.find(w.parent);
        lv_obj_t* o = createObj(w, it != objs.end() ? childParent(findWidget(s, w.parent), it->second) : scr);
        objs[w.id] = o;
        applyCommon(s, w, o);
    }
    for (const Widget& w : s.widgets) {
        bindWidget(w, objs[w.id]);
        bindStates(w, objs[w.id], sel >= 0);
    }
    for (const Widget& w : s.widgets) {
        lv_obj_t* o = objs[w.id];
        if (w.type == WType::Tabview) lv_tabview_set_active(o, (uint32_t)std::max(0, shownPage(s, w, sel)), LV_ANIM_OFF);
        if (w.type == WType::Tileview) {
            const std::vector<int> pages = pagesOf(s, w.id);
            const int k = std::max(0, shownPage(s, w, sel));
            if (k < (int)pages.size()) {
                const TilePos t = tilePos(s, w, pages[k]);
                lv_tileview_set_tile_by_index(o, (uint32_t)t.col, (uint32_t)t.row, LV_ANIM_OFF);
            }
        }
        if (w.type == WType::Menu) {   // 고른 위젯이 든 페이지, 아니면 목록(옆 목록이면 첫 페이지)
            const std::vector<int> pages = pagesOf(s, w.id);
            const int k = shownPage(s, w, sel);
            auto pit = k >= 0 && k < (int)pages.size() ? objs.find(pages[k]) : objs.end();
            higenis_menu_show(o, pit != objs.end() ? pit->second : nullptr);
        }
        if (w.type == WType::Keyboard) {   // 연결: 이름을 고른 텍스트 영역, 비면 누른 텍스트 영역
            for (const Widget& t : s.widgets) {
                if (t.type != WType::Textarea || (!w.text.empty() && t.name != w.text)) continue;
                if (!w.text.empty()) lv_keyboard_set_textarea(o, objs[t.id]);
                if (sel < 0) lv_obj_add_event_cb(objs[t.id], w.checked ? kbAutoCb : kbLinkCb, LV_EVENT_ALL, o);
            }
            if (sel < 0 && w.checked) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);   // 편집 화면에서는 보여 준다
        }
        if (w.type == WType::Modal) {   // 늘 맨 위. 장치에서는 닫힌 채로 시작한다(보이기 동작으로 연다)
            lv_obj_move_foreground(o);
            if (sel < 0 || modalOf(s, sel) != w.id) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
            if (sel < 0 && w.checked) lv_obj_add_event_cb(o, modalOutsideCb, LV_EVENT_CLICKED, nullptr);
        }
    }
    return scr;
}

}  // namespace lvhost
