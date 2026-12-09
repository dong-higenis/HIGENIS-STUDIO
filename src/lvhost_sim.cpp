// LVGL 호스트: 시운전. 도면을 살아 있는 LVGL 화면으로 돌린다(누르기, 글자 넣기, 동작, 시트 넘기기)
#include "lvhost_in.h"
#include "higenis_fx.h"
#include "expr.h"
#include "higenis_logic.h"
#include "src/misc/lv_timer_private.h"

#include <list>

#include <algorithm>
#include <map>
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

void simLoad(int si, int anim = TR_NONE, int ms = 0, int delay = 0, bool push = false, bool fresh = false);
struct Live { lv_obj_t* scr = nullptr; std::map<int, lv_obj_t*> objs; };
std::map<int, Live> g_live;           // 살아 있는 시트: 지금 시트, 언로드 시 삭제하지 않는 시트, 전환 중에 떠나는 시트
std::vector<int> g_simStack;          // 이전 시트(화면 스택)
// 이벤트 콜백의 user data: 시트 번호 << 20 | 위젯 id(0은 시트의 화면 객체)
void* simTag(int sheet, int id) { return (void*)(intptr_t)(((intptr_t)sheet << 20) | (id & 0xFFFFF)); }
Document g_simRaw;                    // 색 테마를 적용하기 전
int g_simThemeNext = -1;              // 이벤트가 끝나면 바꿀 색 테마

std::map<int, lv_obj_t*>* objsOf(int si) {
    auto it = g_live.find(si);
    return it == g_live.end() ? nullptr : &it->second.objs;
}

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

// 숫자 값 칸(val 또는 식)을 지금 변수 값으로 셈한다(내보낸 코드의 C 식과 같은 규칙: 정수로 자른다)
bool numValue(const EventBind& b, int32_t& out, std::string& err) {
    if (b.expr.empty()) { out = b.val; return true; }
    expr::Value x{0, false};
    if (!expr::eval(b.expr, liveLookup(), x, err)) return false;
    out = (int32_t)x.v;
    return true;
}

// 코드 없이 하는 동작(내보낸 코드와 같은 일을 한다). si: 이벤트가 난 시트. 한 줄 설명을 돌려준다
std::string runAction(const EventBind& b, int si) {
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
    } else if (si >= 0 && si < (int)g_simDoc.screens.size()) {
        std::map<int, lv_obj_t*>* objs = objsOf(si);
        auto it = objs ? objs->find(b.target) : std::map<int, lv_obj_t*>::iterator();
        const Widget* tw = findWidget(g_simDoc.screens[si], b.target);
        if (objs && it != objs->end() && tw) {
            lv_obj_t* t = it->second;
            bool changed = false;
            int32_t v = 0;
            std::string err;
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
            case ACT_FLAG_ADD: case ACT_FLAG_REMOVE:
                if (b.prop >= 0 && b.prop < kObjFlagCount) {
                    if (b.act == ACT_FLAG_ADD) lv_obj_add_flag(t, kLvFlags[b.prop]);
                    else lv_obj_remove_flag(t, kLvFlags[b.prop]);
                    note += std::string(" ") + kObjFlags[b.prop].name;
                }
                break;
            case ACT_STATE_ADD: case ACT_STATE_REMOVE:
                if (b.prop >= 0 && b.prop < kObjStateCount) {
                    if (b.act == ACT_STATE_ADD) lv_obj_add_state(t, kLvStates[b.prop]);
                    else lv_obj_remove_state(t, kLvStates[b.prop]);
                    note += std::string(" ") + kObjStates[b.prop].name;
                }
                break;
            case ACT_SET_TEXT: {
                const std::string txt = unescNl(b.expr);
                if (tw->type == WType::Label) lv_label_set_text(t, txt.c_str());
                else if (tw->type == WType::Textarea) lv_textarea_set_text(t, txt.c_str());
                else if (tw->type == WType::Qrcode) lv_qrcode_update(t, txt.c_str(), (uint32_t)txt.size());
                break;
            }
            case ACT_SET_PROP: case ACT_ANIM_PROP:
                if (!apFits(b.prop, tw->type)) break;
                if (!numValue(b, v, err)) { note += " " + tw->name + ": " + err; depth--; return note; }
                if (b.act == ACT_SET_PROP) higenis_prop_set(t, b.prop, v);
                else higenis_prop_anim(t, b.prop, v, (uint32_t)b.dur, b.ease);
                note += std::string(" ") + apKo(b.prop) + " " + std::to_string(v);
                break;
            case ACT_KB_TEXTAREA: {
                auto ta = objs->find(b.target2);
                const Widget* tw2 = findWidget(g_simDoc.screens[si], b.target2);
                if (tw->type == WType::Keyboard && tw2 && tw2->type == WType::Textarea && ta != objs->end()) lv_keyboard_set_textarea(t, ta->second);
                break;
            }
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
                case WType::Tabview: {
                    const int32_t n = (int32_t)lv_tabview_get_tab_count(t);
                    v = add ? (int32_t)lv_tabview_get_tab_active(t) + b.val : b.val;
                    lv_tabview_set_active(t, (uint32_t)std::clamp(v, (int32_t)0, std::max(n - 1, (int32_t)0)), LV_ANIM_ON);
                    break;
                }
                case WType::Tileview: {
                    const int32_t n = (int32_t)lv_obj_get_child_count(t);
                    v = add ? (int32_t)lv_obj_get_index(lv_tileview_get_tile_active(t)) + b.val : b.val;
                    if (lv_obj_t* tile = lv_obj_get_child(t, std::clamp(v, (int32_t)0, std::max(n - 1, (int32_t)0)))) lv_tileview_set_tile(t, tile, LV_ANIM_ON);
                    break;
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

int lvEventValue(const char* lvName);

// LVGL 이벤트가 이 이벤트인가: 같은 코드에 조건까지(GESTURE_LEFT, CHECKED는 내보낸 코드의 ev_ 콜백과 같은 조건)
bool eventMatches(int code, lv_event_t* e) {
    const lv_event_code_t lc = lv_event_get_code(e);
    switch (code) {
    case EV_GESTURE_LEFT: case EV_GESTURE_RIGHT: case EV_GESTURE_UP: case EV_GESTURE_DOWN: {
        if (lc != LV_EVENT_GESTURE) return false;
        static const lv_dir_t dirs[4] = {LV_DIR_LEFT, LV_DIR_RIGHT, LV_DIR_TOP, LV_DIR_BOTTOM};
        return lv_indev_get_gesture_dir(lv_indev_active()) == dirs[code - EV_GESTURE_LEFT];
    }
    case EV_CHECKED: case EV_UNCHECKED:
        return lc == LV_EVENT_VALUE_CHANGED &&
               lv_obj_has_state((lv_obj_t*)lv_event_get_current_target(e), LV_STATE_CHECKED) == (code == EV_CHECKED);
    default: break;
    }
    const int v = lvEventValue(eventLv(code));
    return v >= 0 && v == (int)lc;
}

// "LV_EVENT_CLICKED" → LVGL 값(없으면 -1)
int lvEventValue(const char* lvName) {
    static std::map<std::string, int> lvCode;
    if (lvCode.empty()) {
#define EVC(n) lvCode["LV_EVENT_" #n] = LV_EVENT_##n;
        EVC(CLICKED) EVC(PRESSED) EVC(RELEASED) EVC(LONG_PRESSED) EVC(VALUE_CHANGED) EVC(FOCUSED) EVC(DEFOCUSED)
        EVC(PRESSING) EVC(PRESS_LOST) EVC(SHORT_CLICKED) EVC(SINGLE_CLICKED) EVC(DOUBLE_CLICKED) EVC(TRIPLE_CLICKED) EVC(LONG_PRESSED_REPEAT)
        EVC(SCROLL_BEGIN) EVC(SCROLL) EVC(SCROLL_END) EVC(GESTURE) EVC(KEY) EVC(ROTARY) EVC(LEAVE) EVC(HOVER_OVER) EVC(HOVER_LEAVE)
        EVC(READY) EVC(CANCEL) EVC(INSERT) EVC(SIZE_CHANGED) EVC(STYLE_CHANGED) EVC(LAYOUT_CHANGED) EVC(CHILD_CHANGED) EVC(DELETE)
        EVC(SCREEN_LOAD_START) EVC(SCREEN_LOADED) EVC(SCREEN_UNLOAD_START) EVC(SCREEN_UNLOADED)
#undef EVC
    }
    auto it = lvCode.find(lvName);
    return it != lvCode.end() ? it->second : -1;
}

// 이벤트 로그에 남길 LVGL 이벤트(드문 것만. 그리기·크기 이벤트는 바인딩한 것만)
int logCode(lv_event_code_t lc) {
    switch (lc) {
    case LV_EVENT_CLICKED: return EV_CLICKED;
    case LV_EVENT_PRESSED: return EV_PRESSED;
    case LV_EVENT_RELEASED: return EV_RELEASED;
    case LV_EVENT_LONG_PRESSED: return EV_LONG_PRESSED;
    case LV_EVENT_VALUE_CHANGED: return EV_VALUE_CHANGED;
    case LV_EVENT_FOCUSED: return EV_FOCUSED;
    case LV_EVENT_DEFOCUSED: return EV_DEFOCUSED;
    default: return -1;
    }
}

// 동작이 색 테마를 바꾸었으면 내보낸 코드처럼 지금 화면을 그 색으로 다시 만든다(변수 값은 그대로)
bool simApplyTheme() {
    if (g_simThemeNext < 0) return false;
    g_simDoc = themedDoc(g_simRaw, g_simThemeNext);
    g_simThemeNext = -1;
    simLoad(g_simScr, TR_NONE, 0, 0, false, true);
    return true;
}

// ───── 로직 플로우: 내보낸 코드와 같은 higenis_logic으로 돌리고, 노드가 하는 일만 여기서 한다 ─────
struct SimFlow {
    int sheet = 0;
    std::vector<LogicNode> src;        // 시트의 노드(도면이 바뀌어도 안전하게 복사)
    std::vector<higenis_logic_node_t> nodes;
    std::vector<higenis_logic_link_t> links;
    std::vector<int32_t> state;
    higenis_logic_t flow{};
};
std::list<SimFlow> g_flows;            // 지운 화면의 콜백이 늦게 와도 안전하게 시뮬레이터가 끝날 때까지 둔다
std::map<std::pair<int, int>, double> g_logicHit;   // (시트, 노드 id) → 마지막으로 실행한 시각

void simGo(const std::string& go, int anim, int ms, int delay);

int32_t simNodeFn(const higenis_logic_node_t* hn, lv_event_t* e) {
    if (!g_simOn) return -1;
    SimFlow* f = (SimFlow*)hn->user;
    const LogicNode& n = f->src[(size_t)(hn - f->nodes.data())];
    if (n.kind == LK_EVENT && e && !eventMatches(n.code, e)) return -1;
    g_logicHit[{f->sheet, n.id}] = lvhost::simTime();
    auto log = [&](const std::string& note) {
        lvhost::SimEvent ev;
        ev.t = lvhost::simTime();
        ev.screen = f->sheet; ev.code = -2; ev.name = lkKo(n.kind); ev.act = note;
        g_simLog.push_back(ev);
        if (g_simLog.size() > 400) g_simLog.erase(g_simLog.begin(), g_simLog.begin() + 100);
    };
    std::string err;
    expr::Value v{0, false};
    switch (n.kind) {
    case LK_EVENT: log(eventKo(n.code)); return 0;
    case LK_TIMER: log(std::to_string(n.ms) + " ms"); return 0;
    case LK_IF:
        if (!expr::eval(n.expr, liveLookup(), v, err)) { log(n.expr + ": " + err); return -1; }
        log(n.expr + (v.v != 0 ? " → 참" : " → 거짓"));
        return v.v != 0 ? 0 : 1;
    case LK_SWITCH:
        for (size_t k = 0; k < n.cases.size(); k++)
            if (expr::eval(n.cases[k], liveLookup(), v, err) && v.v != 0) { log(n.cases[k]); return (int32_t)k; }
        log("그 외");
        return (int32_t)n.cases.size();
    case LK_LOOP:
        if (!expr::eval(n.expr, liveLookup(), v, err)) { log(n.expr + ": " + err); return 0; }
        log(std::to_string((int32_t)v.v) + "번");
        return (int32_t)v.v;
    case LK_ACTION: {
        log(runAction(n.act, f->sheet));
        simApplyTheme();
        return 0;
    }
    case LK_GOTO:
        if (f->sheet != g_simScr || n.act.go.empty()) return 0;
        log(n.act.go == kGoBack ? std::string("← 이전 시트") : "시트 " + n.act.go);
        simGo(n.act.go, n.act.anim, n.act.animMs, n.act.animDelay);
        return 0;
    case LK_DELAY: log(std::to_string(n.ms) + " ms 기다림"); return 0;
    case LK_COUNTER: log(std::to_string(f->state[(size_t)(hn - f->nodes.data())] + 1) + "번째"); return 0;
    case LK_CALL: log(n.text + "()"); return 0;
    case LK_LOG: log(n.text); return 0;
    default: return 0;
    }
}

// 새로 만든 시트 화면에 로직 플로우를 건다(내보낸 코드의 logic_flow와 같은 표). si -1: 공통 로직(화면 없이 타이머만)
void buildFlow(int si, lv_obj_t* scr, std::map<int, lv_obj_t*>& objs) {
    const Screen& s = si < 0 ? g_simDoc.common : g_simDoc.screens[si];
    if (s.nodes.empty()) return;
    g_flows.emplace_back();
    SimFlow& f = g_flows.back();
    f.sheet = si;
    f.src = s.nodes;
    static const uint8_t kind[LK_COUNT] = {HIGENIS_LN_TRIGGER, HIGENIS_LN_TRIGGER, HIGENIS_LN_DO, HIGENIS_LN_DO, HIGENIS_LN_DELAY, HIGENIS_LN_LOOP,
                                           HIGENIS_LN_COUNTER, HIGENIS_LN_DO, HIGENIS_LN_DO, HIGENIS_LN_DO, HIGENIS_LN_DO, HIGENIS_LN_DO};
    for (const LogicNode& n : s.nodes) {
        higenis_logic_node_t hn{};
        hn.kind = kind[std::clamp(n.kind, 0, LK_COUNT - 1)];
        hn.outs = (uint8_t)logicOuts(n);
        hn.link = (uint16_t)f.links.size();
        for (const LogicLink& l : s.links) {
            if (l.from != n.id) continue;
            const int to = nodeIndex(s, l.to);
            if (to < 0 || l.out < 0 || l.out >= logicOuts(n) || !lkHasInput(s.nodes[to].kind)) continue;
            f.links.push_back({(uint8_t)l.out, (uint16_t)to});
        }
        hn.links = (uint16_t)(f.links.size() - hn.link);
        hn.n = n.kind == LK_DELAY || n.kind == LK_COUNTER ? n.ms : 0;
        hn.fn = simNodeFn;   // 지연·카운터도 불러서 실행한 것을 남긴다(내보낸 코드에서는 NULL)
        if (n.kind == LK_LOOP) {
            auto it = g_subj.find(n.var);
            if (it != g_subj.end() && (g_kind[n.var] == VK_INT || g_kind[n.var] == VK_BOOL)) hn.subj = &it->second;
        }
        hn.user = &f;
        f.nodes.push_back(hn);
    }
    if (f.links.empty()) f.links.push_back({0, 0});
    f.state.assign(f.nodes.size(), 0);
    f.flow = {f.nodes.data(), f.links.data(), (uint16_t)f.nodes.size(), f.state.data(), nullptr};
    if (scr) higenis_logic_attach(&f.flow, scr);
    for (size_t i = 0; i < s.nodes.size(); i++) {
        const LogicNode& n = s.nodes[i];
        if (n.kind == LK_EVENT && scr) {
            lv_obj_t* o = scr;
            if (n.widget) {
                auto it = objs.find(n.widget);
                if (it == objs.end()) continue;
                o = it->second;
            }
            const int code = lvEventValue(eventLv(n.code));
            if (code >= 0) higenis_logic_on(&f.flow, o, (lv_event_code_t)code, (uint16_t)i);
        } else if (n.kind == LK_TIMER)
            higenis_logic_every(&f.flow, (uint32_t)std::max(1, n.ms), n.repeat, (uint16_t)i);
    }
}

// 다른 시트(또는 이전 시트)로: 내보낸 코드의 go_ 콜백과 같다
void simGo(const std::string& go, int anim, int ms, int delay) {
    if (go == kGoBack) {
        if (g_simStack.empty()) return;
        const int t = g_simStack.back();
        g_simStack.pop_back();
        if (t >= 0 && t < (int)g_simDoc.screens.size()) simLoad(t, anim, ms, delay);
        return;
    }
    const int t = screenByName(g_simDoc, go);
    if (t >= 0 && t != g_simScr) simLoad(t, anim, ms, delay, true);
}

void simEventCb(lv_event_t* e) {
    if (!g_simOn) return;
    const lv_event_code_t lc = lv_event_get_code(e);
    lv_obj_t* o = (lv_obj_t*)lv_event_get_target(e);
    const bool inner = o != lv_event_get_current_target(e);   // 목록 항목·메시지 상자 버튼에서 올라온 것
    const intptr_t ud = (intptr_t)lv_event_get_user_data(e);
    const struct { int sheet, id; } tag = {(int)(ud >> 20), (int)(ud & 0xFFFFF)};
    if (tag.sheet < 0 || tag.sheet >= (int)g_simDoc.screens.size()) return;
    const Screen& sc = g_simDoc.screens[tag.sheet];
    const Widget* w = tag.id ? findWidget(sc, tag.id) : nullptr;
    if (tag.id && !w) return;
    if (w && w->type == WType::Textarea) {
        if (lc == LV_EVENT_FOCUSED) g_simTa = o;
        if ((lc == LV_EVENT_DEFOCUSED || lc == LV_EVENT_DELETE) && g_simTa == o) g_simTa = nullptr;
    }
    if (lc == LV_EVENT_DELETE && !tag.id) return;   // 시트가 지워질 때는 아래(로그, 이동)를 하지 않는다
    const std::vector<EventBind>& evsRef = w ? w->events : sc.events;
    bool any = false;
    for (const EventBind& b : evsRef) any = any || eventMatches(b.code, e);
    const int lcode = logCode(lc);
    if (!any && lcode < 0) return;
    std::string go;
    int goAnim = TR_NONE, goMs = 0, goDelay = 0;
    bool bound = false;
    const int from = tag.sheet;
    const std::string name = w ? w->name : sc.name;
    std::string actNote;
    auto push = [&](int code, const std::string& cb, const std::string& g) {
        lvhost::SimEvent ev;
        ev.t = lvhost::simTime();
        ev.screen = from; ev.widget = tag.id; ev.code = code; ev.name = name; ev.cb = cb; ev.go = g == kGoBack ? "← 이전" : g;
        ev.value = !w ? "" : code == EV_VALUE_CHANGED ? valueText(*w, (lv_obj_t*)lv_event_get_current_target(e)) : inner && code == EV_CLICKED ? pressedText(o) : "";
        ev.act = actNote;
        const bool flow = w && (w->type == WType::Slider || w->type == WType::Arc || w->type == WType::Roller || w->type == WType::Textarea || w->type == WType::Tileview);
        if (!g_simLog.empty() && (flow || code == EV_PRESSING || code == EV_SCROLL || code == EV_LONG_PRESSED_REPEAT)) {   // 이어지는 이벤트는 한 줄로
            lvhost::SimEvent& l = g_simLog.back();
            if (l.widget == tag.id && l.code == code && l.screen == from && l.cb == cb && l.go == ev.go && ev.t - l.t < 1.0) {
                l.t = ev.t; l.value = ev.value; l.act = ev.act; l.count++;
                return;
            }
        }
        g_simLog.push_back(ev);
        if (g_simLog.size() > 400) g_simLog.erase(g_simLog.begin(), g_simLog.begin() + 100);
    };
    const std::vector<EventBind> evs = evsRef;   // 동작이 시트를 바꾸어도 안전하게
    for (const EventBind& b : evs)
        if (eventMatches(b.code, e)) {
            bound = true;
            actNote = runAction(b, from);
            push(b.code, b.cb, b.go);
            if (!b.go.empty() && go.empty() && from == g_simScr) { go = b.go; goAnim = b.anim; goMs = b.animMs; goDelay = b.animDelay; }
        }
    const bool click = w && (w->type == WType::Button || w->type == WType::ImageButton || ((w->type == WType::List || w->type == WType::Msgbox) && inner));
    if (!bound && w && ((lcode == EV_CLICKED && click) || lcode == EV_VALUE_CHANGED)) push(lcode, "", "");
    bool reloaded = false;
    if (g_simThemeNext >= 0) {   // 색 테마: 내보낸 코드처럼 지금 화면을 그 색으로 다시 만든다(변수 값은 그대로)
        if (go.empty()) reloaded = simApplyTheme();
        else { g_simDoc = themedDoc(g_simRaw, g_simThemeNext); g_simThemeNext = -1; }
    }
    if (!go.empty() && !reloaded) simGo(go, goAnim, goMs, goDelay);
}

// 시간이 되어 저절로 다음 시트로(화면 스택에는 쌓지 않는다)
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

void liveDeleted(lv_event_t* e) {
    const int si = (int)(intptr_t)lv_event_get_user_data(e);
    auto it = g_live.find(si);
    if (it != g_live.end() && it->second.scr == lv_event_get_target(e)) g_live.erase(it);
}

// 내보낸 코드와 같은 방식: 새로 만들어 띄우고(언로드 시 삭제하지 않는 시트는 남아 있으면 그대로) 지금 화면은 지운다(언로드 시 삭제하지 않으면 남긴다).
// push: 이전 시트로 돌아올 수 있게 지금 시트를 쌓는다. fresh: 남아 있어도 새로 만든다(색 테마)
void simLoad(int si, int anim, int ms, int delay, bool push, bool fresh) {
    const int was = g_simScr;
    const bool first = g_live.empty();
    const bool keepOld = !first && was >= 0 && was < (int)g_simDoc.screens.size() && g_simDoc.screens[was].keep && !(fresh && was == si);
    if (push && !first) {
        g_simStack.push_back(was);
        if (g_simStack.size() > 16) g_simStack.erase(g_simStack.begin());
    }
    g_simTa = nullptr;
    g_simScr = si;
    const Screen& s = g_simDoc.screens[si];
    lv_obj_t* scr = nullptr;
    auto it = g_live.find(si);
    if (!fresh && s.keep && it != g_live.end() && it->second.scr && it->second.scr != g_scr) scr = it->second.scr;   // 남아 있는 시트
    if (!scr) {
        std::map<int, lv_obj_t*> objs;
        scr = makeScreen(g_simDoc, si, g_simPlan, objs);
        for (const Widget& w : s.widgets) lv_obj_add_event_cb(objs[w.id], simEventCb, LV_EVENT_ALL, simTag(si, w.id));
        lv_obj_add_event_cb(scr, simEventCb, LV_EVENT_ALL, simTag(si, 0));
        lv_obj_add_event_cb(scr, liveDeleted, LV_EVENT_DELETE, (void*)(intptr_t)si);
        buildFlow(si, scr, objs);
        // 움직임은 시운전에서만(도면은 움직임 없이 놓인 모습)
        for (const Widget& w : s.widgets)
            for (const Motion& m : w.motions)
                if (motionApplies(m.kind, w.type)) higenis_motion(objs[w.id], m.kind, (uint32_t)m.delay, (uint32_t)m.dur, m.ease, m.dir, m.amount, m.repeat ? 1 : 0);
        if (!s.next.empty() && s.nextMs > 0) {
            const int t = screenByName(g_simDoc, s.next);
            if (t >= 0 && t != si) higenis_after(scr, (uint32_t)s.nextMs, simAfterGo);
        }
        Live& l = g_live[si];   // 같은 시트의 옛 화면(색 테마로 다시 만들기)은 지워지면서 이 자리를 비우지 않는다(scr로 가린다)
        l.scr = scr;
        l.objs = objs;
    }
    g_simNext = -1;
    if (!s.next.empty() && s.nextMs > 0) {
        const int t = screenByName(g_simDoc, s.next);
        if (t >= 0 && t != si) g_simNext = t;
    }
    g_objs.clear();
    g_scr = scr;
    static const lv_screen_load_anim_t kAnim[TR_COUNT] = {LV_SCREEN_LOAD_ANIM_NONE, LV_SCREEN_LOAD_ANIM_FADE_IN,
        LV_SCREEN_LOAD_ANIM_MOVE_LEFT, LV_SCREEN_LOAD_ANIM_MOVE_RIGHT, LV_SCREEN_LOAD_ANIM_MOVE_TOP, LV_SCREEN_LOAD_ANIM_MOVE_BOTTOM,
        LV_SCREEN_LOAD_ANIM_OVER_LEFT, LV_SCREEN_LOAD_ANIM_OVER_RIGHT, LV_SCREEN_LOAD_ANIM_OVER_TOP, LV_SCREEN_LOAD_ANIM_OVER_BOTTOM,
        LV_SCREEN_LOAD_ANIM_FADE_OUT, LV_SCREEN_LOAD_ANIM_OUT_LEFT, LV_SCREEN_LOAD_ANIM_OUT_RIGHT, LV_SCREEN_LOAD_ANIM_OUT_TOP, LV_SCREEN_LOAD_ANIM_OUT_BOTTOM};
    const int a = std::clamp(anim, 0, TR_COUNT - 1);
    lv_screen_load_anim(scr, kAnim[a], a == TR_NONE ? 0 : (uint32_t)std::max(ms, 0), (uint32_t)std::max(delay, 0), !keepOld);
}
}  // namespace

void simStart(const Document& d, int si, int theme) {
    g_simRaw = d;
    g_simDoc = themedDoc(d, theme);
    g_simLog.clear();
    g_logicHit.clear();
    g_live.clear();
    g_simStack.clear();
    g_logicHit.clear();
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
    {   // 공통 로직: 시트와 상관없이 타이머가 돈다
        std::map<int, lv_obj_t*> none;
        buildFlow(-1, nullptr, none);
    }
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
    // 언로드 시 삭제하지 않아 남아 있는 시트를 치운다(지금 화면은 도면으로 돌아갈 때 지운다)
    std::vector<lv_obj_t*> dead;
    for (auto& [si, l] : g_live) if (l.scr) higenis_logic_detach(l.scr);   // 로직 플로우의 지연·타이머를 멈춘다
    higenis_logic_detach(nullptr);                                         // 공통 로직의 것
    for (auto& [si, l] : g_live) if (l.scr && l.scr != g_scr) dead.push_back(l.scr);
    for (lv_obj_t* o : dead) lv_obj_delete(o);
    g_live.clear();
    g_simStack.clear();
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
    static const std::map<int, lv_obj_t*> none;
    const std::map<int, lv_obj_t*>* so = g_simOn ? objsOf(g_simScr) : nullptr;
    const auto& m = g_simOn ? (so ? *so : none) : g_objs;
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
int objProp(int id, int prop) {
    lv_obj_t* o = liveObj(id);
    return o ? higenis_prop_get(o, prop) : -1;
}
int simStackDepth() { return (int)g_simStack.size(); }
double logicHit(int sheet, int node) {
    auto it = g_logicHit.find({sheet, node});
    return it == g_logicHit.end() ? -1.0 : it->second;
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
// 때를 기다리는 LVGL 타이머(로직 플로우의 타이머·지연, 지연된 동작, 화면 갱신)가 다음에 돌 때까지 몇 ms인가. 없으면 -1.
// 창은 할 일이 없으면 쉬는데, 이걸 보지 않으면 마우스를 움직일 때만 타이머가 돈다.
// 입력 타이머는 늘 돌고 애니메이션은 simMoving이 보므로 뺀다
int simNextTimerMs() {
    if (!g_simOn) return -1;
    const lv_timer_t* anim = lv_anim_get_timer();
    const uint32_t now = lv_tick_get();
    int best = -1;
    for (lv_timer_t* t = lv_timer_get_next(nullptr); t; t = lv_timer_get_next(t)) {
        if (t == anim || t->paused) continue;
        bool input = false;
        for (lv_indev_t* i = lv_indev_get_next(nullptr); i && !input; i = lv_indev_get_next(i)) input = lv_indev_get_read_timer(i) == t;
        if (input) continue;
        const uint32_t gone = now - t->last_run;
        const int left = gone >= t->period ? 0 : (int)(t->period - gone);
        if (best < 0 || left < best) best = left;
    }
    return best;
}
std::vector<SimEvent>& simLog() { return g_simLog; }

}  // namespace lvhost
