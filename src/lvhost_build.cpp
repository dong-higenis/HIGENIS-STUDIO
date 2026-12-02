// LVGL 호스트: 도면의 위젯을 LVGL 객체로 만든다(스타일, 변수 묶기, 키보드·모달 연결)
#include "lvhost_in.h"
#include "higenis_fx.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace lvhost {

// 변수: 도면의 변수마다 LVGL subject 하나. 위젯을 묶으면 값이 함께 바뀐다
std::map<std::string, lv_subject_t> g_subj;

namespace {
const Document* g_doc = nullptr;
std::vector<std::unique_ptr<std::string>> g_fmts;   // 라벨 틀(묶인 동안 살아 있어야 한다)

const lv_align_t kAlign[9] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_MID, LV_ALIGN_TOP_RIGHT,
                              LV_ALIGN_LEFT_MID, LV_ALIGN_CENTER, LV_ALIGN_RIGHT_MID,
                              LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_MID, LV_ALIGN_BOTTOM_RIGHT};

// 게이지: 270° 눈금 21개(굵은 눈금 5마다, 숫자), 바늘
static void buildScale(lv_obj_t* o, const Widget& w) {
    lv_scale_set_mode(o, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(o, w.minv, w.maxv);
    lv_scale_set_total_tick_count(o, 21);
    lv_scale_set_major_tick_every(o, 5);
    lv_scale_set_label_show(o, true);
    lv_scale_set_angle_range(o, 270);
    lv_scale_set_rotation(o, 135);
    if (w.checked) {
        lv_obj_t* needle = lv_line_create(o);
        lv_obj_set_style_line_width(needle, 4, 0);
        lv_obj_set_style_line_color(needle, lv_color_hex((uint32_t)w.color), 0);
        lv_obj_set_style_line_rounded(needle, true, 0);
        lv_scale_set_line_needle_value(o, needle, std::max(8, std::min(w.w, w.h) / 2 - 18), std::clamp(w.value, std::min(w.minv, w.maxv), std::max(w.minv, w.maxv)));
    }
}

lv_obj_t* createObj(const Widget& w, lv_obj_t* par) {
    lv_obj_t* o = nullptr;
    switch (w.type) {
    case WType::Container: o = lv_obj_create(par); break;
    case WType::Label: {
        o = lv_label_create(par);
        lv_label_set_text(o, w.text.c_str());
        static const lv_label_long_mode_t modes[] = {LV_LABEL_LONG_MODE_WRAP, LV_LABEL_LONG_MODE_DOTS, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, LV_LABEL_LONG_MODE_CLIP};
        // 흐르는 글자는 편집 중에는 멈춰 두고 시운전에서만 흐른다
        const int lm = w.x2.longMode == 2 && !g_simOn ? 3 : w.x2.longMode;
        if (lm) lv_label_set_long_mode(o, modes[lm & 3]);
        if (w.x2.fx && w.x2.longMode != 2) higenis_fx(o, w.x2.fx, w.x2.fxSize, w.x2.fxDx, w.x2.fxDy, (uint32_t)w.x2.fxColor, w.x2.fxOpa);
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
    case WType::Slider:
        o = lv_slider_create(par);
        lv_slider_set_range(o, w.minv, w.maxv);
        lv_slider_set_value(o, w.value, LV_ANIM_OFF);
        break;
    case WType::Bar:
        o = lv_bar_create(par);
        lv_bar_set_range(o, w.minv, w.maxv);
        lv_bar_set_value(o, w.value, LV_ANIM_OFF);
        break;
    case WType::Arc:
        o = lv_arc_create(par);
        lv_arc_set_range(o, w.minv, w.maxv);
        lv_arc_set_value(o, w.value);
        if (w.checked) {   // 게이지: 손잡이 없이 보기만
            lv_obj_remove_style(o, nullptr, LV_PART_KNOB);
            lv_obj_set_clickable(o, false);
        }
        break;
    case WType::Dropdown: o = lv_dropdown_create(par); lv_dropdown_set_options(o, w.text2.c_str()); break;
    case WType::Roller:
        o = lv_roller_create(par);
        lv_roller_set_options(o, w.text2.c_str(), LV_ROLLER_MODE_NORMAL);
        lv_roller_set_selected(o, (uint32_t)std::max(0, w.value), LV_ANIM_OFF);
        break;
    case WType::Textarea:
        o = lv_textarea_create(par);
        lv_textarea_set_one_line(o, w.checked);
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
        break;
    case WType::Modal: o = lv_obj_create(par); break;
    case WType::Tabview: {
        o = lv_tabview_create(par);
        static const lv_dir_t pos[] = {LV_DIR_TOP, LV_DIR_BOTTOM, LV_DIR_LEFT, LV_DIR_RIGHT};
        if (w.x2.tabPos >= 4) lv_obj_add_flag(lv_tabview_get_tab_bar(o), LV_OBJ_FLAG_HIDDEN);   // 막대 없이 밀어서 넘기기
        else {
            lv_tabview_set_tab_bar_position(o, pos[std::clamp(w.x2.tabPos, 0, 3)]);
            lv_tabview_set_tab_bar_size(o, w.x2.tabSize);
        }
        break;
    }
    case WType::Keyboard:
        o = lv_keyboard_create(par);
        lv_keyboard_set_mode(o, w.value == 1 ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
        lv_keyboard_set_textarea(o, nullptr);   // 만들 때 화면의 첫 입력창에 붙지 않게. 연결은 다 만든 뒤에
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
        const std::vector<int> pts = chartPoints(w.text2);
        lv_chart_set_point_count(o, (uint32_t)std::max<size_t>(1, pts.size()));
        lv_chart_set_axis_range(o, LV_CHART_AXIS_PRIMARY_Y, w.minv, w.maxv);
        lv_chart_series_t* ser = lv_chart_add_series(o, lv_color_hex((uint32_t)w.color), LV_CHART_AXIS_PRIMARY_Y);
        for (int v : pts) lv_chart_set_next_value(o, ser, v);
        break;
    }
    case WType::TabPage:   // 탭 뷰 안에만 놓인다(canHold). 아니면 빈 상자로
        o = lv_obj_check_type(par, &lv_tabview_class) ? lv_tabview_add_tab(par, w.text.c_str()) : lv_obj_create(par);
        break;
    default: o = lv_obj_create(par); break;
    }
    return o;
}

// 키보드: 입력창을 누르면 그 입력창에 붙는다(auto면 보였다가 끝나면 숨는다)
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
    } else if (w.type != WType::TabPage) {   // 탭 페이지는 탭 뷰가 크기와 자리를 정한다
        if (w.autoSize) lv_obj_set_size(o, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        else lv_obj_set_size(o, w.w, w.h);
        lv_obj_align(o, kAlign[w.align], w.x, w.y);   // 배치 안에서는 LVGL이 자리를 정한다
    }
    if (w.type == WType::Container && w.x2.flex) {
        static const lv_flex_flow_t flow[] = {LV_FLEX_FLOW_ROW, LV_FLEX_FLOW_ROW, LV_FLEX_FLOW_COLUMN, LV_FLEX_FLOW_ROW_WRAP, LV_FLEX_FLOW_COLUMN_WRAP};
        static const lv_flex_align_t mainA[] = {LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_SPACE_AROUND};
        static const lv_flex_align_t crossA[] = {LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END};
        lv_obj_set_flex_flow(o, flow[std::clamp(w.x2.flex, 0, 4)]);
        const lv_flex_align_t cr = crossA[std::clamp(w.x2.flexCross, 0, 2)];
        lv_obj_set_flex_align(o, mainA[std::clamp(w.x2.flexMain, 0, 5)], cr, cr);
        lv_obj_set_style_pad_row(o, w.x2.flexGap, 0);
        lv_obj_set_style_pad_column(o, w.x2.flexGap, 0);
    }
    if (w.x2.grow && flexParentOf(scr, w)) lv_obj_set_flex_grow(o, (uint8_t)w.x2.grow);
    if (w.hidden) lv_obj_set_hidden(o, true);
    if (wantsClick(w)) lv_obj_set_clickable(o, true);
    if (w.type == WType::Image) lv_obj_set_style_border_post(o, true, 0);   // 액자: 테두리를 그림 위에
    for (int st = 0; st < ST_COUNT; st++) {
        const lv_style_selector_t sel = LV_PART_MAIN | lvState(st);
        if (w.style[st][SP_TEXT_FONT].set || w.style[st][SP_FACE].set) {
            int size, face;
            resolveFont(scr, w, st, size, face);
            lv_obj_set_style_text_font(o, fontFor(size, face), sel);
            // LVGL은 상태에 따른 글꼴 변화만으로는 글자 배치를 다시 하지 않는다.
            // 배치 속성인 translate_y를 0으로 함께 지정하면 모양은 그대로인 채 다시 배치한다 (내보낸 코드도 같다)
            if (st != ST_DEFAULT) lv_obj_set_style_translate_y(o, 0, sel);
        }
        for (int p = 0; p < SP_COUNT; p++) {
            const StyleVal& v = w.style[st][p];
            if (!v.set) continue;
            switch (p) {
            case SP_BG_COLOR: lv_obj_set_style_bg_color(o, lv_color_hex((uint32_t)v.v), sel); break;
            case SP_BG_OPA: lv_obj_set_style_bg_opa(o, (lv_opa_t)v.v, sel); break;
            case SP_BORDER_COLOR: lv_obj_set_style_border_color(o, lv_color_hex((uint32_t)v.v), sel); break;
            case SP_BORDER_WIDTH: lv_obj_set_style_border_width(o, v.v, sel); break;
            case SP_RADIUS:
                lv_obj_set_style_radius(o, v.v, sel);
                if (radiusOnIndicator(w.type)) lv_obj_set_style_radius(o, v.v, (lv_style_selector_t)LV_PART_INDICATOR | (lv_style_selector_t)lvState(st));
                break;
            case SP_TEXT_COLOR: lv_obj_set_style_text_color(o, lv_color_hex((uint32_t)v.v), sel); break;
            case SP_OPA: lv_obj_set_style_opa(o, (lv_opa_t)v.v, sel); break;
            case SP_TEXT_OPA: lv_obj_set_style_text_opa(o, (lv_opa_t)v.v, sel); break;
            case SP_LETTER: lv_obj_set_style_text_letter_space(o, v.v, sel); break;
            case SP_LINE: lv_obj_set_style_text_line_space(o, v.v, sel); break;
            case SP_TALIGN: lv_obj_set_style_text_align(o, v.v == 1 ? LV_TEXT_ALIGN_LEFT : v.v == 2 ? LV_TEXT_ALIGN_CENTER : v.v == 3 ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_AUTO, sel); break;
            case SP_DECOR: lv_obj_set_style_text_decor(o, (lv_text_decor_t)((v.v & 1 ? LV_TEXT_DECOR_UNDERLINE : 0) | (v.v & 2 ? LV_TEXT_DECOR_STRIKETHROUGH : 0)), sel); break;
            case SP_IMG_OPA: lv_obj_set_style_image_opa(o, (lv_opa_t)v.v, sel); break;
            case SP_IMG_TINT: lv_obj_set_style_image_recolor(o, lv_color_hex((uint32_t)v.v), sel); break;
            case SP_IMG_TINT_OPA: lv_obj_set_style_image_recolor_opa(o, (lv_opa_t)v.v, sel); break;
            case SP_GRAD_COLOR: lv_obj_set_style_bg_grad_color(o, lv_color_hex((uint32_t)v.v), sel); break;
            case SP_GRAD_DIR: lv_obj_set_style_bg_grad_dir(o, v.v == 1 ? LV_GRAD_DIR_VER : v.v == 2 ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_NONE, sel); break;
            case SP_PAD: lv_obj_set_style_pad_all(o, v.v, sel); break;
            case SP_SHADOW: lv_obj_set_style_shadow_width(o, v.v, sel); break;
            case SP_ARC_COLOR:
                if (styleApplies(p, w.type)) lv_obj_set_style_arc_color(o, lv_color_hex((uint32_t)v.v), sel);
                break;
            case SP_ARC_WIDTH:   // 바탕과 값의 두께를 함께
                if (styleApplies(p, w.type)) {
                    lv_obj_set_style_arc_width(o, v.v, sel);
                    lv_obj_set_style_arc_width(o, v.v, (lv_style_selector_t)LV_PART_INDICATOR | (lv_style_selector_t)lvState(st));
                }
                break;
            }
        }
    }
}

void bindWidget(const Widget& w, lv_obj_t* o) {
    if (w.bind.empty()) return;
    auto it = g_subj.find(w.bind);
    if (it == g_subj.end()) return;
    lv_subject_t* s = &it->second;
    switch (w.type) {
    case WType::Label:
        g_fmts.push_back(std::make_unique<std::string>(bindFormat(w)));
        lv_label_bind_text(o, s, g_fmts.back()->c_str());
        break;
    case WType::Slider: lv_slider_bind_value(o, s); break;
    case WType::Bar: lv_bar_bind_value(o, s); break;
    case WType::Arc: lv_arc_bind_value(o, s); break;
    case WType::Roller: lv_roller_bind_value(o, s); break;
    case WType::Dropdown: lv_dropdown_bind_value(o, s); break;
    case WType::Switch: case WType::Checkbox: lv_obj_bind_checked(o, s); break;
    default: break;
    }
}
}  // namespace

lv_state_t lvState(int s) {
    switch (s) {
    case ST_PRESSED: return LV_STATE_PRESSED;
    case ST_CHECKED: return LV_STATE_CHECKED;
    case ST_FOCUSED: return LV_STATE_FOCUSED;
    case ST_DISABLED: return LV_STATE_DISABLED;
    default: return LV_STATE_DEFAULT;
    }
}

void initSubjects(const Document& d) {
    for (auto& [n, s] : g_subj) lv_subject_deinit(&s);
    g_subj.clear();
    g_fmts.clear();
    for (const Var& v : d.vars) {
        if (v.name.empty() || g_subj.count(v.name)) continue;
        lv_subject_t& s = g_subj[v.name];
        lv_subject_init_int(&s, std::clamp(v.init, std::min(v.minv, v.maxv), std::max(v.minv, v.maxv)));
        lv_subject_set_min_value_int(&s, std::min(v.minv, v.maxv));
        lv_subject_set_max_value_int(&s, std::max(v.minv, v.maxv));
    }
}

// sel < 0: 장치처럼(모달은 닫히고 탭은 처음 탭). sel >= 0: 편집 화면(고른 위젯이 든 모달과 탭을 펼친다)
lv_obj_t* makeScreen(const Document& d, int si, const fontgen::Plan& pl, std::map<int, lv_obj_t*>& objs, int sel) {
    const Screen& s = d.screens[si];
    g_doc = &d;
    lv_obj_t* scr = lv_obj_create(nullptr);
    if (pl.base[si]) lv_obj_set_style_text_font(scr, fontFor(14), 0);
    if (s.bgSet) lv_obj_set_style_bg_color(scr, lv_color_hex((uint32_t)s.bg), 0);
    objs.clear();
    objs[0] = scr;
    for (const Widget& w : s.widgets) {
        auto it = objs.find(w.parent);
        lv_obj_t* o = createObj(w, it != objs.end() ? it->second : scr);
        objs[w.id] = o;
        applyCommon(s, w, o);
    }
    for (const Widget& w : s.widgets) bindWidget(w, objs[w.id]);
    for (const Widget& w : s.widgets) {
        lv_obj_t* o = objs[w.id];
        if (w.type == WType::Tabview) lv_tabview_set_active(o, (uint32_t)std::max(0, sel < 0 ? w.value : shownTab(s, w, sel)), LV_ANIM_OFF);
        if (w.type == WType::Keyboard) {   // 연결: 이름을 고른 입력창, 비면 누른 입력창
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
