// 내보내기: 시트 하나를 C 파일(시트.c, 시트.h)로
#include "codegen_in.h"
#include "expr.h"
#include "image.h"

#include <algorithm>
#include <cstdio>
#include <tuple>

namespace codegen {

namespace {

// 이 위젯의 바인딩이 higenis_widgets의 도우미를 쓰는가(범위·선택지·색, 실수 아크·바, 텍스트 영역)
bool bindNeedsWg(const Document& d, const Widget& w) {
    const Var* mn = findVar(d, w.bindMin);
    const Var* mx = findVar(d, w.bindMax);
    if (rangeBindable(w.type) && ((mn && mn->kind == VK_INT) || (mx && mx->kind == VK_INT))) return true;
    const Var* op = findVar(d, w.bindOpts);
    if (optsBindable(w.type) && op && op->kind == VK_STRING) return true;
    const Var* co = findVar(d, w.bindColor);
    if (co && co->kind == VK_COLOR) return true;
    const Var* bv = findVar(d, w.bind);
    if (!bv) return false;
    return (bv->kind == VK_FLOAT && (w.type == WType::Bar || w.type == WType::Arc)) || (w.type == WType::Textarea && bv->kind == VK_STRING);
}

// 변수 동작을 C로. 비면 LVGL의 lv_obj_add_subject_*_event 한 줄로 되는 것(정수·논리변수에 그냥 숫자)
std::string varActBody(const Document& d, const EventBind& e) {
    const Var* v = findVar(d, e.var);
    if (!v) return "";
    const std::string sv = "&" + varIdent(v->name);
    int n = 0;
    const bool plain = e.expr.empty() || expr::plainInt(e.expr, n);
    if ((v->kind == VK_INT || v->kind == VK_BOOL) && (plain || e.act == ACT_VAR_TOGGLE)) return "";
    auto cvar = [&](const std::string& name) {
        const Var* x = findVar(d, name);
        return std::string(x && x->kind == VK_FLOAT ? "lv_subject_get_float(&" : "lv_subject_get_int(&") + varIdent(name) + ")";
    };
    std::string err;
    const bool ok = e.expr.empty() || !varNumeric(v->kind) || expr::check(e.expr, varLookup(d), err);
    if (!ok) return "    /* 식을 읽을 수 없음: " + cmt(err) + " */\n";
    const std::string x = e.expr.empty() ? std::to_string(e.val) : varNumeric(v->kind) ? expr::toC(e.expr, varLookup(d), cvar) : std::string();
    char b[160];
    switch (v->kind) {
    case VK_FLOAT:
        if (e.act == ACT_VAR_SET) return "    lv_subject_set_float(" + sv + ", (float)(" + x + "));\n";
        if (e.act == ACT_VAR_ADD) return "    lv_subject_set_float(" + sv + ", lv_subject_get_float(" + sv + ") + (float)(" + x + "));\n";
        return "";
    case VK_STRING: return e.act == ACT_VAR_SET ? "    UI_SET_STRING(" + sv + ", " + cstr(unescNl(e.expr)) + ");\n" : "";
    case VK_COLOR:
        if (e.act != ACT_VAR_SET) return "";
        snprintf(b, sizeof b, "    lv_subject_set_color(%s, lv_color_hex(0x%06X));\n", sv.c_str(), e.val & 0xFFFFFF);
        return b;
    default:
        if (e.act == ACT_VAR_SET) return "    lv_subject_set_int(" + sv + ", (int32_t)(" + x + "));\n";
        if (e.act == ACT_VAR_ADD) return "    lv_subject_set_int(" + sv + ", lv_subject_get_int(" + sv + ") + (int32_t)(" + x + "));\n";
        return "";
    }
}

// 자리·크기 하나: px 또는 부모 콘텐츠 영역의 %
std::string coord(int pct, int pv, int px) { return pct ? "LV_PCT(" + std::to_string(pv) + ")" : std::to_string(px); }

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
    bool& usesWg;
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
    std::string parentRef(const Widget& w) const;
    std::string trRef(const Widget& w, const std::string& literal);
    void moreSettings(const Widget& w, const std::string& v);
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
    : d(g.d), plan(g.plan), idents(g.idents), stamp(g.stamp), fmt(g.fmt), langs(g.langs), texts(g.texts), fonts(g.fonts), usesFx(g.usesFx), usesWg(g.usesWg),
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

// 자식을 놓을 객체: 창은 내용 칸
std::string SheetWriter::parentRef(const Widget& w) const {
    const Widget* p = findWidget(s, w.parent);
    return p && p->type == WType::Win ? "higenis_win_content(" + var(p->id) + ")" : var(w.parent);
}

// 번역: 글자를 표에서 꺼낸다. 표에는 언어별 글자를 모아 둔다
std::string SheetWriter::trRef(const Widget& w, const std::string& literal) {
    if (!langs || !trSource(w)) return literal;
    const std::string id = "UI_TXT_" + upper(var(w.id));
    std::vector<std::string> row;
    for (size_t li = 0; li < d.langs.size(); li++) {
        Widget tw = w;
        if (li > 0 && li - 1 < w.tr.size() && !w.tr[li - 1].empty()) *trSource(tw) = w.tr[li - 1];
        const bool bound = w.type == WType::Label && !w.bind.empty() && findVar(d, w.bind);   // 바인딩한 라벨은 틀(%d) 그대로
        row.push_back(bound ? bindFormatFor(d, tw) : *trSource(tw));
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
        if (w.type == WType::Scale && w.checked && w.x2.sclMode < 2) h += "extern lv_obj_t * " + var(w.id) + "_needle; /* lv_scale_set_line_needle_value(" + var(w.id) + ", " + var(w.id) + "_needle, 길이, 값) */\n";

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
        for (const auto& i : w.style.items)
            if (StyleSet::propOf(i.key) == SP_TEXT_FONT || StyleSet::propOf(i.key) == SP_FACE) {
                int fs, ff;
                resolveFont(s, w, StyleSet::stateOf(i.key), fs, ff, StyleSet::partOf(i.key));
                if (plan.usesFace(ff, fs) || plan.uses(fs)) usesFont = true;
            }
    for (auto& w : s.widgets)   // 스팬 조각의 글자 크기
        if (w.type == WType::Span) {
            int fs, ff;
            resolveFont(s, w, ST_DEFAULT, fs, ff);
            for (const SpanPart& p : spanParts(w)) if (p.size > 0 && (plan.usesFace(ff, p.size) || plan.uses(p.size))) usesFont = true;
        }
    bool sheetFx = false;
    for (auto& w : s.widgets) if (w.type == WType::Label && w.x2.fx && w.x2.longMode != 2) sheetFx = usesFx = true;
    // 움직임과 저절로 넘어가기도 같은 파일(higenis_fx)을 쓴다
    afterT = s.next.empty() || s.nextMs <= 0 ? -1 : screenByName(d, s.next);
    after = afterT >= 0 && afterT != (int)si;
    for (auto& w : s.widgets)
        for (auto& m : w.motions) if (motionApplies(m.kind, w.type)) sheetFx = usesFx = true;
    if (after) sheetFx = usesFx = true;
    bool sheetWg = false;   // 목록·창·메뉴·메시지 상자·스팬·달력은 higenis_widgets를 쓴다
    for (auto& w : s.widgets)
        if (w.type == WType::List || w.type == WType::Menu || w.type == WType::Win || w.type == WType::Msgbox || w.type == WType::Span || w.type == WType::Calendar ||
            (w.type == WType::Scale && (!scaleSections(w.text3).empty() || (!w.bind.empty() && findVar(d, w.bind)))) || styleNeedsWg(w.style) || bindNeedsWg(d, w))
            sheetWg = usesWg = true;
    c += "#include \"" + sn + ".h\"\n";
    if (!d.colors.empty()) c += "#include \"ui_colors.h\"\n";
    if (langs) c += "#include \"ui_lang.h\"\n";
    bool sheetVars = false;
    for (auto& w : s.widgets) {
        for (const std::string* b : {&w.bind, &w.bindMin, &w.bindMax, &w.bindOpts, &w.bindColor}) if (!b->empty() && findVar(d, *b)) sheetVars = true;
        for (auto& b : w.sb) if (!b.var.empty() && findVar(d, b.var)) sheetVars = true;
        for (auto& e : w.events) if (actOnVar(e.act) && findVar(d, e.var)) sheetVars = true;
    }
    if (sheetVars) c += "#include \"ui_vars.h\"\n";
    bool sheetStyles = false;
    for (auto& w : s.widgets) {
        if (!w.styleName.empty() && findStyle(d, w.styleName)) sheetStyles = true;
        for (auto& e : w.events) if (actUsesStyle(e.act)) sheetStyles = true;
    }
    if (sheetStyles) c += "#include \"ui_styles.h\"\n";
    if (usesFont) c += "#include \"ui_font.h\"\n";
    if (sheetFx) c += "#include \"higenis_fx.h\"\n";
    if (sheetWg) c += "#include \"higenis_widgets.h\"\n";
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
        if (w.type == WType::Scale && w.checked && w.x2.sclMode < 2) c += "lv_obj_t * " + var(w.id) + "_needle;\n";
}

// 시트.c 위쪽의 static 콜백: 키보드, 시트 이동, 저절로 넘어가기, 코드 없이 하는 동작, 모달
void SheetWriter::callbacks() {
    bool kbLink = false, kbAuto = false;
    for (auto& w : s.widgets)
        if (w.type == WType::Keyboard) (w.checked ? kbAuto : kbLink) = true;
    if (kbLink)
        c += "\n/* 키보드: 텍스트 영역을 누르면 그 텍스트 영역에 붙는다 */\n"
             "static void kb_link_cb(lv_event_t * e)\n{\n"
             "    lv_obj_t * kb = lv_event_get_user_data(e);\n"
             "    if (lv_event_get_code(e) == LV_EVENT_FOCUSED) lv_keyboard_set_textarea(kb, lv_event_get_target(e));\n}\n";
    if (kbAuto)
        c += "\n/* 키보드: 텍스트 영역을 누를 때만 나타나고, 끝나면(확인·취소·다른 곳) 숨는다 */\n"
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
            if (actOnVar(e.act)) {   // 식이나 실수·문자열·색 변수: 작은 콜백으로
                const std::string body = varActBody(d, e);
                if (!body.empty())
                    c += "\nstatic void " + actFn(w, k) + "(lv_event_t * e)\n{\n    LV_UNUSED(e); /* " + cmt(w.name) + " " + eventKo(e.code) + " → " + actKo(e.act) + " " + cmt(e.var) +
                         (e.expr.empty() ? std::string() : " = " + cmt(e.expr)) + " */\n" + body + "}\n";
                continue;
            }
            if (e.act == ACT_NONE) continue;
            if (e.act == ACT_THEME) {   // 색 테마: 지금 화면을 그 색으로 다시 만든다
                if (!themesOn(d) || e.val < 0 || e.val >= (int)d.themes.size()) continue;
                c += "\nstatic void " + actFn(w, k) + "(lv_event_t * e)\n{\n    LV_UNUSED(e); /* " + cmt(w.name) + " " + eventKo(e.code) + " → " + actKo(e.act) + " " + cmt(d.themes[e.val]) +
                     " */\n    ui_set_color_theme((ui_theme_t)" + std::to_string(e.val) + ");\n}\n";
                continue;
            }
            const Widget* tw = findWidget(s, e.target);
            if (!tw) continue;
            const std::string t = var(tw->id), n = std::to_string(e.val);
            std::string body;
            bool changed = false;
            // 대상이나 그 안 위젯에 움직임이 있으면 보일 때마다 처음부터(higenis_show)
            bool moves = false;
            for (auto& o : s.widgets) {
                bool applies = false;
                for (auto& m : o.motions) if (motionApplies(m.kind, o.type)) applies = true;
                for (const Widget* p = applies ? &o : nullptr; p && !moves; p = p->parent ? findWidget(s, p->parent) : nullptr)
                    if (p->id == tw->id) moves = true;
            }
            switch (e.act) {
            case ACT_SHOW:
                body = moves ? "    higenis_show(" + t + "); /* 보이게 하고 움직임을 처음부터 */\n" : "    lv_obj_remove_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n";
                if (tw->type == WType::Modal) body += "    lv_obj_move_foreground(" + t + "); /* 모달은 맨 위에 */\n";
                break;
            case ACT_HIDE: body = "    lv_obj_add_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n"; break;
            case ACT_STYLE_ADD: if (findStyle(d, e.var)) body = "    ui_style_add_" + e.var + "(" + t + ");\n"; break;
            case ACT_STYLE_REMOVE: if (findStyle(d, e.var)) body = "    ui_style_remove_" + e.var + "(" + t + ");\n"; break;
            case ACT_TOGGLE_SHOW:   // LVGL 9.1부터 있는 함수만
                body = "    if (lv_obj_has_flag(" + t + ", LV_OBJ_FLAG_HIDDEN)) " + (moves ? "higenis_show(" + t + ");" : "lv_obj_remove_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);") +
                       "\n    else lv_obj_add_flag(" + t + ", LV_OBJ_FLAG_HIDDEN);\n";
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
                case WType::Spinbox: body = "    lv_spinbox_set_value(" + t + ", " + (add ? "lv_spinbox_get_value(" + t + ") + " + n : n) + ");"; changed = true; break;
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
    if (themesOn(d)) c += "    ui_theme_screen(" + sn + "_create); /* 색 테마를 바꾸면 이 화면을 다시 만든다 */\n";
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
    const std::string par = parentRef(w);
    if (w.type == WType::TabPage) c += "    " + v + " = lv_tabview_add_tab(" + par + ", " + trRef(w, cstr(w.text)) + ");\n";
    else if (w.type == WType::MenuPage) c += "    " + v + " = higenis_menu_add_page(" + par + ", " + trRef(w, cstr(w.text)) + ");\n";
    else if (w.type == WType::Tile) {   // 줄과 칸 자리, 이웃 타일 쪽으로만 넘긴다
        const Widget* tv = findWidget(s, w.parent);
        const TilePos t = tv ? tilePos(s, *tv, w.id) : TilePos();
        std::string dir;
        static const char* names[] = {"LV_DIR_LEFT", "LV_DIR_RIGHT", "LV_DIR_TOP", "LV_DIR_BOTTOM"};
        for (int b = 0; b < 4; b++) if (t.dir & (1 << b)) dir += std::string(dir.empty() ? "" : " | ") + names[b];
        if (dir.empty()) dir = "LV_DIR_NONE";
        else if (dir.find('|') != std::string::npos) dir = "(lv_dir_t)(" + dir + ")";
        c += "    " + v + " = lv_tileview_add_tile(" + par + ", " + std::to_string(t.col) + ", " + std::to_string(t.row) + ", " + dir + ");\n";
    } else if (w.type == WType::Menu)
        c += "    " + v + " = higenis_menu_create(" + par + ", " + trRef(w, cstr(w.text)) + ", " + std::to_string(std::max(16, w.x2.tabSize)) + ", " + (w.checked ? "true" : "false") + ");\n";
    else if (w.type == WType::Win)
        c += "    " + v + " = higenis_win_create(" + par + ", " + trRef(w, cstr(w.text)) + ", " + std::to_string(std::max(16, w.x2.tabSize)) + ", " + (w.checked ? "true" : "false") + ");\n";
    else c += "    " + v + " = " + ti.creator + "(" + par + ");\n";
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
        static const char* lm[] = {"WRAP", "DOT", "SCROLL_CIRCULAR", "CLIP", "SCROLL"};
        if (w.x2.longMode) c += "    lv_label_set_long_mode(" + v + ", LV_LABEL_LONG_" + lm[std::clamp(w.x2.longMode, 0, 4)] + ");\n";
        if (w.x2.recolor) c += "    lv_label_set_recolor(" + v + ", true); /* 리컬러: 글자 안의 #RRGGBB 글자# */\n";
        if (w.x2.fx && !labelScrolls(w)) {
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
    case WType::Slider: {
        static const char* sm[] = {"NORMAL", "SYMMETRICAL", "RANGE"};
        if (w.x2.barMode) c += std::string("    lv_slider_set_mode(") + v + ", LV_SLIDER_MODE_" + sm[std::clamp(w.x2.barMode, 0, 2)] + ");\n";
        c += "    lv_slider_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_slider_set_value(" + v + ", " + std::to_string(w.value) + ", LV_ANIM_OFF);\n";
        if (w.x2.barMode == 2) {
            c += "#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 2\n";
            c += "    lv_slider_set_left_value(" + v + ", " + std::to_string(w.x2.startValue) + ", LV_ANIM_OFF);\n#else\n";
            c += "    lv_slider_set_start_value(" + v + ", " + std::to_string(w.x2.startValue) + ", LV_ANIM_OFF);\n#endif\n";
        }
        break;
    }
    case WType::Bar: {
        static const char* bm[] = {"NORMAL", "SYMMETRICAL", "RANGE"};
        if (w.x2.barMode) c += std::string("    lv_bar_set_mode(") + v + ", LV_BAR_MODE_" + bm[std::clamp(w.x2.barMode, 0, 2)] + ");\n";
        c += "    lv_bar_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_bar_set_value(" + v + ", " + std::to_string(w.value) + ", LV_ANIM_OFF);\n";
        if (w.x2.barMode == 2) c += "    lv_bar_set_start_value(" + v + ", " + std::to_string(w.x2.startValue) + ", LV_ANIM_OFF);\n";
        break;
    }
    case WType::Arc:
        if (w.x2.arcMode) c += std::string("    lv_arc_set_mode(") + v + ", " + (w.x2.arcMode == 1 ? "LV_ARC_MODE_SYMMETRICAL" : "LV_ARC_MODE_REVERSE") + ");\n";
        if (w.x2.arcBgStart != 135 || w.x2.arcBgEnd != 45)
            c += "    lv_arc_set_bg_angles(" + v + ", " + std::to_string(w.x2.arcBgStart) + ", " + std::to_string(w.x2.arcBgEnd) + ");\n";
        if (w.x2.arcRot) c += "    lv_arc_set_rotation(" + v + ", " + std::to_string(w.x2.arcRot) + ");\n";
        c += "    lv_arc_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_arc_set_value(" + v + ", " + std::to_string(w.value) + ");\n";
        if (w.checked) {
            c += "    lv_obj_remove_style(" + v + ", NULL, LV_PART_KNOB); /* 게이지: 손잡이 없음 */\n";
            c += "    lv_obj_remove_flag(" + v + ", LV_OBJ_FLAG_CLICKABLE);\n";
        }
        break;
    case WType::Dropdown: {
        c += "    lv_dropdown_set_options(" + v + ", " + trRef(w, cstr(w.text2)) + ");\n";
        if (w.value > 0) c += "    lv_dropdown_set_selected(" + v + ", " + std::to_string(w.value) + ");\n";
        static const char* dirs[] = {"BOTTOM", "TOP", "LEFT", "RIGHT"};
        if (w.x2.ddDir) {
            const int k = std::clamp(w.x2.ddDir, 0, 3);
            c += std::string("    lv_dropdown_set_dir(") + v + ", LV_DIR_" + dirs[k] + ");\n";
            c += std::string("    lv_dropdown_set_symbol(") + v + ", LV_SYMBOL_" + (k == 1 ? "UP" : k == 2 ? "LEFT" : "RIGHT") + "); /* 화살표도 같은 방향으로 */\n";
        }
        break;
    }
    case WType::Roller:
        c += "    lv_roller_set_options(" + v + ", " + trRef(w, cstr(w.text2)) + ", " + (w.x2.rollInf ? "LV_ROLLER_MODE_INFINITE" : "LV_ROLLER_MODE_NORMAL") + ");\n";
        if (w.value > 0) c += "    lv_roller_set_selected(" + v + ", " + std::to_string(w.value) + ", LV_ANIM_OFF);\n";
        break;
    case WType::Textarea:
        if (w.checked) c += "    lv_textarea_set_one_line(" + v + ", true);\n";
        if (w.x2.pwd) c += "    lv_textarea_set_password_mode(" + v + ", true);\n";
        if (w.x2.maxLen) c += "    lv_textarea_set_max_length(" + v + ", " + std::to_string(w.x2.maxLen) + ");\n";
        if (!w.text3.empty()) c += "    lv_textarea_set_accepted_chars(" + v + ", " + cstr(w.text3) + ");\n";
        if (!w.text2.empty()) c += "    lv_textarea_set_placeholder_text(" + v + ", " + trRef(w, cstr(w.text2)) + ");\n";
        if (!w.text.empty()) c += "    lv_textarea_set_text(" + v + ", " + cstr(w.text) + ");\n";
        break;
    case WType::Keyboard:
        if (w.value > 0) {
            static const char* km[] = {"TEXT_LOWER", "NUMBER", "TEXT_UPPER", "SPECIAL"};
            c += std::string("    lv_keyboard_set_mode(") + v + ", LV_KEYBOARD_MODE_" + km[std::clamp(w.value, 0, 3)] + ");\n";
        }
        c += "    lv_keyboard_set_textarea(" + v + ", NULL); /* 연결은 아래에서 */\n";
        if (w.checked) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_HIDDEN); /* 텍스트 영역을 누르면 나타난다 */\n";
        break;
    case WType::Qrcode:
        c += "    lv_qrcode_set_size(" + v + ", " + std::to_string(std::max(8, std::min(w.w, w.h))) + ");\n";
        c += "    lv_qrcode_set_dark_color(" + v + ", lv_color_hex(" + col(w.color) + "));\n";
        c += "    lv_qrcode_set_light_color(" + v + ", lv_color_white());\n";
        c += "    lv_qrcode_update(" + v + ", " + cstr(w.text.empty() ? std::string(" ") : w.text) + ", " + std::to_string(std::max<size_t>(1, w.text.size())) + ");\n";
        break;
    case WType::Scale: {
        static const char* modes[] = {"ROUND_INNER", "ROUND_OUTER", "HORIZONTAL_BOTTOM", "HORIZONTAL_TOP", "VERTICAL_LEFT", "VERTICAL_RIGHT"};
        const bool round = w.x2.sclMode < 2;
        c += std::string("    lv_scale_set_mode(") + v + ", LV_SCALE_MODE_" + modes[std::clamp(w.x2.sclMode, 0, 5)] + ");\n";
        c += "    lv_scale_set_range(" + v + ", " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n";
        c += "    lv_scale_set_total_tick_count(" + v + ", " + std::to_string(std::max(2, w.x2.ticks)) + ");\n";
        c += "    lv_scale_set_major_tick_every(" + v + ", " + std::to_string(std::max(1, w.x2.major)) + ");\n";
        c += std::string("    lv_scale_set_label_show(") + v + ", " + (w.x2.sclLabels ? "true" : "false") + ");\n";
        if (round) c += "    lv_scale_set_angle_range(" + v + ", " + std::to_string(w.x2.sclAngle) + ");\n    lv_scale_set_rotation(" + v + ", " + std::to_string(w.x2.sclRot) + ");\n";
        const std::vector<std::string> labels = splitLines(w.text2);
        if (!labels.empty()) {
            std::string arr;
            for (const std::string& t : labels) arr += cstr(t) + ", ";
            c += "    {\n        static const char * texts[] = {" + arr + "NULL}; /* 주 눈금마다 차례로 */\n        lv_scale_set_text_src(" + v + ", texts);\n    }\n";
        }
        for (const ScaleSection& sec : scaleSections(w.text3))
            c += "    higenis_scale_section(" + v + ", " + std::to_string(sec.minv) + ", " + std::to_string(sec.maxv) + ", " + col(sec.color) + "); /* 섹션 */\n";
        if (w.checked && round && !w.text.empty() && image::find(d, w.text)) {   // 이미지 바늘
            const std::string n = v + "_needle", id = image::ident(d, imageProxy(w, w.text));
            int L, T, p0;
            needleSize(w, L, T, p0);
            c += "    LV_IMAGE_DECLARE(" + id + ");\n";
            c += "    " + n + " = lv_image_create(" + v + "); /* 이미지 바늘: 오른쪽을 향한 그림, 회전축을 스케일 가운데에 */\n";
            c += "    lv_image_set_src(" + n + ", &" + id + ");\n";
            c += "    lv_obj_align(" + n + ", LV_ALIGN_CENTER, " + std::to_string(L / 2 - p0) + ", 0);\n";
            c += "    lv_image_set_pivot(" + n + ", " + std::to_string(p0) + ", " + std::to_string(T / 2) + ");\n";
            c += "    lv_scale_set_image_needle_value(" + v + ", " + n + ", " + std::to_string(std::clamp(w.value, std::min(w.minv, w.maxv), std::max(w.minv, w.maxv))) + ");\n";
        } else if (w.checked && round) {
            const std::string n = v + "_needle";
            c += "    " + n + " = lv_line_create(" + v + ");\n";
            c += "    lv_obj_set_style_line_width(" + n + ", 4, 0);\n";
            c += "    lv_obj_set_style_line_color(" + n + ", lv_color_hex(" + col(w.color) + "), 0);\n";
            c += "    lv_obj_set_style_line_rounded(" + n + ", true, 0);\n";
            c += "    lv_scale_set_line_needle_value(" + v + ", " + n + ", " + std::to_string(std::max(8, std::min(w.w, w.h) / 2 - 18)) + ", " +
                 std::to_string(std::clamp(w.value, std::min(w.minv, w.maxv), std::max(w.minv, w.maxv))) + ");\n";
        }
        break;
    }
    case WType::Chart: {
        const std::vector<std::vector<int>> series = chartSeries(w);
        size_t n = 1;
        for (const auto& s1 : series) n = std::max(n, s1.size());
        if (w.value == 1) c += "    lv_chart_set_type(" + v + ", LV_CHART_TYPE_BAR);\n";
        c += "    lv_chart_set_point_count(" + v + ", " + std::to_string(n) + ");\n";
        if (w.x2.divH != 3 || w.x2.divV != 5) c += "    lv_chart_set_div_line_count(" + v + ", " + std::to_string(w.x2.divH) + ", " + std::to_string(w.x2.divV) + ");\n";
        c += "#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 3\n";
        c += "    lv_chart_set_range(" + v + ", LV_CHART_AXIS_PRIMARY_Y, " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n#else\n";
        c += "    lv_chart_set_axis_range(" + v + ", LV_CHART_AXIS_PRIMARY_Y, " + std::to_string(w.minv) + ", " + std::to_string(w.maxv) + ");\n#endif\n";
        for (size_t i = 0; i < series.size(); i++) {   // 줄마다 시리즈 하나
            std::string arr;
            for (int p : series[i]) arr += (arr.empty() ? "" : ", ") + std::to_string(p);
            c += "    {\n        lv_chart_series_t * ser = lv_chart_add_series(" + v + ", lv_color_hex(" + col(chartColor(w, (int)i)) + "), LV_CHART_AXIS_PRIMARY_Y);\n";
            c += "        static const int32_t vals[] = {" + arr + "};\n";
            c += "        for (uint32_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) lv_chart_set_next_value(" + v + ", ser, vals[i]);\n    }\n";
        }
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
        if (w.x2.pivotX != 50 || w.x2.pivotY != 50)
            c += "    lv_image_set_pivot(" + v + ", " + std::to_string(w.w * w.x2.pivotX / 100) + ", " + std::to_string(w.h * w.x2.pivotY / 100) + "); /* 피벗 */\n";
        if (w.x2.imgRot) c += "    lv_image_set_rotation(" + v + ", " + std::to_string(w.x2.imgRot * 10) + "); /* " + std::to_string(w.x2.imgRot) + "° */\n";
        if (w.x2.imgScale != 100) c += "    lv_image_set_scale(" + v + ", " + std::to_string(256 * w.x2.imgScale / 100) + "); /* " + std::to_string(w.x2.imgScale) + "% */\n";
        break;
    default: moreSettings(w, v); break;
    }
}

// 새 위젯의 설정(미리보기 lvhost_build.cpp의 createMore와 같은 순서)
void SheetWriter::moreSettings(const Widget& w, const std::string& v) {
    auto N = [](long long x) { return std::to_string(x); };
    switch (w.type) {
    case WType::AnimImg: {
        std::vector<std::string> ids;
        for (const std::string& n : imageNames(w))
            if (image::find(d, n)) ids.push_back(image::ident(d, imageProxy(w, n)));
        if (ids.empty()) { c += "    /* TODO: lv_animimg_set_src(" + v + ", 그림_목록, 장수); */\n"; break; }
        std::string list;
        c += "    {\n";
        for (const std::string& id : ids) { c += "        LV_IMAGE_DECLARE(" + id + ");\n"; list += (list.empty() ? "&" : ", &") + id; }
        c += "        static const void * frames[] = {" + list + "};\n";
        c += "        lv_animimg_set_src(" + v + ", frames, " + N(ids.size()) + ");\n    }\n";
        c += "    lv_animimg_set_duration(" + v + ", " + N(std::max(50, w.x2.animMs)) + ");\n";
        c += "    lv_animimg_set_repeat_count(" + v + ", " + (w.checked ? std::string("LV_ANIM_REPEAT_INFINITE") : std::string("1")) + ");\n";
        c += "    lv_animimg_start(" + v + ");\n";
        break;
    }
    case WType::ButtonMatrix: {
        std::string map;
        bool first = true;
        std::vector<BmCell> cells;
        for (const auto& row : splitCells(w.text2)) {
            if (!first) map += "\"\\n\", ";
            first = false;
            for (const std::string& cell : row) {
                cells.push_back(bmCell(cell));
                map += cstr(cells.back().hidden ? std::string(" ") : cells.back().text) + ", ";
            }
        }
        c += "    {\n        static const char * map[] = {" + map + "\"\"};\n        lv_buttonmatrix_set_map(" + v + ", map);\n    }\n";
        if (w.checked) {
            c += "    lv_buttonmatrix_set_button_ctrl_all(" + v + ", LV_BUTTONMATRIX_CTRL_CHECKABLE);\n";
            c += "    lv_buttonmatrix_set_one_checked(" + v + ", true); /* 단일 체크 */\n";
        }
        for (size_t k = 0; k < cells.size(); k++) {   // 칸마다: 너비, 숨김(빈칸), 누를 수 없음, 켜고 끄기
            const BmCell& cl = cells[k];
            if (cl.width > 1) c += "    lv_buttonmatrix_set_button_width(" + v + ", " + N(k) + ", " + N(cl.width) + ");\n";
            std::string ctrl;
            if (cl.hidden) ctrl += " | LV_BUTTONMATRIX_CTRL_HIDDEN";
            if (cl.disabled) ctrl += " | LV_BUTTONMATRIX_CTRL_DISABLED";
            if (cl.checkable) ctrl += " | LV_BUTTONMATRIX_CTRL_CHECKABLE";
            if (cl.checked) ctrl += " | LV_BUTTONMATRIX_CTRL_CHECKED";
            if (!ctrl.empty()) c += "    lv_buttonmatrix_set_button_ctrl(" + v + ", " + N(k) + ", (lv_buttonmatrix_ctrl_t)(" + ctrl.substr(3) + "));\n";
        }
        break;
    }
    case WType::Calendar: {
        Ymd t;
        if (!parseDate(w.text, t)) t = {2026, 1, 1};
        static const char* heads[] = {"머리 없음", "화살표 머리", "드롭다운 머리"};
        c += "    higenis_calendar_setup(" + v + ", " + N(std::clamp(w.x2.calHeader, 0, 2)) + ", " + N(t.y) + ", " + N(t.m) + ", " + N(t.d) + "); /* " +
             heads[std::clamp(w.x2.calHeader, 0, 2)] + " · 오늘 */\n";
        const std::vector<Ymd> hs = parseDates(w.text2);
        if (!hs.empty()) {
            std::string arr;
            for (const Ymd& h : hs) arr += (arr.empty() ? "{" : ", {") + N(h.y) + ", " + N(h.m) + ", " + N(h.d) + "}";
            c += "    {\n        static lv_calendar_date_t days[] = {" + arr + "};\n        lv_calendar_set_highlighted_dates(" + v + ", days, " + N(hs.size()) + ");\n    }\n";
        }
        if (w.checked) c += "    higenis_calendar_korean(" + v + ");\n";
        break;
    }
    case WType::Canvas: {
        const int W = std::clamp(w.w, 1, 2048), H = std::clamp(w.h, 1, 2048);
        const bool c16 = d.depth == 16;
        c += "    {\n        static uint8_t buf[LV_CANVAS_BUF_SIZE(" + N(W) + ", " + N(H) + ", " + (c16 ? "16" : "32") + ", LV_DRAW_BUF_STRIDE_ALIGN)]; /* RAM " +
             N((long long)W * H * (c16 ? 2 : 4) / 1024) + " KB */\n";
        c += "        lv_canvas_set_buffer(" + v + ", buf, " + N(W) + ", " + N(H) + ", " + (c16 ? "LV_COLOR_FORMAT_RGB565" : "LV_COLOR_FORMAT_ARGB8888") + ");\n    }\n";
        c += "    lv_canvas_fill_bg(" + v + ", lv_color_hex(" + col(w.color) + "), LV_OPA_COVER); /* 그리기: lv_canvas_init_layer 뒤 lv_draw_… */\n";
        break;
    }
    case WType::ImageButton: {
        const bool rel = !w.text.empty() && image::find(d, w.text), pr = !w.text2.empty() && image::find(d, w.text2);
        if (!rel && !pr) { c += "    /* TODO: lv_imagebutton_set_src(" + v + ", LV_IMAGEBUTTON_STATE_RELEASED, NULL, &그림, NULL); */\n"; break; }
        const std::string r = rel ? image::ident(d, imageProxy(w, w.text)) : "", p = pr ? image::ident(d, imageProxy(w, w.text2)) : r;
        if (rel) c += "    LV_IMAGE_DECLARE(" + r + ");\n";
        if (pr && p != r) c += "    LV_IMAGE_DECLARE(" + p + ");\n";
        if (rel) c += "    lv_imagebutton_set_src(" + v + ", LV_IMAGEBUTTON_STATE_RELEASED, NULL, &" + r + ", NULL);\n";
        c += "    lv_imagebutton_set_src(" + v + ", LV_IMAGEBUTTON_STATE_PRESSED, NULL, &" + p + ", NULL);\n";
        static const char* states[] = {"CHECKED_RELEASED", "CHECKED_PRESSED", "DISABLED"};
        std::set<std::string> declared{r, p};
        for (int k = 0; k < 3; k++) {   // 켜짐, 켜짐 눌림, 비활성
            const std::string nm = lineAt(w.text3, k);
            if (nm.empty() || !image::find(d, nm)) continue;
            const std::string id = image::ident(d, imageProxy(w, nm));
            if (declared.insert(id).second) c += "    LV_IMAGE_DECLARE(" + id + ");\n";
            c += std::string("    lv_imagebutton_set_src(") + v + ", LV_IMAGEBUTTON_STATE_" + states[k] + ", NULL, &" + id + ", NULL);\n";
        }
        if (w.checked) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_CHECKABLE); /* 체크 가능 */\n";
        break;
    }
    case WType::Line: {
        const std::vector<LinePt> pts = linePoints(w.text2);
        if (!pts.empty()) {
            std::string arr;
            for (const LinePt& p : pts) arr += (arr.empty() ? "{" : ", {") + N(p.x) + ", " + N(p.y) + "}";
            c += "    {\n        static lv_point_precise_t points[] = {" + arr + "};\n        lv_line_set_points(" + v + ", points, " + N(pts.size()) + ");\n    }\n";
        }
        c += "    lv_obj_set_style_line_width(" + v + ", " + N(std::max(1, w.value)) + ", 0);\n";
        c += "    lv_obj_set_style_line_color(" + v + ", lv_color_hex(" + col(w.color) + "), 0);\n";
        c += "    lv_obj_set_style_line_rounded(" + v + ", " + (w.checked ? "true" : "false") + ", 0);\n";
        break;
    }
    case WType::List:
        for (const std::string& l : splitLines(w.text2)) {
            if (l.rfind("# ", 0) == 0) { c += "    higenis_list_add_text(" + v + ", " + cstr(l.substr(2)) + ");\n"; continue; }
            const std::vector<uint32_t> cps = fontgen::decode(l);
            const SymbolInfo* sym = cps.empty() ? nullptr : symbolOf(cps[0]);
            if (sym) {   // 맨 앞 기호는 아이콘
                std::string rest = l.substr(fontgen::encode(cps[0]).size());
                if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
                c += "    higenis_list_add_button(" + v + ", " + sym->macro + ", " + cstr(rest) + ");\n";
            } else c += "    higenis_list_add_button(" + v + ", NULL, " + cstr(l) + ");\n";
        }
        c += "    /* 항목을 누르면 LV_EVENT_CLICKED가 리스트까지 올라온다: lv_event_get_target(e)이 누른 항목 */\n";
        break;
    case WType::Msgbox:
        if (!w.text.empty()) c += "    lv_msgbox_add_title(" + v + ", " + cstr(w.text) + ");\n";
        if (!w.text2.empty()) c += "    lv_msgbox_add_text(" + v + ", " + cstr(w.text2) + ");\n";
        for (const std::string& b : splitLines(w.text3))
            if (!b.empty()) c += "    lv_msgbox_add_footer_button(" + v + ", " + cstr(b) + ");\n";
        c += "    higenis_msgbox_setup(" + v + ", " + (w.checked ? "true" : "false") + ", " + (w.x2.btnClose ? "true" : "false") + "); /* 닫기·버튼은 지우지 않고 숨긴다 */\n";
        break;
    case WType::Span: {
        int fs = 14, ff = 0;
        resolveFont(s, w, ST_DEFAULT, fs, ff);
        for (const SpanPart& p : spanParts(w)) {
            std::string body;
            if (p.color >= 0) body += "        lv_style_set_text_color(st, lv_color_hex(" + col(p.color) + "));\n";
            if (p.size > 0) {
                fonts.insert(p.size);
                body += "        lv_style_set_text_font(st, &" + fontRef(plan, p.size, ff) + ");\n";
            }
            if (p.decor) {
                static const char* dc[] = {"LV_TEXT_DECOR_NONE", "LV_TEXT_DECOR_UNDERLINE", "LV_TEXT_DECOR_STRIKETHROUGH", "(lv_text_decor_t)(LV_TEXT_DECOR_UNDERLINE | LV_TEXT_DECOR_STRIKETHROUGH)"};
                body += std::string("        lv_style_set_text_decor(st, ") + dc[p.decor & 3] + ");\n";
            }
            if (body.empty()) c += "    higenis_span_add(" + v + ", " + cstr(p.text) + ");\n";
            else c += "    {\n        lv_style_t * st = higenis_span_add(" + v + ", " + cstr(p.text) + ");\n" + body + "    }\n";
        }
        if (w.x2.spanOverflow) c += "    lv_spangroup_set_overflow(" + v + ", LV_SPAN_OVERFLOW_ELLIPSIS);\n";
        if (w.x2.spanLines) c += "    lv_spangroup_set_max_lines(" + v + ", " + N(w.x2.spanLines) + ");\n";
        if (w.x2.spanIndent) c += "    lv_spangroup_set_indent(" + v + ", " + N(w.x2.spanIndent) + ");\n";
        c += "    higenis_span_done(" + v + ");\n";
        break;
    }
    case WType::Spinbox: {
        const int digits = std::clamp(w.x2.digits, 1, 10), dec = std::clamp(w.x2.decimals, 0, digits - 1);
        c += "    lv_spinbox_set_digit_format(" + v + ", " + N(digits) + ", " + N(dec ? digits - dec : 0) + ");" + (dec ? " /* 소수 " + N(dec) + "자리 */" : std::string()) + "\n";
        c += "    lv_spinbox_set_range(" + v + ", " + N(w.minv) + ", " + N(w.maxv) + ");\n";
        c += "    lv_spinbox_set_value(" + v + ", " + N(w.value) + ");\n";
        if (w.checked) c += "    lv_spinbox_set_rollover(" + v + ", true);\n";
        if (w.x2.step > 1) c += "    lv_spinbox_set_step(" + v + ", " + N(w.x2.step) + ");\n";
        break;
    }
    case WType::Table: {
        const auto rows = splitCells(w.text2);
        size_t cols = 1;
        for (const auto& r : rows) cols = std::max(cols, r.size());
        c += "    lv_table_set_column_count(" + v + ", " + N(cols) + ");\n";
        c += "    lv_table_set_row_count(" + v + ", " + N(std::max<size_t>(1, rows.size())) + ");\n";
        const std::vector<int> widths = tableWidths(w, (int)cols);
        for (size_t k = 0; k < cols; k++) c += "    lv_table_set_column_width(" + v + ", " + N(k) + ", " + N(widths[k]) + ");\n";
        for (size_t r = 0; r < rows.size(); r++)
            for (size_t k = 0; k < rows[r].size(); k++) {
                if (rows[r][k] == "<" && k > 0) c += "    lv_table_set_cell_ctrl(" + v + ", " + N(r) + ", " + N(k - 1) + ", LV_TABLE_CELL_CTRL_MERGE_RIGHT); /* 오른쪽 셀과 병합 */\n";
                else if (!rows[r][k].empty()) c += "    lv_table_set_cell_value(" + v + ", " + N(r) + ", " + N(k) + ", " + cstr(rows[r][k]) + ");\n";
            }
        break;
    }
    default: break;
    }
}

// 크기, 자리, 배치, 숨김
void SheetWriter::place(const Widget& w, const std::string& v) {
    if (w.type == WType::Modal) c += "    lv_obj_set_size(" + v + ", LV_PCT(100), LV_PCT(100)); /* 화면 전체 */\n";
    else if (isPage(w.type)) {}   // 탭 뷰·메뉴·타일 뷰가 크기와 자리를 정한다
    else if (w.autoSize) c += "    lv_obj_set_size(" + v + ", LV_SIZE_CONTENT, LV_SIZE_CONTENT);\n";
    else c += "    lv_obj_set_size(" + v + ", " + coord(w.x2.uw, w.x2.pcw, w.w) + ", " + coord(w.x2.uh, w.x2.pch, w.h) + ");\n";
    if (w.type == WType::Modal || isPage(w.type)) {
    } else if (const Widget* fp = flexParentOf(s, w)) {   // 레이아웃이 자리를 정한다
        if (isFlexBox(*fp)) {
            if (w.x2.grow) c += "    lv_obj_set_flex_grow(" + v + ", " + std::to_string(w.x2.grow) + ");\n";
            if (w.x2.newTrack) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_FLEX_IN_NEW_TRACK); /* 여기서 새 줄 */\n";
        } else {
            static const char* cal[] = {"START", "CENTER", "END", "STRETCH"};
            const int nc = (int)parseTracks(fp->text2).size(), nr = (int)parseTracks(fp->text3).size();
            const int col = std::clamp(w.x2.cellCol, 0, nc - 1), row = std::clamp(w.x2.cellRow, 0, nr - 1);
            c += std::string("    lv_obj_set_grid_cell(") + v + ", LV_GRID_ALIGN_" + cal[std::clamp(w.x2.cellX, 0, 3)] + ", " + std::to_string(col) + ", " +
                 std::to_string(std::clamp(w.x2.cellColSpan, 1, nc - col)) + ", LV_GRID_ALIGN_" + cal[std::clamp(w.x2.cellY, 0, 3)] + ", " + std::to_string(row) + ", " +
                 std::to_string(std::clamp(w.x2.cellRowSpan, 1, nr - row)) + ");\n";
        }
    } else if (w.align == 0 && w.type != WType::Keyboard) c += "    lv_obj_set_pos(" + v + ", " + coord(w.x2.ux, w.x2.pcx, w.x) + ", " + coord(w.x2.uy, w.x2.pcy, w.y) + ");\n";
    // 키보드는 만들 때 LVGL이 아래 가운데로 정렬해 둔다. set_pos는 그 기준을 그대로 두어 화면 밖으로 밀리므로 기준을 함께 준다
    else c += "    lv_obj_align(" + v + ", " + alignLv(w.align) + ", " + coord(w.x2.ux, w.x2.pcx, w.x) + ", " + coord(w.x2.uy, w.x2.pcy, w.y) + ");\n";
    if (w.x2.minW) c += "    lv_obj_set_style_min_width(" + v + ", " + std::to_string(w.x2.minW) + ", 0);\n";
    if (w.x2.maxW) c += "    lv_obj_set_style_max_width(" + v + ", " + std::to_string(w.x2.maxW) + ", 0);\n";
    if (w.x2.minH) c += "    lv_obj_set_style_min_height(" + v + ", " + std::to_string(w.x2.minH) + ", 0);\n";
    if (w.x2.maxH) c += "    lv_obj_set_style_max_height(" + v + ", " + std::to_string(w.x2.maxH) + ", 0);\n";
    if (isFlexBox(w)) {
        static const char* flow[] = {"ROW", "ROW", "COLUMN", "ROW_WRAP", "COLUMN_WRAP"};
        static const char* mainA[] = {"START", "CENTER", "END", "SPACE_BETWEEN", "SPACE_EVENLY", "SPACE_AROUND"};
        static const char* crossA[] = {"START", "CENTER", "END"};
        const std::string cr = std::string("LV_FLEX_ALIGN_") + crossA[std::clamp(w.x2.flexCross, 0, 2)];
        const std::string tr = w.x2.flexTrack ? std::string("LV_FLEX_ALIGN_") + mainA[std::clamp(w.x2.flexTrack - 1, 0, 5)] : cr;
        c += std::string("    lv_obj_set_flex_flow(") + v + ", LV_FLEX_FLOW_" + flow[std::clamp(w.x2.flex, 0, 4)] + (w.x2.flexRev ? "_REVERSE" : "") + ");\n";
        c += "    lv_obj_set_flex_align(" + v + ", LV_FLEX_ALIGN_" + mainA[std::clamp(w.x2.flexMain, 0, 5)] + ", " + cr + ", " + tr + ");\n";
        c += "    lv_obj_set_style_pad_row(" + v + ", " + std::to_string(w.x2.flexGap) + ", 0);\n";
        c += "    lv_obj_set_style_pad_column(" + v + ", " + std::to_string(w.x2.flexGap) + ", 0);\n";
    } else if (isGridBox(w)) {   // 트랙 설명: LVGL이 주소만 들고 있으므로 static
        auto dsc = [](const std::string& t) {
            std::string o;
            for (const GridTrack& k : parseTracks(t)) o += (k.kind == 0 ? std::to_string(k.v) : k.kind == 1 ? "LV_GRID_FR(" + std::to_string(k.v) + ")" : std::string("LV_GRID_CONTENT")) + ", ";
            return o + "LV_GRID_TEMPLATE_LAST";
        };
        static const char* al[] = {"START", "CENTER", "END", "SPACE_EVENLY", "SPACE_AROUND", "SPACE_BETWEEN"};
        c += "    {\n        static const int32_t cols[] = {" + dsc(w.text2) + "};\n        static const int32_t rows[] = {" + dsc(w.text3) + "};\n";
        c += "        lv_obj_set_grid_dsc_array(" + v + ", cols, rows);\n    }\n";
        c += std::string("    lv_obj_set_grid_align(") + v + ", LV_GRID_ALIGN_" + al[std::clamp(w.x2.gridColAlign, 0, 5)] + ", LV_GRID_ALIGN_" + al[std::clamp(w.x2.gridRowAlign, 0, 5)] + ");\n";
        c += "    lv_obj_set_style_pad_row(" + v + ", " + std::to_string(w.x2.flexGap) + ", 0);\n";
        c += "    lv_obj_set_style_pad_column(" + v + ", " + std::to_string(w.x2.flexGap) + ", 0);\n";
    }
    if (w.hidden) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_HIDDEN);\n";
    if (wantsClick(w)) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_CLICKABLE);\n";
    if (w.type == WType::Image) c += "    lv_obj_set_style_border_post(" + v + ", true, 0); /* 테두리를 그림 위에 */\n";
    for (int i = 0; i < kObjFlagCount; i++) {
        if (w.x2.flagsOn & (1 << i)) c += "    lv_obj_add_flag(" + v + ", LV_OBJ_FLAG_" + kObjFlags[i].name + ");\n";
        else if (w.x2.flagsOff & (1 << i)) c += "    lv_obj_remove_flag(" + v + ", LV_OBJ_FLAG_" + kObjFlags[i].name + ");\n";
    }
    for (int i = 0; i < kObjStateCount; i++)
        if ((w.x2.states & (1 << i)) && !(i == OS_CHECKED && checkedIsField(w.type))) c += "    lv_obj_add_state(" + v + ", LV_STATE_" + kObjStates[i].name + ");\n";
    static const char* sbm[] = {"OFF", "ON", "ACTIVE", "AUTO"};
    static const char* dirs[] = {"NONE", "LEFT", "RIGHT", "TOP", "BOTTOM", "HOR", "VER", "ALL"};
    static const char* snap[] = {"NONE", "START", "END", "CENTER"};
    if (w.x2.sbMode) c += std::string("    lv_obj_set_scrollbar_mode(") + v + ", LV_SCROLLBAR_MODE_" + sbm[std::clamp(w.x2.sbMode - 1, 0, 3)] + ");\n";
    if (w.x2.scrDir) c += std::string("    lv_obj_set_scroll_dir(") + v + ", LV_DIR_" + dirs[std::clamp(w.x2.scrDir - 1, 0, 7)] + ");\n";
    if (w.x2.snapX) c += std::string("    lv_obj_set_scroll_snap_x(") + v + ", LV_SCROLL_SNAP_" + snap[std::clamp(w.x2.snapX - 1, 0, 3)] + ");\n";
    if (w.x2.snapY) c += std::string("    lv_obj_set_scroll_snap_y(") + v + ", LV_SCROLL_SNAP_" + snap[std::clamp(w.x2.snapY - 1, 0, 3)] + ");\n";
}

// 파트·상태별 스타일
void SheetWriter::styles(const Widget& w, const std::string& v) {
    std::vector<std::pair<int, int>> fsel;   // 글꼴을 정한 파트·상태
    for (const auto& i : w.style.items) {
        const int p = StyleSet::propOf(i.key);
        const std::pair<int, int> ps{StyleSet::partOf(i.key), StyleSet::stateOf(i.key)};
        if ((p == SP_TEXT_FONT || p == SP_FACE) && std::find(fsel.begin(), fsel.end(), ps) == fsel.end()) fsel.push_back(ps);
    }
    for (auto [part, st] : fsel) {
        int fs, ff;
        resolveFont(s, w, st, fs, ff, part);
        fonts.insert(fs);
        const std::string sel = styleSel(part, st);
        c += "    lv_obj_set_style_text_font(" + v + ", &" + fontRef(plan, fs, ff) + ", " + sel + ");\n";
        if (st != ST_DEFAULT) c += "    lv_obj_set_style_translate_y(" + v + ", 0, " + sel + "); /* 글꼴이 바뀔 때 글자를 다시 배치하게 한다 */\n";
    }
    std::vector<std::string> images;
    const bool linked = !w.styleName.empty() && findStyle(d, w.styleName);
    const StyleSet shared = linked ? effectiveStyle(d, w.styleName) : StyleSet();
    if (linked) c += "    ui_style_add_" + w.styleName + "(" + v + "); /* 공유 스타일 */\n";
    for (const auto& i : w.style.items) {
        const int part = StyleSet::partOf(i.key), st = StyleSet::stateOf(i.key), p = StyleSet::propOf(i.key);
        if (part == PT_MAIN && (p == SP_ARC_COLOR || p == SP_ARC_WIDTH) && !styleApplies(p, w.type)) continue;
        const std::string sel = styleSel(part, st), ind = styleSel(PT_INDICATOR, st);
        const size_t had = images.size();
        const bool same = linked && sameItem(&i, shared.find(i.key));   // 공유 스타일에 있는 값
        const auto calls = same ? std::vector<std::pair<std::string, std::string>>() : styleCalls(d, p, i, images);
        for (size_t k = had; k < images.size(); k++) c += "    LV_IMAGE_DECLARE(" + images[k] + ");\n";
        for (const auto& [name, val] : calls) c += "    lv_obj_set_style_" + name + "(" + v + ", " + val + ", " + sel + ");\n";
        // 바·슬라이더의 모서리, 아크의 두께는 값 부분(INDICATOR)에도 함께
        if (part == PT_MAIN && p == SP_RADIUS && radiusOnIndicator(w.type) && !w.style.has(st, SP_RADIUS, PT_INDICATOR))
            c += "    lv_obj_set_style_radius(" + v + ", " + std::to_string(i.v) + ", " + ind + ");\n";
        if (part == PT_MAIN && p == SP_ARC_WIDTH && !w.style.has(st, SP_ARC_WIDTH, PT_INDICATOR))
            c += "    lv_obj_set_style_arc_width(" + v + ", " + std::to_string(i.v) + ", " + ind + ");\n";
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
            int n = e.val;
            if (!e.expr.empty()) expr::plainInt(e.expr, n);
            if (!varActBody(d, e).empty()) c += "    lv_obj_add_event_cb(" + v + ", " + actFn(w, k) + ", " + eventLv(e.code) + ", NULL);\n";
            else if (e.act == ACT_VAR_SET) c += "    lv_obj_add_subject_set_int_event(" + v + ", " + sv + ", " + eventLv(e.code) + ", " + std::to_string(n) + ");\n";
            else if (e.act == ACT_VAR_ADD) c += "    lv_obj_add_subject_increment_event(" + v + ", " + sv + ", " + eventLv(e.code) + ", " + std::to_string(n) + ");\n";
            else if (e.act == ACT_VAR_TOGGLE) c += "    lv_obj_add_subject_toggle_event(" + v + ", " + sv + ", " + eventLv(e.code) + ");\n";
        } else if (e.act == ACT_THEME ? themesOn(d) && e.val >= 0 && e.val < (int)d.themes.size() : e.act != ACT_NONE && findWidget(s, e.target)) {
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
        for (int k = 0; k < SB_COUNT; k++) {   // 상태 조건: 변수 값이 맞으면 켜고 아니면 끈다
            const StateBind& b = w.sb[k];
            if (b.var.empty() || !findVar(d, b.var)) continue;
            static const char* ops[] = {"eq", "not_eq", "gt", "ge", "lt", "le"};
            bc += std::string("    lv_obj_bind_") + (sbIsState(k) ? "state" : "flag") + "_if_" + ops[std::clamp(b.op, 0, SBO_COUNT - 1)] + "(" + var(w.id) + ", &" +
                  varIdent(b.var) + ", " + sbLv(k) + ", " + std::to_string(b.val) + ");\n";
        }
        const std::string v = var(w.id);
        {   // 범위·선택지·색
            const Var* mn = findVar(d, w.bindMin);
            const Var* mx = findVar(d, w.bindMax);
            if (mn && mn->kind != VK_INT) mn = nullptr;
            if (mx && mx->kind != VK_INT) mx = nullptr;
            if (rangeBindable(w.type) && (mn || mx))
                bc += "    higenis_bind_range(" + v + ", " + (mn ? "&" + varIdent(mn->name) : std::string("NULL")) + ", " + (mx ? "&" + varIdent(mx->name) : std::string("NULL")) + ");\n";
            const Var* op = findVar(d, w.bindOpts);
            if (optsBindable(w.type) && op && op->kind == VK_STRING) bc += "    higenis_bind_options(" + v + ", &" + varIdent(op->name) + ");\n";
            const Var* co = findVar(d, w.bindColor);
            if (co && co->kind == VK_COLOR) bc += "    higenis_bind_style_color(" + v + ", &" + varIdent(co->name) + ", " + bindColorLv(w.bindColorProp) + ", 0);\n";
        }
        const Var* bv = findVar(d, w.bind);
        if (!bv || !bindFits(w.type, bv->kind) || (w.type == WType::Label && bv->kind == VK_COLOR)) continue;
        const std::string sv = "&" + varIdent(w.bind);
        const bool fl = bv->kind == VK_FLOAT;
        switch (w.type) {
        case WType::Label: bc += "    lv_label_bind_text(" + v + ", " + sv + ", " + trRef(w, cstr(bindFormatFor(d, w))) + ");\n"; break;
        case WType::Slider: bc += "    lv_slider_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Bar: bc += std::string(fl ? "    higenis_bind_value_float(" : "    lv_bar_bind_value(") + v + ", " + sv + ");\n"; break;
        case WType::Arc: bc += std::string(fl ? "    higenis_bind_value_float(" : "    lv_arc_bind_value(") + v + ", " + sv + ");\n"; break;
        case WType::Spinbox: bc += "    lv_spinbox_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Textarea: bc += "    higenis_textarea_bind_text(" + v + ", " + sv + ");\n"; break;
        case WType::Roller: bc += "    lv_roller_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Dropdown: bc += "    lv_dropdown_bind_value(" + v + ", " + sv + ");\n"; break;
        case WType::Switch: case WType::Checkbox: bc += "    lv_obj_bind_checked(" + v + ", " + sv + ");\n"; break;
        case WType::Scale:   // 바늘이 변수 값을 따라간다
            if (w.checked && w.x2.sclMode < 2)
                bc += "    higenis_scale_bind_needle(" + v + ", " + v + "_needle, " + (!w.text.empty() && image::find(d, w.text) ? std::string("0") : std::to_string(std::max(8, std::min(w.w, w.h) / 2 - 18))) + ", " + sv + ");\n";
            break;
        default: break;
        }
    }
    if (!bc.empty()) c += "\n    /* 변수 바인딩: 변수 값이 바뀌면 위젯도, 위젯을 움직이면 변수도 바뀐다 */\n" + bc;
}

// 처음 열릴 탭, 모달은 맨 위, 키보드와 텍스트 영역 연결
void SheetWriter::links() {
    std::string tc;
    for (auto& w : s.widgets) {
        if (w.type == WType::Tabview && w.value > 0) tc += "    lv_tabview_set_active(" + var(w.id) + ", " + std::to_string(w.value) + ", LV_ANIM_OFF); /* 처음 열릴 탭 */\n";
        const std::vector<int> pages = isPager(w.type) ? pagesOf(s, w.id) : std::vector<int>();
        if (w.type == WType::Tileview && !pages.empty()) {
            const int k = shownPage(s, w, -1);
            if (k > 0 && k < (int)pages.size()) {
                const TilePos t = tilePos(s, w, pages[k]);
                tc += "    lv_tileview_set_tile_by_index(" + var(w.id) + ", " + std::to_string(t.col) + ", " + std::to_string(t.row) + ", LV_ANIM_OFF); /* 처음 보일 타일 */\n";
            }
        }
        if (w.type == WType::Menu && w.checked && !pages.empty()) tc += "    higenis_menu_show(" + var(w.id) + ", " + var(pages[0]) + "); /* 옆 목록: 첫 페이지를 띄운다 */\n";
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
