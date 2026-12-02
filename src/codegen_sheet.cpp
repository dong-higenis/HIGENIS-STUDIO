// 내보내기: 시트 하나를 C 파일(시트.c, 시트.h)로
#include "codegen_in.h"
#include "image.h"

#include <algorithm>
#include <cstdio>
#include <tuple>

namespace codegen {

namespace {

// 시트 하나를 쓰는 동안 아는 것. 도면 전체의 것은 DocGen과 같은 이름으로 들고 있다
struct SheetWriter {
    const Document& d;
    const fontgen::Plan& plan;
    const std::vector<std::string>& idents;
    const std::string& stamp;
    const char* fmt;
    const bool langs;
    TextTable& texts;
    std::set<int>& fonts;
    bool& usesFx;
    const size_t si;
    const Screen& s;
    const std::string sn;
    std::string where;          // 머리말의 "도면 · 시트 · REV" 줄
    bool usesFont = false;      // 한글 글꼴(ui_font)을 쓰는가
    int afterT = -1;            // 시간이 되면 저절로 넘어갈 시트
    bool after = false;
    std::set<std::tuple<int, int, int>> goes;   // 이동 콜백: 시트, 효과, ms
    std::string c;              // 시트.c 내용

    SheetWriter(DocGen& g, size_t i);
    std::string var(int id) const;
    std::string trRef(const Widget& w, const std::string& literal);
    std::string actFn(const Widget& w, int k) const { return "act_" + var(w.id) + "_" + std::to_string(k + 1); }
    std::string header() const;
    void prologue();
    void callbacks();
    void actions();
    void create();
    void widget(const Widget& w, int num);
    void settings(const Widget& w, const std::string& v);
    void place(const Widget& w, const std::string& v);
    void styles(const Widget& w, const std::string& v);
    void events(const Widget& w, const std::string& v);
    void bindings();
    void links();
};

SheetWriter::SheetWriter(DocGen& g, size_t i)
    : d(g.d), plan(g.plan), idents(g.idents), stamp(g.stamp), fmt(g.fmt), langs(g.langs), texts(g.texts), fonts(g.fonts), usesFx(g.usesFx),
      si(i), s(g.d.screens[i]), sn(g.idents[i]) {
    char b[512];
    snprintf(b, sizeof b, "%02d", (int)si + 1);
    where = " * 도면 " + cmt(d.project) + " · 시트 " + b + " " + cmt(s.name) + " · REV " + g.rev;
}

// 위젯의 C 변수 이름: 시트_위젯 (0은 화면)
std::string SheetWriter::var(int id) const {
    if (id == 0) return "scr";
    const Widget* w = findWidget(s, id);
    if (!w) return "scr";
    std::string n = sanitizeIdent(w->name);
    return sn + "_" + (n.empty() ? "w" + std::to_string(id) : n);
}

// 번역: 글자를 표에서 꺼낸다. 표에는 언어별 글자를 모아 둔다
std::string SheetWriter::trRef(const Widget& w, const std::string& literal) {
    if (!langs || !trSource(w)) return literal;
    const std::string id = "UI_TXT_" + upper(var(w.id));
    std::vector<std::string> row;
    for (size_t li = 0; li < d.langs.size(); li++) {
        Widget tw = w;
        if (li > 0 && li - 1 < w.tr.size() && !w.tr[li - 1].empty()) *trSource(tw) = w.tr[li - 1];
        const bool bound = w.type == WType::Label && !w.bind.empty() && findVar(d, w.bind);   // 묶인 라벨은 틀(%d) 그대로
        row.push_back(bound ? bindFormat(tw) : *trSource(tw));
    }
    bool have = false;
    for (auto& e : texts) have = have || e.first == id;
    if (!have) texts.push_back({id, row});
    return "ui_tr(" + id + ")";
}

// 시트.h: 만드는 함수, 위젯 변수, 사용자가 구현할 콜백
std::string SheetWriter::header() const {
    std::string h;
    h += "/**\n * " + sn + ".h — Higenis Studio에서 내보냄 " + stamp + "\n" + where + "\n */\n";
    h += "#ifndef UI_" + upper(sn) + "_H\n#define UI_" + upper(sn) + "_H\n\n#include \"lvgl.h\"\n\n";
    h += "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
    h += "lv_obj_t * " + sn + "_create(void);\n\n";
    for (auto& w : s.widgets) h += "extern lv_obj_t * " + var(w.id) + ";\n";
    for (auto& w : s.widgets)
        if (w.type == WType::Scale && w.checked) h += "extern lv_obj_t * " + var(w.id) + "_needle; /* lv_scale_set_line_needle_value(" + var(w.id) + ", " + var(w.id) + "_needle, 길이, 값) */\n";

    std::set<std::string> localCb;
    for (auto& w : s.widgets)
        for (auto& e : w.events)
            if (validIdent(e.cb)) localCb.insert(e.cb);
    if (!localCb.empty()) {
        h += "\n/* 이벤트: 아래 콜백은 사용자 코드에서 구현 */\n";
        for (auto& cb : localCb) h += "void " + cb + "(lv_event_t * e);\n";
    }
    h += "\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
    return h;
}

// 시트.c 머리말, #include, 위젯 변수. 이 시트가 무엇을 쓰는지도 여기서 살핀다
void SheetWriter::prologue() {
    char b[512];
    snprintf(b, sizeof b, " · %dx%d %s\n */\n", d.resW, d.resH, fmt);
    c += "/**\n * " + sn + ".c — Higenis Studio에서 내보냄 " + stamp + "\n" + where + b;
    // 이 시트가 한글 글꼴을 쓰는가: 기본 글꼴을 바꿨거나, 글꼴 크기를 지정한 부품이 있거나
    usesFont = plan.base[si];
    for (auto& w : s.widgets)
        for (int st = 0; st < ST_COUNT; st++)
            if (w.style[st][SP_TEXT_FONT].set || w.style[st][SP_FACE].set) {
                int fs, ff;
                resolveFont(s, w, st, fs, ff);
                if (plan.usesFace(ff, fs) || plan.uses(fs)) usesFont = true;
            }
    bool sheetFx = false;
    for (auto& w : s.widgets) if (w.type == WType::Label && w.x2.fx && w.x2.longMode != 2) sheetFx = usesFx = true;
    // 움직임과 저절로 넘어가기도 같은 파일(higenis_fx)을 쓴다
    afterT = s.next.empty() || s.nextMs <= 0 ? -1 : screenByName(d, s.next);
    after = afterT >= 0 && afterT != (int)si;
    for (auto& w : s.widgets)
        for (auto& m : w.motions) if (motionApplies(m.kind, w.type)) sheetFx = usesFx = true;
    if (after) sheetFx = usesFx = true;
    c += "#include \"" + sn + ".h\"\n";
    if (!d.colors.empty()) c += "#include \"ui_colors.h\"\n";
    if (langs) c += "#include \"ui_lang.h\"\n";
    bool sheetVars = false;
    for (auto& w : s.widgets) {
        if (!w.bind.empty() && findVar(d, w.bind)) sheetVars = true;
        for (auto& e : w.events) if (actOnVar(e.act) && findVar(d, e.var)) sheetVars = true;
    }
    if (sheetVars) c += "#include \"ui_vars.h\"\n";
    if (usesFont) c += "#include \"ui_font.h\"\n";
    if (sheetFx) c += "#include \"higenis_fx.h\"\n";
    c += "\n";
    std::set<int> targets;
    for (auto& w : s.widgets)
        for (auto& e : w.events) {
            const int t = e.go.empty() ? -1 : screenByName(d, e.go);
            if (t >= 0 && t != (int)si) { targets.insert(t); goes.insert({t, e.anim, e.anim == TR_NONE ? 0 : e.animMs}); }
        }
    for (int t : targets) c += "#include \"" + idents[t] + ".h\"\n";
    if (after && !targets.count(afterT)) c += "#include \"" + idents[afterT] + ".h\"\n";
    if (!targets.empty() || after) c += "\n";
    for (auto& w : s.widgets) c += "lv_obj_t * " + var(w.id) + ";\n";
    for (auto& w : s.widgets)
        if (w.type == WType::Scale && w.checked) c += "lv_obj_t * " + var(w.id) + "_needle;\n";
}

// 시트.c 위쪽의 static 콜백: 키보드, 시트 이동, 저절로 넘어가기, 코드 없이 하는 동작, 모달
void SheetWriter::callbacks() {
    bool kbLink = false, kbAuto = false;
    for (auto& w : s.widgets)
        if (w.type == WType::Keyboard) (w.checked ? kbAuto : kbLink) = true;
    if (kbLink)
        c += "\n/* 키보드: 입력창을 누르면 그 입력창에 붙는다 */\n"
             "static void kb_link_cb(lv_event_t * e)\n{\n"
             "    lv_obj_t * kb = lv_event_get_user_data(e);\n"
             "    if (lv_event_get_code(e) == LV_EVENT_FOCUSED) lv_keyboard_set_textarea(kb, lv_event_get_target(e));\n}\n";
    if (kbAuto)
        c += "\n/* 키보드: 입력창을 누를 때만 나타나고, 끝나면(확인·취소·다른 곳) 숨는다 */\n"
             "static void kb_auto_cb(lv_event_t * e)\n{\n"
             "    lv_obj_t * kb = lv_event_get_user_data(e);\n"
             "    lv_event_code_t code = lv_event_get_code(e);\n"
             "    if (code == LV_EVENT_FOCUSED) {\n"
             "        lv_keyboard_set_textarea(kb, lv_event_get_target(e));\n"
             "        lv_obj_remove_flag(kb, LV_OBJ_FLAG_HIDDEN);\n"
             "        lv_obj_move_foreground(kb);\n"
             "    } else if (code == LV_EVENT_DEFOCUSED || code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {\n"
             "        lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);\n"
             "    }\n}\n";
    for (auto& [t, anim, ms] : goes) {
        c += "\nstatic void " + goFn(idents[t], anim, ms) + "(lv_event_t * e)\n{\n    LV_UNUSED(e);\n    lv_screen_load_anim(" + idents[t] + "_create(), " +
             transLv(anim) + ", " + std::to_string(ms) + ", 0, true); /* 새로 만들고 지금 화면은 지운다";
        c += anim == TR_NONE ? " */\n}\n" : std::string(" · ") + transKo(anim) + " */\n}\n";
    }
    if (after) {
        const int ams = s.nextAnim == TR_NONE ? 0 : s.nextAnimMs;
        c += "\nstatic void after_to_" + idents[afterT] + "(void)\n{\n    lv_screen_load_anim(" + idents[afterT] + "_create(), " + transLv(s.nextAnim) + ", " +
             std::to_string(ams) + ", 0, true);\n}\n";
    }
    actions();
    bool outside = false;
    for (auto& w : s.widgets) outside = outside || (w.type == WType::Modal && w.checked);
    if (outside)
        c += "\n/* 모달: 어두운 곳을 누르면 닫는다(안의 판을 누른 것은 판에서 끝난다) */\n"
             "static void modal_outside_cb(lv_event_t * e)\n{\n"
             "    lv_obj_t * t = lv_event_get_target(e);\n"
             "    if (t == lv_event_get_current_target(e)) lv_obj_add_flag(t, LV_OBJ_FLAG_HIDDEN);\n}\n";
}

// 코드 없이 하는 동작: 위젯을 바꾸는 것은 작은 콜백으로
void SheetWriter::actions() {
    for (auto& w : s.widgets)
        for (int k = 0; k < (int)w.events.size(); k++) {
            const EventBind& e = w.events[k];
            if (e.act == ACT_NONE || actOnVar(e.act)) continue;
            const Widget* tw = findWidget(s, e.target);
            if (!tw) continue;
            const std::string t = var(tw->id), n = std::to_string(e.val);
            std::string body;
            bool changed = false;
            switch (e.act) {
            case ACT_SHOW:
                body = "    lv_obj_remove_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n";
                if (tw->type == WType::Modal) body += "    lv_obj_move_foreground(" + t + "); /* 모달은 맨 위에 */\n";
                break;
            case ACT_HIDE: body = "    lv_obj_add_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n"; break;
            case ACT_TOGGLE_SHOW:   // LVGL 9.1부터 있는 함수만
                body = "    if (lv_obj_has_flag(" + t + ", LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n    else lv_obj_add_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n";
                break;
            case ACT_CHECK: body = "    lv_obj_add_state(" + t + ", LV_STATE_CHECKED);\n"; changed = true; break;
            case ACT_UNCHECK: body = "    lv_obj_remove_state(" + t + ", LV_STATE_CHECKED);\n"; changed = true; break;
            case ACT_TOGGLE_CHECK:
                body = "    if (lv_obj_has_state(" + t + ", LV_STATE_CHECKED)) lv_obj_remove_state(" + t + ", LV_STATE_CHECKED);\n    else lv_obj_add_state(" + t + ", LV_STATE_CHECKED);\n";
                changed = true;
                break;
            case ACT_SET_VALUE: case ACT_ADD_VALUE: {
                const bool add = e.act == ACT_ADD_VALUE;
                switch (tw->type) {
                case WType::Slider: body = "    lv_slider_set_value(" + t + ", " + (add ? "lv_slider_get_value(" + t + ") + " + n : n) + ", LV_ANIM_ON);\n"; changed = true; break;
                case WType::Bar: body = "    lv_bar_set_value(" + t + ", " + (add ? "lv_bar_get_value(" + t + ") + " + n : n) + ", LV_ANIM_ON);\n"; break;
                case WType::Arc: body = "    lv_arc_set_value(" + t + ", " + (add ? "lv_arc_get_value(" + t + ") + " + n : n) + ");\n"; changed = true; break;
                case WType::Roller: case WType::Dropdown: {
                    const std::string w2 = tw->type == WType::Roller ? "roller" : "dropdown";
                    body = "    int32_t n = (int32_t)lv_" + w2 + "_get_option_count(" + t + ");\n";
                    body += "    int32_t v = " + (add ? "(int32_t)lv_" + w2 + "_get_selected(" + t + ") + " + n : n) + ";\n";
                    body += "    v = LV_CLAMP(0, v, n - 1);\n";
                    body += tw->type == WType::Roller ? "    lv_roller_set_selected(" + t + ", (uint32_t)v, LV_ANIM_ON);\n" : "    lv_dropdown_set_selected(" + t + ", (uint32_t)v);\n";
                    changed = true;
                    break;
                }
                default: break;
                }
                break;
            }
            default: break;
            }
            if (body.empty()) continue;
            if (changed) body += "    lv_obj_send_event(" + t + ", LV_EVENT_VALUE_CHANGED, NULL); /* 묶인 변수와 이벤트도 따라오게 */\n";
            c += "\nstatic void " + actFn(w, k) + "(lv_event_t * e)\n{\n    LV_UNUSED(e); /* " + cmt(w.name) + " " + eventKo(e.code) + " → " + actKo(e.act) + " " + cmt(tw->name) + " */\n" + body + "}\n";
        }
}

// 시트_create(): 화면을 만들고 위젯을 차례로 만든 뒤 묶기와 연결
void SheetWriter::create() {
    char b[512];
    c += "\nlv_obj_t * " + sn + "_create(void)\n{\n";
    if (usesFont) c += "    ui_font_init();\n\n";
    if (langs) c += "    ui_lang_screen(" + sn + "_create); /* 언어를 바꾸면 이 화면을 다시 만든다 */\n";
    c += "    lv_obj_t * scr = lv_obj_create(NULL);\n";
    if (plan.base[si]) c += "    lv_obj_set_style_text_font(scr, &ui_font_14, 0);\n";
    if (s.bgSet) c += "    lv_obj_set_style_bg_color(scr, lv_color_hex(" + col(s.bg) + "), 0);\n";

    int num = 0;
    for (auto& w : s.widgets) {
        widget(w, ++num);
    }
    bindings();
    links();
    if (after) {
        snprintf(b, sizeof b, "\n    higenis_after(scr, %d, after_to_%s); /* %.1f초 뒤 다음 시트로 */\n", s.nextMs, idents[afterT].c_str(), s.nextMs / 1000.0);
        c += b;
    }
    c += "\n    return scr;\n}\n";
}

// 위젯 하나: 만들기, 형식마다 다른 설정, 크기와 자리, 스타일, 이벤트와 움직임
void SheetWriter::widget(const Widget& w, int num) {
    char b[512];
    const TypeInfo& ti = typeInfo(w.type);
    const std::string v = var(w.id);
    snprintf(b, sizeof b, "\n    /* %02d %s · %s */\n", num, cmt(w.name).c_str(), ti.key);
    c += b;
    if (w.type == WType::TabPage) c += "    " + v + " = lv_tabview_add_tab(" + var(w.parent) + ", " + trRef(w, cstr(w.text)) + ");\n";
    else c += "    " + v + " = " + ti.creator + "(" + var(w.parent) + ");\n";
    settings(w, v);
    place(w, v);
    styles(w, v);
    events(w, v);
}

// 형식마다 다른 설정
void SheetWriter::settings(const Widget& w, const std::string& v) {
    switch (w.type) {
    case WType::Tabview:
        if (w.x2.tabPos >= 4) c += "    lv_obj_add_flag(lv_tabview_get_tab_bar(" + v + "), LV_OBJ_FLAG_HIDDEN); /* 탭 바 없이 밀어서 넘기기 */\n";
        else {
            static const char* pos[] = {"TOP", "BOTTOM", "LEFT", "RIGHT"};
            if (w.x2.tabPos) c += std::string("    lv_tabview_set_tab_bar_position(") + v + ", LV_DIR_" + pos[std::clamp(w.x2.tabPos, 0, 3)] + ");\n";
            c += "    lv_tabview_set_tab_bar_size(" + v + ", " + std::to_string(w.x2.tabSize) + ");\n";
        }
        break;
    case WType::Modal:
        c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_HIDDEN); /* 닫힌 채로 시작: 이벤트의 보이기로 연다 */\n";
        if (w.checked) c += "    lv_obj_add_event_cb(" + v + ", modal_outside_cb, LV_EVENT_CLICKED, NULL);\n";
        break;
    case WType::Label: {
        c += "    lv_label_set_text(" + v + ", " + trRef(w, cstr(w.text)) + ");\n";
        static const char* lm[] = {"WRAP", "DOT", "SCROLL_CIRCULAR", "CLIP"};
        if (w.x2.longMode) c += "    lv_label_set_long_mode(" + v + ", LV_LABEL_LONG_" + lm[w.x2.longMode & 3] + ");\n";
        if (w.x2.fx && w.x2.longMode != 2) {
            static const char* kind[] = {"", "그림자", "외곽선", "번짐"};
            c += "    higenis_fx(" + v + ", " + std::to_string(w.x2.fx) + ", " + std::to_string(w.x2.fxSize) + ", " + std::to_string(w.x2.fxDx) + ", " + std::to_string(w.x2.fxDy) + ", " + col(w.x2.fxColor) + ", " +
                 std::to_string(w.x2.fxOpa) + "); /* " + kind[w.x2.fx & 3] + " */\n";
        }
        break;
    }
    case WType::Button:
        c += "    {\n        lv_obj_t * label = lv_label_create(" + v + ");\n";
        c += "        lv_label_set_text(label, " + trRef(w, cstr(w.text)) + ");\n        lv_obj_center(label);\n    }\n";
        break;
    case WType::Switch:
        if (w.checked) c += "    lv_obj_add_state(" + v + ", LV_STATE_CHECKED);\n";
        break;
    case WType::Checkbox:
        c += "    lv_checkbox_set_text(" + v + ", " + trRef(w, cstr(w.text)) + ");\n";
        if (w.checked) c += "    lv_obj_add_state(" + v + ", LV_STATE_CHECKED);\n";
        break;
    case WType::Slider:
        c += "    lv_slider_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_slider_set_value(" + v + ", " + std::to_string(w.value) + ", LV_ANIM_OFF);\n";
        break;
    case WType::Bar:
        c += "    lv_bar_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_bar_set_value(" + v + ", " + std::to_string(w.value) + ", LV_ANIM_OFF);\n";
        break;
    case WType::Arc:
        c += "    lv_arc_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_arc_set_value(" + v + ", " + std::to_string(w.value) + ");\n";
        if (w.checked) {
            c += "    lv_obj_remove_style(" + v + ", NULL, LV_PART_KNOB); /* 게이지: 손잡이 없음 */\n";
            c += "    lv_obj_remove_flag(" + v + ", LV_OBJ_FLAG_CLICKABLE);\n";
        }
        break;
    case WType::Dropdown: c += "    lv_dropdown_set_options(" + v + ", " + trRef(w, cstr(w.text2)) + ");\n"; break;
    case WType::Roller:
        c += "    lv_roller_set_options(" + v + ", " + trRef(w, cstr(w.text2)) + ", LV_ROLLER_MODE_NORMAL);\n";
        if (w.value > 0) c += "    lv_roller_set_selected(" + v + ", " + std::to_string(w.value) + ", LV_ANIM_OFF);\n";
        break;
    case WType::Textarea:
        if (w.checked) c += "    lv_textarea_set_one_line(" + v + ", true);\n";
        if (!w.text2.empty()) c += "    lv_textarea_set_placeholder_text(" + v + ", " + trRef(w, cstr(w.text2)) + ");\n";
        if (!w.text.empty()) c += "    lv_textarea_set_text(" + v + ", " + cstr(w.text) + ");\n";
        break;
    case WType::Keyboard:
        if (w.value == 1) c += "    lv_keyboard_set_mode(" + v + ", LV_KEYBOARD_MODE_NUMBER);\n";
        c += "    lv_keyboard_set_textarea(" + v + ", NULL); /* 연결은 아래에서 */\n";
        if (w.checked) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_HIDDEN); /* 입력창을 누르면 나타난다 */\n";
        break;
    case WType::Qrcode:
        c += "    lv_qrcode_set_size(" + v + ", " + std::to_string(std::max(8, std::min(w.w, w.h))) + ");\n";
        c += "    lv_qrcode_set_dark_color(" + v + ", lv_color_hex(" + col(w.color) + "));\n";
        c += "    lv_qrcode_set_light_color(" + v + ", lv_color_white());\n";
        c += "    lv_qrcode_update(" + v + ", " + cstr(w.text.empty() ? std::string(" ") : w.text) + ", " + std::to_string(std::max<size_t>(1, w.text.size())) + ");\n";
        break;
    case WType::Scale:
        c += "    lv_scale_set_mode(" + v + ", LV_SCALE_MODE_ROUND_INNER);\n";
        c += "    lv_scale_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_scale_set_total_tick_count(" + v + ", 21);\n    lv_scale_set_major_tick_every(" + v + ", 5);\n";
        c += "    lv_scale_set_label_show(" + v + ", true);\n";
        c += "    lv_scale_set_angle_range(" + v + ", 270);\n    lv_scale_set_rotation(" + v + ", 135);\n";
        if (w.checked) {
            const std::string n = v + "_needle";
            c += "    " + n + " = lv_line_create(" + v + ");\n";
            c += "    lv_obj_set_style_line_width(" + n + ", 4, 0);\n";
            c += "    lv_obj_set_style_line_color(" + n + ", lv_color_hex(" + col(w.color) + "), 0);\n";
            c += "    lv_obj_set_style_line_rounded(" + n + ", true, 0);\n";
            c += "    lv_scale_set_line_needle_value(" + v + ", " + n + ", " + std::to_string(std::max(8, std::min(w.w, w.h) / 2 - 18)) + ", " +
                 std::to_string(std::clamp(w.value, std::min(w.minv, w.maxv), std::max(w.minv, w.maxv))) + ");\n";
        }
        break;
    case WType::Chart: {
        const std::vector<int> pts = chartPoints(w.text2);
        if (w.value == 1) c += "    lv_chart_set_type(" + v + ", LV_CHART_TYPE_BAR);\n";
        c += "    lv_chart_set_point_count(" + v + ", " + std::to_string(std::max<size_t>(1, pts.size())) + ");\n";
        c += "#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 3\n";
        c += "    lv_chart_set_range(" + v + ", LV_CHART_AXIS_PRIMARY_Y, " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n#else\n";
        c += "    lv_chart_set_axis_range(" + v + ", LV_CHART_AXIS_PRIMARY_Y, " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n#endif\n";
        c += "    {\n        lv_chart_series_t * ser = lv_chart_add_series(" + v + ", lv_color_hex(" + col(w.color) + "), LV_CHART_AXIS_PRIMARY_Y);\n";
        if (!pts.empty()) {
            std::string arr;
            for (int p : pts) arr += (arr.empty() ? "" : ", ") + std::to_string(p);
            c += "        static const int32_t vals[] = {" + arr + "};\n";
            c += "        for (uint32_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) lv_chart_set_next_value(" + v + ", ser, vals[i]);\n";
        }
        c += "    }\n";
        break;
    }
    case WType::Led:
        c += "    lv_led_set_color(" + v + ", lv_color_hex(" + col(w.color) + "));\n";
        c += std::string("    ") + (w.checked ? "lv_led_on(" : "lv_led_off(") + v + ");\n";
        break;
    case WType::Image:
        if (const auto* as = image::find(d, w.text)) {
            (void)as;
            const std::string id = image::ident(d, w);
            if (image::onSd(w)) c += "    lv_image_set_src(" + v + ", " + cstr("S:" + image::sdPath(d, w)) + "); /* SD 카드 */\n";
            else c += "    LV_IMAGE_DECLARE(" + id + ");\n    lv_image_set_src(" + v + ", &" + id + ");\n";
        } else if (image::onSd(w) && !w.text2.empty()) {
            c += "    lv_image_set_src(" + v + ", " + cstr("S:" + image::sdPath(d, w)) + "); /* SD 카드에 이미 있는 파일 */\n";
        } else if (validIdent(w.text)) {
            c += "    LV_IMAGE_DECLARE(" + w.text + ");\n";
            c += "    lv_image_set_src(" + v + ", &" + w.text + ");\n";
        } else {
            c += "    /* TODO: lv_image_set_src(" + v + ", &이미지_소스); */\n";
        }
        break;
    default: break;
    }
}

// 크기, 자리, 배치, 숨김
void SheetWriter::place(const Widget& w, const std::string& v) {
    if (w.type == WType::Modal) c += "    lv_obj_set_size(" + v + ", LV_PCT(100), LV_PCT(100)); /* 화면 전체 */\n";
    else if (w.type == WType::TabPage) {}   // 탭 뷰가 크기와 자리를 정한다
    else if (w.autoSize) c += "    lv_obj_set_size(" + v + ", LV_SIZE_CONTENT, LV_SIZE_CONTENT);\n";
    else c += "    lv_obj_set_size(" + v + ", " + std::to_string(w.w) + ", " + std::to_string(w.h) + ");\n";
    if (w.type == WType::Modal || w.type == WType::TabPage) {
    } else if (flexParentOf(s, w)) {   // 배치가 자리를 정한다
        if (w.x2.grow) c += "    lv_obj_set_flex_grow(" + v + ", " + std::to_string(w.x2.grow) + ");\n";
    } else if (w.align == 0 && w.type != WType::Keyboard) c += "    lv_obj_set_pos(" + v + ", " + std::to_string(w.x) + ", " + std::to_string(w.y) + ");\n";
    // 키보드는 만들 때 LVGL이 아래 가운데로 정렬해 둔다. set_pos는 그 기준을 그대로 두어 화면 밖으로 밀리므로 기준을 함께 준다
    else c += "    lv_obj_align(" + v + ", " + alignLv(w.align) + ", " + std::to_string(w.x) + ", " + std::to_string(w.y) + ");\n";
    if (w.type == WType::Container && w.x2.flex) {
        static const char* flow[] = {"ROW", "ROW", "COLUMN", "ROW_WRAP", "COLUMN_WRAP"};
        static const char* mainA[] = {"START", "CENTER", "END", "SPACE_BETWEEN", "SPACE_EVENLY", "SPACE_AROUND"};
        static const char* crossA[] = {"START", "CENTER", "END"};
        const std::string cr = std::string("LV_FLEX_ALIGN_") + crossA[std::clamp(w.x2.flexCross, 0, 2)];
        c += std::string("    lv_obj_set_flex_flow(") + v + ", LV_FLEX_FLOW_" + flow[std::clamp(w.x2.flex, 0, 4)] + ");\n";
        c += "    lv_obj_set_flex_align(" + v + ", LV_FLEX_ALIGN_" + mainA[std::clamp(w.x2.flexMain, 0, 5)] + ", " + cr + ", " + cr + ");\n";
        c += "    lv_obj_set_style_pad_row(" + v + ", " + std::to_string(w.x2.flexGap) + ", 0);\n";
        c += "    lv_obj_set_style_pad_column(" + v + ", " + std::to_string(w.x2.flexGap) + ", 0);\n";
    }
    if (w.hidden) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_HIDDEN);\n";
    if (wantsClick(w)) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_CLICKABLE);\n";
    if (w.type == WType::Image) c += "    lv_obj_set_style_border_post(" + v + ", true, 0); /* 테두리를 그림 위에 */\n";
}

// 상태별 스타일
void SheetWriter::styles(const Widget& w, const std::string& v) {
    for (int st = 0; st < ST_COUNT; st++) {
        std::string sel = st == ST_DEFAULT ? "0" : stateLv(st);   // LV_PART_MAIN == 0
        const std::string indSel = st == ST_DEFAULT ? std::string("LV_PART_INDICATOR") : std::string("(lv_style_selector_t)LV_PART_INDICATOR | (lv_style_selector_t)") + stateLv(st);
        if (w.style[st][SP_TEXT_FONT].set || w.style[st][SP_FACE].set) {
            int fs, ff;
            resolveFont(s, w, st, fs, ff);
            fonts.insert(fs);
            c += "    lv_obj_set_style_text_font(" + v + ", &" + fontRef(plan, fs, ff) + ", " + sel + ");\n";
            if (st != ST_DEFAULT) c += "    lv_obj_set_style_translate_y(" + v + ", 0, " + sel + "); /* 글꼴이 바뀔 때 글자를 다시 배치하게 한다 */\n";
        }
        for (int p = 0; p < SP_COUNT; p++) {
            const StyleVal& sv = w.style[st][p];
            if (!sv.set) continue;
            const std::string pre = "    lv_obj_set_style_";
            switch (p) {
            case SP_BG_COLOR: c += pre + "bg_color(" + v + ", lv_color_hex(" + col(sv.v) + "), " + sel + ");\n"; break;
            case SP_BG_OPA: c += pre + "bg_opa(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_BORDER_COLOR: c += pre + "border_color(" + v + ", lv_color_hex(" + col(sv.v) + "), " + sel + ");\n"; break;
            case SP_BORDER_WIDTH: c += pre + "border_width(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_RADIUS:
                c += pre + "radius(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n";
                if (radiusOnIndicator(w.type)) c += pre + "radius(" + v + ", " + std::to_string(sv.v) + ", " + indSel + ");\n";
                break;
            case SP_TEXT_COLOR: c += pre + "text_color(" + v + ", lv_color_hex(" + col(sv.v) + "), " + sel + ");\n"; break;
            case SP_OPA: c += pre + "opa(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_TEXT_OPA: c += pre + "text_opa(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_LETTER: c += pre + "text_letter_space(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_LINE: c += pre + "text_line_space(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_TALIGN: {
                static const char* al[] = {"AUTO", "LEFT", "CENTER", "RIGHT"};
                c += pre + "text_align(" + v + ", LV_TEXT_ALIGN_" + al[sv.v & 3] + ", " + sel + ");\n";
                break;
            }
            case SP_DECOR: {
                static const char* dc[] = {"LV_TEXT_DECOR_NONE", "LV_TEXT_DECOR_UNDERLINE", "LV_TEXT_DECOR_STRIKETHROUGH", "(lv_text_decor_t)(LV_TEXT_DECOR_UNDERLINE | LV_TEXT_DECOR_STRIKETHROUGH)"};
                c += pre + "text_decor(" + v + ", " + dc[sv.v & 3] + ", " + sel + ");\n";
                break;
            }
            case SP_IMG_OPA: c += pre + "image_opa(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_IMG_TINT: c += pre + "image_recolor(" + v + ", lv_color_hex(" + col(sv.v) + "), " + sel + ");\n"; break;
            case SP_IMG_TINT_OPA: c += pre + "image_recolor_opa(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_GRAD_COLOR: c += pre + "bg_grad_color(" + v + ", lv_color_hex(" + col(sv.v) + "), " + sel + ");\n"; break;
            case SP_GRAD_DIR: c += pre + "bg_grad_dir(" + v + ", " + (sv.v == 1 ? "LV_GRAD_DIR_VER" : sv.v == 2 ? "LV_GRAD_DIR_HOR" : "LV_GRAD_DIR_NONE") + ", " + sel + ");\n"; break;
            case SP_PAD: c += pre + "pad_all(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            case SP_ARC_COLOR: if (styleApplies(p, w.type)) c += pre + "arc_color(" + v + ", lv_color_hex(" + col(sv.v) + "), " + sel + ");\n"; break;
            case SP_ARC_WIDTH:
                if (styleApplies(p, w.type)) {
                    c += pre + "arc_width(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n";
                    c += pre + "arc_width(" + v + ", " + std::to_string(sv.v) + ", " + indSel + ");\n";
                }
                break;
            case SP_SHADOW: c += pre + "shadow_width(" + v + ", " + std::to_string(sv.v) + ", " + sel + ");\n"; break;
            }
        }
    }
}

// 이벤트 콜백과 움직임
void SheetWriter::events(const Widget& w, const std::string& v) {
    char b[512];
    for (int k = 0; k < (int)w.events.size(); k++) {
        const EventBind& e = w.events[k];
        if (validIdent(e.cb)) {
            c += "    lv_obj_add_event_cb(" + v + ", " + e.cb + ", " + eventLv(e.code) + ", NULL);\n";
        }
        if (actOnVar(e.act) && findVar(d, e.var)) {
            const std::string sv = "&" + varIdent(e.var);
            if (e.act == ACT_VAR_SET) c += "    lv_obj_add_subject_set_int_event(" + v + ", " + sv + ", " + eventLv(e.code) + ", " + std::to_string(e.val) + ");\n";
            if (e.act == ACT_VAR_ADD) c += "    lv_obj_add_subject_increment_event(" + v + ", " + sv + ", " + eventLv(e.code) + ", " + std::to_string(e.val) + ");\n";
            if (e.act == ACT_VAR_TOGGLE) c += "    lv_obj_add_subject_toggle_event(" + v + ", " + sv + ", " + eventLv(e.code) + ");\n";
        } else if (e.act != ACT_NONE && findWidget(s, e.target)) {
            c += "    lv_obj_add_event_cb(" + v + ", " + actFn(w, k) + ", " + eventLv(e.code) + ", NULL);\n";
        }
        const int t = e.go.empty() ? -1 : screenByName(d, e.go);
        if (t >= 0 && t != (int)si)
            c += "    lv_obj_add_event_cb(" + v + ", " + goFn(idents[t], e.anim, e.anim == TR_NONE ? 0 : e.animMs) + ", " + eventLv(e.code) + ", NULL);\n";
    }
    for (auto& m : w.motions) {
        if (!motionApplies(m.kind, w.type)) continue;
        const MotionInfo& mi = motionInfo(m.kind);
        snprintf(b, sizeof b, "    higenis_motion(%s, %s, %d, %d, %s, %s, %d, %d); /* %s",
                 v.c_str(), mi.macro, m.delay, m.dur, motionEaseMacro(m.ease), motionDirMacro(m.dir), m.amount, m.repeat ? 1 : 0, mi.ko);
        c += b;
        if (mi.usesDir) c += std::string(" ") + motionDirKo(m.kind, m.dir);
        c += m.repeat ? " · 되풀이 */\n" : " */\n";
    }
}

// 변수에 묶기
void SheetWriter::bindings() {
    std::string bc;
    for (auto& w : s.widgets) {
        if (w.bind.empty() || !findVar(d, w.bind)) continue;
        const std::string v = var(w.id), sv = "&" + varIdent(w.bind);
        switch (w.type) {
        case WType::Label: bc += "    lv_label_bind_text(" + v + ", " + sv + ", " + trRef(w, cstr(bindFormat(w))) + ");\n"; break;
        case WType::Slider: bc += "    lv_slider_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Bar: bc += "    lv_bar_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Arc: bc += "    lv_arc_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Roller: bc += "    lv_roller_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Dropdown: bc += "    lv_dropdown_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Switch: case WType::Checkbox: bc += "    lv_obj_bind_checked(" + v + ", " + sv + ");\n"; break;
        default: break;
        }
    }
    if (!bc.empty()) c += "\n    /* 변수에 묶기: 변수 값이 바뀌면 위젯도, 위젯을 움직이면 변수도 바뀐다 */\n" + bc;
}

// 처음 열릴 탭, 모달은 맨 위, 키보드와 입력창 연결
void SheetWriter::links() {
    std::string tc;
    for (auto& w : s.widgets) {
        if (w.type == WType::Tabview && w.value > 0) tc += "    lv_tabview_set_active(" + var(w.id) + ", " + std::to_string(w.value) + ", LV_ANIM_OFF); /* 처음 열릴 탭 */\n";
        if (w.type == WType::Modal) tc += "    lv_obj_move_foreground(" + var(w.id) + "); /* 모달은 늘 맨 위 */\n";
        if (w.type == WType::Keyboard) {
            for (auto& t : s.widgets) {
                if (t.type != WType::Textarea || (!w.text.empty() && t.name != w.text)) continue;
                if (!w.text.empty()) tc += "    lv_keyboard_set_textarea(" + var(w.id) + ", " + var(t.id) + ");\n";
                tc += "    lv_obj_add_event_cb(" + var(t.id) + ", " + (w.checked ? "kb_auto_cb" : "kb_link_cb") + ", LV_EVENT_ALL, " + var(w.id) + ");\n";
            }
        }
    }
    if (!tc.empty()) c += "\n" + tc;
}

}  // namespace

void generateSheet(DocGen& g, size_t si, std::vector<GenFile>& files) {
    SheetWriter sw(g, si);
    const std::string h = sw.header();
    sw.prologue();
    sw.callbacks();
    sw.create();
    files.push_back({sw.sn + ".c", sw.c});
    files.push_back({sw.sn + ".h", h});
}

}  // namespace codegen
