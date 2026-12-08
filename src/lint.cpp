// 검사: 도면을 내보내기 전에 살핀다
#include "model.h"
#include "expr.h"
#include "lint.h"
#include "fontface.h"
#include "image.h"
#include "fontgen.h"

#include <algorithm>
#include <cstdlib>
#include <set>

// ───────────────────────── 검도 ─────────────────────────
// 이벤트 목록 하나(위젯 id, 시트는 0): 콜백 이름, 이동할 시트, 동작의 대상·값
static void eventIssues(const Document& d, const Screen& s, int id, const std::vector<EventBind>& evs, std::vector<Issue>& out) {
    for (auto& e : evs) {
        const std::string ev = std::string("이벤트 ") + eventKo(e.code);
        if (!validIdent(e.cb) && !(e.cb.empty() && (!e.go.empty() || e.act != ACT_NONE)))   // 이동이나 동작만 하는 이벤트는 콜백이 없어도 된다
            out.push_back({id, true, ev + ": 콜백 이름이 비었거나 잘못됨"});
        if (!e.go.empty() && e.go != kGoBack && screenByName(d, e.go) < 0) out.push_back({id, true, ev + ": 없는 시트 " + e.go});
        if (id ? !eventForWidget(e.code) : !eventForSheet(e.code)) out.push_back({id, true, ev + (id ? ": 시트의 이벤트" : ": 위젯의 이벤트")});
        if (e.act == ACT_NONE) continue;
        const std::string what = std::string("이벤트 동작 ") + actKo(e.act);
        if (e.act == ACT_THEME) {
            if (d.themes.size() < 2 || e.val < 0 || e.val >= (int)d.themes.size()) out.push_back({id, true, what + ": 없는 테마"});
            continue;
        }
        if (actUsesStyle(e.act) && !findStyle(d, e.var)) out.push_back({id, true, what + ": 없는 공유 스타일 " + e.var});
        const Widget* tw = actOnVar(e.act) ? nullptr : findWidget(s, e.target);
        if (actOnVar(e.act) ? !findVar(d, e.var) : !tw) {
            out.push_back({id, true, what + ": 대상이 없음"});
            continue;
        }
        std::string err;
        if (actOnVar(e.act)) {   // 식과 변수 종류
            const Var* v = findVar(d, e.var);
            const std::string vw = what + " " + v->name + ": ";
            if (e.act == ACT_VAR_TOGGLE && !(v->kind == VK_INT || v->kind == VK_BOOL)) out.push_back({id, true, vw + "정수·논리변수만 토글"});
            else if (e.act == ACT_VAR_ADD && !(v->kind == VK_INT || v->kind == VK_FLOAT)) out.push_back({id, true, vw + "정수·실수 변수만 증감"});
            else if (varNumeric(v->kind) && e.act != ACT_VAR_TOGGLE && !e.expr.empty() && !expr::check(e.expr, varLookup(d), err)) out.push_back({id, true, vw + "식 " + err});
            continue;
        }
        if (!actFitsType(e.act, tw->type)) out.push_back({id, true, what + ": " + tw->name + "에는 할 수 없음"});
        if ((e.act == ACT_SET_PROP || e.act == ACT_ANIM_PROP)) {
            if (!apFits(e.prop, tw->type)) out.push_back({id, true, what + " " + apKo(e.prop) + ": 이미지에만 할 수 있음"});
            if (!e.expr.empty() && !expr::check(e.expr, varLookup(d), err)) out.push_back({id, true, what + ": 식 " + err});
        }
        if (e.act == ACT_KB_TEXTAREA) {
            const Widget* ta = findWidget(s, e.target2);
            if (!ta || ta->type != WType::Textarea) out.push_back({id, true, what + ": 텍스트 영역이 없음"});
        }
    }
}

// 로직 플로우: 노드마다 대상·식·동작. 시트의 것이므로 id 0으로 알린다
static void logicIssues(const Document& d, const Screen& s, std::vector<Issue>& out, bool common = false) {
    char b[48];
    for (size_t i = 0; i < s.nodes.size(); i++) {
        const LogicNode& n = s.nodes[i];
        snprintf(b, sizeof b, common ? "공통 로직 %02d " : "로직 노드 %02d ", (int)i + 1);
        if (common && (n.kind == LK_EVENT || n.kind == LK_GOTO || (n.kind == LK_ACTION && n.act.act != ACT_NONE && !actOnVar(n.act.act) && n.act.act != ACT_THEME))) {
            out.push_back({0, true, b + std::string(lkKo(n.kind)) + ": 공통 로직에서는 타이머와 변수·색 테마 동작만 씁니다 (위젯·시트는 시트의 로직에서)"});
            continue;
        }
        const std::string what = b + std::string(lkKo(n.kind)) + ": ";
        std::string err;
        auto exprOk = [&](const std::string& x, const char* name) {
            if (x.empty()) out.push_back({0, true, what + name + "이 비었음"});
            else if (!expr::check(x, varLookup(d), err)) out.push_back({0, true, what + name + " " + err});
        };
        switch (n.kind) {
        case LK_EVENT:
            if (n.widget && !findWidget(s, n.widget)) out.push_back({0, true, what + "없는 위젯"});
            else if (n.widget ? !eventForWidget(n.code) : !eventForSheet(n.code)) out.push_back({0, true, what + (n.widget ? "시트의 이벤트" : "위젯의 이벤트")});
            break;
        case LK_IF: exprOk(n.expr, "조건"); break;
        case LK_SWITCH: for (auto& c : n.cases) exprOk(c, "갈래 조건"); break;
        case LK_LOOP: {
            exprOk(n.expr, "횟수");
            const Var* v = findVar(d, n.var);
            if (!n.var.empty() && (!v || v->kind != VK_INT)) out.push_back({0, true, what + "번호 변수는 정수 변수 (" + n.var + ")"});
            break;
        }
        case LK_ACTION: {
            if (n.act.act == ACT_NONE) { out.push_back({0, true, what + "동작을 고르지 않음"}); break; }
            std::vector<Issue> sub;
            eventIssues(d, s, 0, std::vector<EventBind>{n.act}, sub);
            for (auto& is : sub) out.push_back({0, is.error, b + is.msg});
            break;
        }
        case LK_GOTO:
            if (n.act.go.empty()) out.push_back({0, true, what + "갈 시트를 고르지 않음"});
            else if (n.act.go != kGoBack && screenByName(d, n.act.go) < 0) out.push_back({0, true, what + "없는 시트 " + n.act.go});
            break;
        case LK_CALL: if (!validIdent(n.text)) out.push_back({0, true, what + "함수 이름이 C 식별자가 아님"}); break;
        default: break;
        }
        if (lkHasInput(n.kind)) {   // 아무 데서도 오지 않는 노드는 실행되지 않는다
            bool in = false;
            for (auto& l : s.links) in = in || l.to == n.id;
            if (!in) out.push_back({0, false, what + "들어오는 연결선이 없어 실행되지 않음"});
        }
    }
}

std::vector<Issue> runLint(const Document& d, const Screen& s, const LintView& view) {
    const std::map<int, Rect>& coords = view.coords;
    std::vector<Issue> out;
    std::set<std::string> names;
    auto rectOf = [&](int id) -> const Rect* {
        auto it = coords.find(id);
        return it == coords.end() ? nullptr : &it->second;
    };
    for (auto& w : s.widgets) {
        const TypeInfo& ti = typeInfo(w.type);
        if (!validIdent(w.name))
            out.push_back({w.id, true, "이름이 C 식별자가 아님"});
        else if (names.count(w.name))
            out.push_back({w.id, true, "이름 중복"});
        names.insert(w.name);
        if (d.langs.size() > 1)
            if (const std::string* src = trSource(w))
                if (!src->empty())
                    for (size_t i = 1; i < d.langs.size(); i++)
                        if (i - 1 >= w.tr.size() || w.tr[i - 1].empty()) { out.push_back({w.id, false, "번역 없음: " + d.langs[i]}); break; }
        if (!w.bind.empty()) {
            const Var* v = findVar(d, w.bind);
            if (!v) out.push_back({w.id, true, "없는 변수 " + w.bind + "에 바인딩됨"});
            else if (!bindFits(w.type, v->kind) || (w.type == WType::Label && v->kind == VK_COLOR))
                out.push_back({w.id, true, std::string(varKindKo(v->kind)) + " 변수 " + v->name + "는 이 위젯의 값에 바인딩할 수 없음"});
        }
        {   // 범위·선택지·색 바인딩: 있는 변수이고 종류가 맞는가
            struct B { const std::string* n; bool ok; const char* what; };
            const Var* mn = findVar(d, w.bindMin);
            const Var* mx = findVar(d, w.bindMax);
            const Var* op = findVar(d, w.bindOpts);
            const Var* co = findVar(d, w.bindColor);
            const B bs[] = {{&w.bindMin, mn && mn->kind == VK_INT, "최소 바인딩: 정수 변수"}, {&w.bindMax, mx && mx->kind == VK_INT, "최대 바인딩: 정수 변수"},
                            {&w.bindOpts, op && op->kind == VK_STRING, "선택지 바인딩: 문자열 변수"}, {&w.bindColor, co && co->kind == VK_COLOR, "색 바인딩: 색 변수"}};
            for (const B& b : bs)
                if (!b.n->empty() && !b.ok) out.push_back({w.id, true, std::string(b.what) + "가 아님 (" + *b.n + ")"});
        }
        for (int k = 0; k < SB_COUNT; k++)
            if (!w.sb[k].var.empty() && !findVar(d, w.sb[k].var)) out.push_back({w.id, true, std::string(sbLv(k)) + " 조건: 없는 변수 " + w.sb[k].var});
        eventIssues(d, s, w.id, w.events, out);

        const Rect* r = rectOf(w.id);
        const Rect* p = rectOf(w.parent);
        if (r && p && !w.hidden && !isPage(w.type)) {   // 안 보이는 탭 페이지·타일은 담는 위젯 옆에 비켜 있다
            int over = std::max({p->x1 - r->x1, r->x2 - p->x2, p->y1 - r->y1, r->y2 - p->y2});
            if (over > 0)
                out.push_back({w.id, true, (w.parent ? "부모 밖으로 " : "화면 밖으로 ") + std::to_string(over) + "px 나감"});
        }
        if (r && ti.touch && !w.hidden && !(w.type == WType::Arc && w.checked)) {
            int m = std::min(rw(*r), rh(*r));
            int need = (w.type == WType::Slider) ? 0 : 32;
            if (m < need)
                out.push_back({w.id, false, "터치 영역 " + std::to_string(m) + "px — 32px 이상 권장"});
        }
        // 기본 글꼴에도, 함께 내보낼 한글 글꼴에도 없는 글자
        // 원형 화면: 네 귀가 원 밖이면 보이지 않는다
        if (d.round && d.resW == d.resH && r && !w.hidden && w.type != WType::Arc && w.type != WType::Spinner && w.type != WType::Led &&
            w.type != WType::Modal && !isPage(w.type)) {
            const bool disc = w.type == WType::Container && w.style.has(ST_DEFAULT, SP_RADIUS) && w.style.value(ST_DEFAULT, SP_RADIUS, 0) * 2 >= std::min(rw(*r), rh(*r));
            const double c = d.resW * 0.5;
            const double dx = std::max(std::abs(r->x1 - c), std::abs(r->x2 + 1 - c)), dy = std::max(std::abs(r->y1 - c), std::abs(r->y2 + 1 - c));
            if (!disc && dx * dx + dy * dy > (c + 1) * (c + 1)) out.push_back({w.id, false, "원형 화면 밖으로 모서리가 잘림"});
        }
        if ((w.type == WType::AnimImg || w.type == WType::ImageButton) && !w.hidden) {
            int missing = 0;
            const std::vector<std::string> names = imageNames(w);
            for (const std::string& n : names) missing += !image::find(d, n);
            if (names.empty() || (w.type == WType::ImageButton && w.text.empty())) out.push_back({w.id, false, "이미지가 없음 — 설정에서 이미지를 선택하세요"});
            else if (missing) out.push_back({w.id, true, "도면에 없는 이미지 " + std::to_string(missing) + "개"});
            const int kb = (int)names.size() * std::max(1, w.w) * std::max(1, w.h) * (d.depth == 16 ? 2 : 4) / 1024;
            if (kb > 512) out.push_back({w.id, false, "이미지들이 플래시 " + std::to_string(kb) + " KB를 차지함"});
        }
        if (w.type == WType::Canvas && !w.hidden) {
            const int kb = std::max(1, w.w) * std::max(1, w.h) * (d.depth == 16 ? 2 : 4) / 1024;
            if (kb > 64) out.push_back({w.id, false, "캔버스가 RAM " + std::to_string(kb) + " KB를 차지함"});
        }
        if (const Widget* gp = gridParentOf(s, w)) {   // 트랙 수보다 뒤의 셀
            const int nc = (int)parseTracks(gp->text2).size(), nr = (int)parseTracks(gp->text3).size();
            if (w.x2.cellCol + w.x2.cellColSpan > nc || w.x2.cellRow + w.x2.cellRowSpan > nr)
                out.push_back({w.id, false, "셀이 Grid(열 " + std::to_string(nc) + ", 행 " + std::to_string(nr) + ") 밖 — 마지막 트랙 안으로 놓임"});
        }
        if (w.type == WType::Spinbox) {
            long long lim = 1;
            for (int k = 0; k < std::clamp(w.x2.digits, 1, 10); k++) lim *= 10;
            if (w.maxv >= lim || -(long long)w.minv >= lim) out.push_back({w.id, false, "범위가 자릿수(" + std::to_string(w.x2.digits) + ")보다 큼 — 넘는 값은 잘림"});
        }
        if (w.type == WType::Image && !w.hidden) {
            const bool have = image::find(d, w.text) != nullptr;
            if (!have && w.text.empty() && w.text2.empty()) out.push_back({w.id, false, "이미지가 없음 — 파일을 드래그하거나 불러오세요"});
            if (have && !image::onSd(w)) {
                int iw, ih;
                image::size(d, w, iw, ih);
                const int kb = iw * ih * (d.depth == 16 ? 2 : 4) / 1024;
                if (kb > 512) out.push_back({w.id, false, "이미지가 플래시 " + std::to_string(kb) + " KB를 차지함 — SD 카드에 두는 것도 좋음"});
            }
        }
        int fsz, fid;
        resolveFont(s, w, ST_DEFAULT, fsz, fid);
        const auto* face = fontface::find(d, fid);
        if (face && !(*face)->file && !renderedTexts(w).empty()) {   // 이 PC에 없는 글꼴
            bool lack = false;
            for (const std::string* t : renderedTexts(w)) for (uint32_t cp : fontgen::decode(*t)) if (cp > 0x20 && !fontface::has(**face, cp) && !symbolOf(cp)) lack = true;
            if (lack) out.push_back({w.id, false, "글꼴 " + (*face)->name + "이(가) 이 PC에 없어 새 글자는 기본 글꼴로 나옴"});
        }
        if (w.type == WType::Label && !w.hidden && r && w.x2.fx < 2) {   // 그림 위 글자가 읽히는가
            const double share = image::hardToRead(d, s, w, coords, (uint32_t)view.styleValue(w.id, SP_TEXT_COLOR));
            if (share > 0.18) out.push_back({w.id, false, "이미지 위 글자의 " + std::to_string((int)(share * 100)) + "%가 잘 안 보임 — 텍스트 효과나 음영을 사용해 보세요"});
        }
        std::string missing;
        std::set<uint32_t> seen;
        for (const std::string* t : renderedTexts(w))
            for (uint32_t cp : fontgen::decode(*t))
                if (cp >= 0x20 && !fontgen::builtinHas(cp) && !fontgen::has(cp) && !(face && fontface::has(**face, cp)) && seen.insert(cp).second && seen.size() <= 4)
                    missing += (missing.empty() ? "" : " ") + fontgen::encode(cp);
        if (!missing.empty()) out.push_back({w.id, true, "글꼴에 없는 글자: " + missing});
        if (w.style.has(ST_DEFAULT, SP_BG_COLOR) && w.style.has(ST_DEFAULT, SP_BG_OPA) &&
            w.style.value(ST_DEFAULT, SP_BG_OPA, 0) == 0)
            out.push_back({w.id, false, "배경색을 지정했지만 불투명도가 0"});
    }
    // 형제끼리 겹침 (컨테이너처럼 다른 것을 담는 것은 제외)
    auto noOverlap = [&](const Widget& w) {
        // 시트를 다 덮는 그림은 배경이므로 겹침으로 치지 않는다
        const bool backdrop = w.type == WType::Image && w.parent == 0 && w.x <= 0 && w.y <= 0 && w.w >= d.resW && w.h >= d.resH;
        return w.hidden || backdrop || w.type == WType::Container || w.type == WType::Arc || w.type == WType::Modal || isPager(w.type) || isPage(w.type) || w.type == WType::Win;
    };
    for (size_t i = 0; i < s.widgets.size(); i++) {
        const Widget& a = s.widgets[i];
        if (noOverlap(a)) continue;
        const Rect* ra = rectOf(a.id);
        if (!ra) continue;
        for (size_t j = i + 1; j < s.widgets.size(); j++) {
            const Widget& b = s.widgets[j];
            if (b.parent != a.parent || noOverlap(b)) continue;
            const Rect* rb = rectOf(b.id);
            if (!rb) continue;
            if (ra->x1 <= rb->x2 && rb->x1 <= ra->x2 && ra->y1 <= rb->y2 && rb->y1 <= ra->y2) {
                // 아크 위 라벨처럼 의도된 겹침이 흔하므로 권고로만
                out.push_back({b.id, false, a.name + "와 겹침"});
            }
        }
    }
    eventIssues(d, s, 0, s.events, out);   // 시트의 이벤트
    logicIssues(d, s, out);
    logicIssues(d, d.common, out, true);   // 공통 로직은 어느 시트에서나 알린다
    std::stable_sort(out.begin(), out.end(), [](const Issue& x, const Issue& y) { return x.error > y.error; });
    return out;
}
