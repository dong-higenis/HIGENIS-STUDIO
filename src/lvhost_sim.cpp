// LVGL 호스트: 시운전. 도면을 살아 있는 LVGL 화면으로 돌린다(누르기, 글자 넣기, 동작, 시트 넘기기)
#include "lvhost_in.h"
#include "higenis_fx.h"
#include "expr.h"

#include <algorithm>
#include <vector>

namespace lvhost {

bool g_simOn = false;

namespace {
Document g_simDoc;
fontgen::Plan g_simPlan;
int g_simScr = 0;
lv_indev_t* g_indev = nullptr;
lv_point_t g_simPt = {0, 0};
bool g_simDown = false;
lv_obj_t* g_simTa = nullptr;
uint32_t g_simT0 = 0;
std::vector<lvhost::SimEvent> g_simLog;

void readCb(lv_indev_t*, lv_indev_data_t* d) {
    d->point = g_simPt;
    d->state = g_simDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

std::string valueText(const Widget& w, lv_obj_t* o) {
    char b[128] = "";
    switch (w.type) {
    case WType::Slider: snprintf(b, sizeof b, "%d", (int)lv_slider_get_value(o)); break;
    case WType::Arc: snprintf(b, sizeof b, "%d", (int)lv_arc_get_value(o)); break;
    case WType::Switch:
    case WType::Checkbox: return lv_obj_has_state(o, LV_STATE_CHECKED) ? "켬" : "끔";
    case WType::Dropdown: lv_dropdown_get_selected_str(o, b, sizeof b); break;
    case WType::Roller: lv_roller_get_selected_str(o, b, sizeof b); break;
    case WType::Textarea: return lv_textarea_get_text(o);
    case WType::Tabview: snprintf(b, sizeof b, "%d번째 탭", (int)lv_tabview_get_tab_active(o) + 1); break;
    case WType::Tileview: {
        lv_obj_t* t = lv_tileview_get_tile_active(o);
        snprintf(b, sizeof b, "%d번째 타일", t ? (int)lv_obj_get_index(t) + 1 : 0);
        break;
    }
    case WType::ButtonMatrix: {
        const uint32_t k = lv_buttonmatrix_get_selected_button(o);
        const char* t = k == LV_BUTTONMATRIX_BUTTON_NONE ? nullptr : lv_buttonmatrix_get_button_text(o, k);
        return t ? t : "";
    }
    case WType::Calendar: {
        lv_calendar_date_t dt;
        if (lv_calendar_get_pressed_date(o, &dt) == LV_RESULT_OK) snprintf(b, sizeof b, "%04d-%02d-%02d", (int)dt.year, (int)dt.month, (int)dt.day);
        break;
    }
    case WType::Spinbox: {
        const int dec = std::clamp(w.x2.decimals, 0, 9);
        const int32_t v = lv_spinbox_get_value(o);
        if (!dec) snprintf(b, sizeof b, "%d", (int)v);
        else {
            int p = 1;
            for (int k = 0; k < dec; k++) p *= 10;
            snprintf(b, sizeof b, "%s%d.%0*d", v < 0 ? "-" : "", (int)(std::abs(v) / p), dec, (int)(std::abs(v) % p));
        }
        break;
    }
    case WType::Table: {
        uint32_t r = 0, c = 0;
        lv_table_get_selected_cell(o, &r, &c);
        if (r != LV_TABLE_CELL_NONE && c != LV_TABLE_CELL_NONE) {
            const char* t = lv_table_get_cell_value(o, r, c);
            snprintf(b, sizeof b, "%d행 %d열 %s", (int)r + 1, (int)c + 1, t ? t : "");
        }
        break;
    }
    default: break;
    }
    return b;
}

// 목록 항목·메시지 상자 버튼처럼 위젯 안에서 누른 것: 그 안의 마지막 글자
std::string pressedText(lv_obj_t* t) {
    for (int32_t i = (int32_t)lv_obj_get_child_count(t) - 1; i >= 0; i--) {
        lv_obj_t* c = lv_obj_get_child(t, i);
        if (lv_obj_check_type(c, &lv_label_class)) return lv_label_get_text(c);
    }
    return "";
}

void simLoad(int si, int anim = TR_NONE, int ms = 0);
std::map<int, lv_obj_t*> g_simObjs;   // 시운전 중인 시트의 위젯
Document g_simRaw;                    // 색 테마를 적용하기 전
int g_simThemeNext = -1;              // 이벤트가 끝나면 바꿀 색 테마

// 식이 읽는 변수: 시뮬레이터의 지금 값
expr::Lookup liveLookup() {
    return [](const std::string& n, expr::Value& v) {
        auto it = g_subj.find(n);
        if (it == g_subj.end()) return false;
        const int k = g_kind[n];
        if (k == VK_FLOAT) { v.isFloat = true; v.v = lv_subject_get_float(&it->second); return true; }
        if (k != VK_INT && k != VK_BOOL) return false;
        v.v = lv_subject_get_int(&it->second);
        return true;
    };
}

// 코드 없이 하는 동작(내보낸 코드와 같은 일을 한다). 한 줄 설명을 돌려준다
std::string runAction(const EventBind& b) {
    static int depth = 0;   // 값 바꾸기가 서로 부르며 끝없이 돌지 않게
    if (b.act == ACT_NONE || depth > 8) return "";
    depth++;
    std::string note = actKo(b.act);
    if (actOnVar(b.act)) {
        auto it = g_subj.find(b.var);
        if (it != g_subj.end()) {
            lv_subject_t* s = &it->second;
            const int kind = g_kind[b.var];
            // 값: 식이면 지금 변수 값으로 셈한다(내보낸 코드의 C 식과 같은 규칙)
            expr::Value x{(double)b.val, false};
            if (varNumeric(kind) && b.act != ACT_VAR_TOGGLE && !b.expr.empty()) {
                std::string err;
                if (!expr::eval(b.expr, liveLookup(), x, err)) { depth--; return std::string(actKo(b.act)) + " " + b.var + ": " + err; }
            }
            switch (kind) {
            case VK_FLOAT: {
                const float v = lv_subject_get_float(s);
                if (b.act == ACT_VAR_SET) lv_subject_set_float(s, (float)x.v);
                if (b.act == ACT_VAR_ADD) lv_subject_set_float(s, v + (float)x.v);
                break;
            }
            case VK_STRING: if (b.act == ACT_VAR_SET) lv_subject_set_string(s, unescNl(b.expr).c_str()); break;
            case VK_COLOR: if (b.act == ACT_VAR_SET) lv_subject_set_color(s, lv_color_hex((uint32_t)b.val & 0xFFFFFF)); break;
            default: {
                const int32_t v = lv_subject_get_int(s);
                if (b.act == ACT_VAR_SET) lv_subject_set_int(s, (int32_t)x.v);
                if (b.act == ACT_VAR_ADD) lv_subject_set_int(s, v + (int32_t)x.v);
                if (b.act == ACT_VAR_TOGGLE) lv_subject_set_int(s, !v);
                break;
            }
            }
            note = b.var + " = " + varText(b.var);
        }
    } else if (b.act == ACT_THEME) {   // 화면을 다시 만들어야 하므로 이벤트가 끝난 뒤에
        if (b.val >= 0 && b.val < (int)g_simRaw.themes.size()) { g_simThemeNext = b.val; note = actKo(b.act) + std::string(" ") + g_simRaw.themes[b.val]; }
    } else {
        auto it = g_simObjs.find(b.target);
        const Widget* tw = findWidget(g_simDoc.screens[g_simScr], b.target);
        if (it != g_simObjs.end() && tw) {
            lv_obj_t* t = it->second;
            bool changed = false;
            int32_t v = 0;
            switch (b.act) {
            case ACT_SHOW:   // 숨었다가 보이면 움직임을 처음부터
                higenis_show(t);
                if (tw->type == WType::Modal) lv_obj_move_foreground(t);
                break;
            case ACT_HIDE: lv_obj_add_flag(t, LV_OBJ_FLAG_HIDDEN); break;
            case ACT_STYLE_ADD: addHostStyle(t, b.var); note += " " + b.var; break;
            case ACT_STYLE_REMOVE: removeHostStyle(t, b.var); note += " " + b.var; break;
            case ACT_TOGGLE_SHOW:
                if (!lv_obj_has_flag(t, LV_OBJ_FLAG_HIDDEN)) lv_obj_add_flag(t, LV_OBJ_FLAG_HIDDEN);
                else higenis_show(t);
                break;
            case ACT_CHECK: lv_obj_add_state(t, LV_STATE_CHECKED); changed = true; break;
            case ACT_UNCHECK: lv_obj_remove_state(t, LV_STATE_CHECKED); changed = true; break;
            case ACT_TOGGLE_CHECK: lv_obj_set_state(t, LV_STATE_CHECKED, !lv_obj_has_state(t, LV_STATE_CHECKED)); changed = true; break;
            case ACT_SET_VALUE: case ACT_ADD_VALUE: {
                const bool add = b.act == ACT_ADD_VALUE;
                switch (tw->type) {
                case WType::Slider: v = add ? lv_slider_get_value(t) + b.val : b.val; lv_slider_set_value(t, v, LV_ANIM_ON); changed = true; break;
                case WType::Bar: v = add ? lv_bar_get_value(t) + b.val : b.val; lv_bar_set_value(t, v, LV_ANIM_ON); break;
                case WType::Arc: v = add ? lv_arc_get_value(t) + b.val : b.val; lv_arc_set_value(t, v); changed = true; break;
                case WType::Spinbox: v = add ? lv_spinbox_get_value(t) + b.val : b.val; lv_spinbox_set_value(t, v); changed = true; break;
                case WType::Roller: {
                    const int32_t n = (int32_t)lv_roller_get_option_count(t);
                    v = std::clamp(add ? (int32_t)lv_roller_get_selected(t) + b.val : b.val, (int32_t)0, std::max(n - 1, (int32_t)0));
                    lv_roller_set_selected(t, (uint32_t)v, LV_ANIM_ON); changed = true; break;
                }
                case WType::Dropdown: {
                    const int32_t n = (int32_t)lv_dropdown_get_option_count(t);
                    v = std::clamp(add ? (int32_t)lv_dropdown_get_selected(t) + b.val : b.val, (int32_t)0, std::max(n - 1, (int32_t)0));
                    lv_dropdown_set_selected(t, (uint32_t)v); changed = true; break;
                }
                default: break;
                }
                break;
            }
            default: break;
            }
            if (changed) lv_obj_send_event(t, LV_EVENT_VALUE_CHANGED, nullptr);   // 묶인 변수와 그 위젯의 이벤트도 따라온다
            note += " " + tw->name;
        }
    }
    depth--;
    return note;
}

void simEventCb(lv_event_t* e) {
    if (!g_simOn) return;
    const lv_event_code_t lc = lv_event_get_code(e);
    static const lv_event_code_t map[EV_COUNT] = {LV_EVENT_CLICKED, LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_LONG_PRESSED,
                                                  LV_EVENT_VALUE_CHANGED, LV_EVENT_FOCUSED, LV_EVENT_DEFOCUSED};
    lv_obj_t* o = (lv_obj_t*)lv_event_get_target(e);
    const bool inner = o != lv_event_get_current_target(e);   // 목록 항목·메시지 상자 버튼에서 올라온 것
    const int id = (int)(intptr_t)lv_event_get_user_data(e);
    const Widget* w = findWidget(g_simDoc.screens[g_simScr], id);
    if (!w) return;
    if (w->type == WType::Textarea) {
        if (lc == LV_EVENT_FOCUSED) g_simTa = o;
        if ((lc == LV_EVENT_DEFOCUSED || lc == LV_EVENT_DELETE) && g_simTa == o) g_simTa = nullptr;
    }
    int code = -1;
    for (int i = 0; i < EV_COUNT; i++) if (map[i] == lc) code = i;
    if (code < 0) return;
    std::string go;
    int goAnim = TR_NONE, goMs = 0;
    bool bound = false;
    const int from = g_simScr;
    std::string actNote;
    auto push = [&](const std::string& cb, const std::string& g) {
        lvhost::SimEvent ev;
        ev.t = lvhost::simTime();
        ev.screen = from; ev.widget = id; ev.code = code; ev.name = w->name; ev.cb = cb; ev.go = g;
        ev.value = code == EV_VALUE_CHANGED ? valueText(*w, (lv_obj_t*)lv_event_get_current_target(e)) : inner && code == EV_CLICKED ? pressedText(o) : "";
        ev.act = actNote;
        const bool flow = w->type == WType::Slider || w->type == WType::Arc || w->type == WType::Roller || w->type == WType::Textarea || w->type == WType::Tileview;
        if (flow && !g_simLog.empty()) {   // 끄는 동안 이어지는 값 변화는 한 줄로
            lvhost::SimEvent& l = g_simLog.back();
            if (code == EV_VALUE_CHANGED && l.widget == id && l.code == code && l.screen == from && l.cb == cb && l.go == g && ev.t - l.t < 1.0) {
                l.t = ev.t; l.value = ev.value; l.act = ev.act; l.count++;
                return;
            }
        }
        g_simLog.push_back(ev);
        if (g_simLog.size() > 400) g_simLog.erase(g_simLog.begin(), g_simLog.begin() + 100);
    };
    const std::vector<EventBind> evs = w->events;   // 동작이 시트를 바꾸어도 안전하게
    for (const EventBind& b : evs)
        if (b.code == code) {
            bound = true;
            actNote = runAction(b);
            push(b.cb, b.go);
            if (!b.go.empty() && go.empty()) { go = b.go; goAnim = b.anim; goMs = b.animMs; }
        }
    const bool click = w->type == WType::Button || w->type == WType::ImageButton || ((w->type == WType::List || w->type == WType::Msgbox) && inner);
    if (!bound && ((code == EV_CLICKED && click) || code == EV_VALUE_CHANGED)) push("", "");
    bool reloaded = false;
    if (g_simThemeNext >= 0) {   // 색 테마: 내보낸 코드처럼 지금 화면을 그 색으로 다시 만든다(변수 값은 그대로)
        g_simDoc = themedDoc(g_simRaw, g_simThemeNext);
        g_simThemeNext = -1;
        if (go.empty()) { simLoad(g_simScr); reloaded = true; }
    }
    if (!go.empty() && !reloaded) {
        const int t = screenByName(g_simDoc, go);
        if (t >= 0 && t != g_simScr) simLoad(t, goAnim, goMs);
    }
}

// 시간이 되어 저절로 다음 시트로
int g_simNext = -1;
void simAfterGo() {
    const int t = g_simNext;
    if (!g_simOn || t < 0 || t >= (int)g_simDoc.screens.size()) return;
    lvhost::SimEvent ev;
    ev.t = lvhost::simTime();
    ev.screen = g_simScr; ev.code = -1; ev.name = g_simDoc.screens[g_simScr].name; ev.go = g_simDoc.screens[t].name;
    g_simLog.push_back(ev);
    const Screen& s = g_simDoc.screens[g_simScr];
    simLoad(t, s.nextAnim, s.nextAnimMs);
}

// 내보낸 코드와 같은 방식: 새로 만들어 띄우고 지금 화면은 지운다
void simLoad(int si, int anim, int ms) {
    std::map<int, lv_obj_t*>& objs = g_simObjs;
    g_simTa = nullptr;
    g_simScr = si;
    lv_obj_t* scr = makeScreen(g_simDoc, si, g_simPlan, objs);
    const Screen& s = g_simDoc.screens[si];
    for (const Widget& w : s.widgets) lv_obj_add_event_cb(objs[w.id], simEventCb, LV_EVENT_ALL, (void*)(intptr_t)w.id);
    // 움직임은 시운전에서만(도면은 움직임 없이 놓인 모습)
    for (const Widget& w : s.widgets)
        for (const Motion& m : w.motions)
            if (motionApplies(m.kind, w.type)) higenis_motion(objs[w.id], m.kind, (uint32_t)m.delay, (uint32_t)m.dur, m.ease, m.dir, m.amount, m.repeat ? 1 : 0);
    g_simNext = -1;
    if (!s.next.empty() && s.nextMs > 0) {
        const int t = screenByName(g_simDoc, s.next);
        if (t >= 0 && t != si) { g_simNext = t; higenis_after(scr, (uint32_t)s.nextMs, simAfterGo); }
    }
    g_objs.clear();
    g_scr = scr;
    static const lv_screen_load_anim_t kAnim[TR_COUNT] = {LV_SCREEN_LOAD_ANIM_NONE, LV_SCREEN_LOAD_ANIM_FADE_IN,
        LV_SCREEN_LOAD_ANIM_MOVE_LEFT, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, LV_SCREEN_LOAD_ANIM_MOVE_TOP, LV_SCREEN_LOAD_ANIM_MOVE_BOTTOM,
        LV_SCREEN_LOAD_ANIM_OVER_LEFT, LV_SCREEN_LOAD_ANIM_OVER_RIGHT, LV_SCREEN_LOAD_ANIM_OVER_TOP, LV_SCREEN_LOAD_ANIM_OVER_BOTTOM};
    const int a = std::clamp(anim, 0, TR_COUNT - 1);
    lv_screen_load_anim(scr, kAnim[a], a == TR_NONE ? 0 : (uint32_t)std::max(ms, 0), 0, true);
}
}  // namespace

void simStart(const Document& d, int si, int theme) {
    g_simRaw = d;
    g_simDoc = themedDoc(d, theme);
    g_simLog.clear();
    prepare(g_simDoc);
    g_simPlan = fontgen::plan(g_simDoc);
    applyFonts(g_simPlan, g_simDoc);
    if (!g_indev) {
        g_indev = lv_indev_create();
        lv_indev_set_type(g_indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(g_indev, g_disp);
        lv_indev_set_read_cb(g_indev, readCb);
        lv_indev_set_mode(g_indev, LV_INDEV_MODE_EVENT);   // 화면을 그릴 때마다 직접 읽는다
    }
    g_simDown = false;
    g_simOn = true;
    g_speed = 1.0;
    g_simT0 = tickCb();
    smooth::enable(g_view);
    lv_indev_enable(g_indev, true);
    initSubjects(g_simDoc);
    simLoad(si);
    lv_obj_update_layout(g_scr);
    redraw();
}
void simStop() {
    if (!g_simOn) return;
    g_simOn = false;
    g_simDown = false;
    g_simTa = nullptr;
    g_speed = 1.0;
    lv_indev_read(g_indev);
    lv_indev_reset(g_indev, nullptr);
    lv_indev_enable(g_indev, false);
    // 펼친 목록처럼 화면 밖(top layer)에 만들어진 것을 치운다
    lv_obj_clean(lv_display_get_layer_top(g_disp));
}
bool simActive() { return g_simOn; }
bool varValue(const std::string& name, int& out) {
    auto it = g_subj.find(name);
    if (it == g_subj.end() || !(g_kind[name] == VK_INT || g_kind[name] == VK_BOOL)) return false;
    out = lv_subject_get_int(&it->second);
    return true;
}

std::string varText(const std::string& name) {
    auto it = g_subj.find(name);
    if (it == g_subj.end()) return "-";
    lv_subject_t* s = &it->second;
    char b[64];
    switch (g_kind[name]) {
    case VK_FLOAT: snprintf(b, sizeof b, "%g", lv_subject_get_float(s)); return b;
    case VK_STRING: return lv_subject_get_string(s);
    case VK_COLOR: snprintf(b, sizeof b, "%06X", (unsigned)(lv_color_to_u32(lv_subject_get_color(s)) & 0xFFFFFF)); return b;
    default: return std::to_string(lv_subject_get_int(s));
    }
}

static lv_obj_t* liveObj(int id) {
    const auto& m = g_simOn ? g_simObjs : g_objs;
    auto it = m.find(id);
    return it == m.end() ? nullptr : it->second;
}
std::string objText(int id) {
    lv_obj_t* o = liveObj(id);
    if (o && lv_obj_has_class(o, &lv_textarea_class)) return lv_textarea_get_text(o);   // 스핀박스도 텍스트 영역
    return o && lv_obj_check_type(o, &lv_label_class) ? lv_label_get_text(o) : "";
}
int objValue(int id) {
    lv_obj_t* o = liveObj(id);
    if (!o) return -1;
    if (lv_obj_check_type(o, &lv_slider_class)) return lv_slider_get_value(o);
    if (lv_obj_check_type(o, &lv_arc_class)) return lv_arc_get_value(o);
    if (lv_obj_check_type(o, &lv_bar_class)) return lv_bar_get_value(o);
    if (lv_obj_check_type(o, &lv_roller_class)) return (int)lv_roller_get_selected(o);
    if (lv_obj_check_type(o, &lv_dropdown_class)) return (int)lv_dropdown_get_selected(o);
    if (lv_obj_check_type(o, &lv_tabview_class)) return (int)lv_tabview_get_tab_active(o);
    if (lv_obj_check_type(o, &lv_spinbox_class)) return lv_spinbox_get_value(o);
    if (lv_obj_check_type(o, &lv_tileview_class)) { lv_obj_t* t = lv_tileview_get_tile_active(o); return t ? (int)lv_obj_get_index(t) : -1; }
    return lv_obj_has_state(o, LV_STATE_CHECKED) ? 1 : 0;
}
std::string objRange(int id) {
    lv_obj_t* o = liveObj(id);
    if (!o) return "-";
    int32_t lo = 0, hi = 0;
    if (lv_obj_check_type(o, &lv_arc_class)) { lo = lv_arc_get_min_value(o); hi = lv_arc_get_max_value(o); }
    else if (lv_obj_check_type(o, &lv_slider_class)) { lo = lv_slider_get_min_value(o); hi = lv_slider_get_max_value(o); }
    else if (lv_obj_check_type(o, &lv_bar_class)) { lo = lv_bar_get_min_value(o); hi = lv_bar_get_max_value(o); }
    else return "-";
    return std::to_string(lo) + "," + std::to_string(hi);
}
std::string objOptions(int id) {
    lv_obj_t* o = liveObj(id);
    if (o && lv_obj_check_type(o, &lv_dropdown_class)) return lv_dropdown_get_options(o);
    if (o && lv_obj_check_type(o, &lv_roller_class)) return lv_roller_get_options(o);
    return "-";
}
bool objHidden(int id) {
    lv_obj_t* o = liveObj(id);
    return o && lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
}
int objStyle(int id, int prop, int part) {
    lv_obj_t* o = liveObj(id);
    return o ? readStyle(o, prop, part) : -1;
}
int objFlags(int id) {
    lv_obj_t* o = liveObj(id);
    return o ? flagBits(o) : -1;
}
int objStates(int id) {
    lv_obj_t* o = liveObj(id);
    return o ? stateBits(o) : -1;
}
int baseFlags(int id) {
    auto it = g_baseFlags.find(id);
    return it == g_baseFlags.end() ? -1 : it->second;
}
int simScreen() { return g_simScr; }
void simShow(int si) {
    if (!g_simOn || si < 0 || si >= (int)g_simDoc.screens.size()) return;
    g_simDown = false;
    lv_indev_reset(g_indev, nullptr);
    simLoad(si);
}
void simPointer(int x, int y, bool down) {
    if (!g_simOn) return;
    g_simPt.x = std::clamp(x, 0, g_w - 1);
    g_simPt.y = std::clamp(y, 0, g_h - 1);
    g_simDown = down;
    lv_indev_read(g_indev);
}
void simType(const std::string& u) { if (g_simTa) lv_textarea_add_text(g_simTa, u.c_str()); }
void simKey(int k) {
    if (!g_simTa) return;
    switch (k) {
    case SK_BACK: lv_textarea_delete_char(g_simTa); break;
    case SK_DEL: lv_textarea_delete_char_forward(g_simTa); break;
    case SK_ENTER:
        if (lv_textarea_get_one_line(g_simTa)) lv_obj_send_event(g_simTa, LV_EVENT_READY, nullptr);
        else lv_textarea_add_char(g_simTa, '\n');
        break;
    case SK_LEFT: lv_textarea_cursor_left(g_simTa); break;
    case SK_RIGHT: lv_textarea_cursor_right(g_simTa); break;
    case SK_HOME: lv_textarea_set_cursor_pos(g_simTa, 0); break;
    case SK_END: lv_textarea_set_cursor_pos(g_simTa, LV_TEXTAREA_CURSOR_LAST); break;
    }
}

bool simWantsText() { return g_simOn && g_simTa; }
void simSpeed(float k) { tickCb(); g_speed = k; }
double simTime() { return (tickCb() - g_simT0) / 1000.0; }
bool simMoving() { return g_simOn && (g_simDown || lv_anim_count_running() > 0 || lv_indev_get_scroll_obj(g_indev)); }
std::vector<SimEvent>& simLog() { return g_simLog; }

}  // namespace lvhost
