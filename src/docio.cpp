// 도면 파일(.hg) 저장·불러오기와 템플릿 불러오기
#include "model.h"
#include "docio.h"
#include "platform.h"
#include "fontface.h"
#include "image.h"
#include "fontgen.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>

// ───────────────────────── 저장 / 불러오기 ─────────────────────────
static std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '\\') o += "\\\\";
        else if (c == '\t') o += "\\t";
        else if (c == '\n') o += "\\n";
        else o += c;
    }
    return o;
}

static std::string unesc(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            o += n == 't' ? '\t' : n == 'n' ? '\n' : n;
        } else o += s[i];
    }
    return o;
}

// 스타일 한 줄: 태그 상태 속성 값 [파트 [글자]]. 메인 파트이고 글자가 없으면 예전 도면과 같은 줄
static std::string styleLines(const char* tag, const StyleSet& s) {
    std::string o;
    for (const auto& i : s.items) {
        const int part = StyleSet::partOf(i.key);
        o += std::string(tag) + "\t" + stateKey(StyleSet::stateOf(i.key)) + "\t" + stylePropInfo(StyleSet::propOf(i.key)).key + "\t" + std::to_string(i.v);
        if (part != PT_MAIN || !i.s.empty()) o += std::string("\t") + partName(part);
        if (!i.s.empty()) o += "\t" + esc(i.s);
        o += "\n";
    }
    return o;
}

static void readStyleLine(const std::vector<std::string>& F, StyleSet& out) {
    const int st = stateFromKey(F[1]), p = propFromKey(F[2]);
    if (st < 0 || p < 0) return;
    int part = PT_MAIN;
    if (F.size() > 4)
        for (int k = 0; k < PT_COUNT; k++) if (F[4] == partName(k)) part = k;
    int v = atoi(F[3].c_str());
    const StylePropInfo& pi = stylePropInfo(p);
    if (p == SP_TEXT_FONT) {   // 기본 글꼴에 있는 크기 가운데 가장 가까운 것으로
        int best = 14;
        for (int k = 0; k < kFontSizeCount; k++)
            if (abs(kFontSizes[k] - v) < abs(best - v)) best = kFontSizes[k];
        v = best;
    } else if (!pi.color && pi.kind != SK_IMAGE) {
        v = std::clamp(v, pi.minv, pi.maxv);
    }
    out.setKey(StyleSet::key(st, p, part), v, F.size() > 5 ? unesc(F[5]) : std::string());
}

// 이벤트 한 줄: tag 종류 콜백 [이동 효과 ms 동작 대상 변수 값 [식 [지연 속성 시간 이징 대상2]]]
static std::string eventLine(const char* tag, const EventBind& e) {
    char b[160];
    std::string o = std::string(tag) + "\t" + eventKey(e.code) + "\t" + esc(e.cb);
    const EventBind dflt;
    const bool tail = e.animDelay || e.prop || e.dur != dflt.dur || e.ease != dflt.ease || e.target2;
    const bool more = e.anim != TR_NONE || e.animMs != 300 || e.act != ACT_NONE || tail;
    if (!e.go.empty() || more) o += "\t" + esc(e.go);
    if (more) {
        snprintf(b, sizeof b, "\t%s\t%d\t%s\t%d\t", transKey(e.anim), e.animMs, actKey(e.act), e.target);
        o += b + esc(e.var) + "\t" + std::to_string(e.val);
        if (!e.expr.empty() || tail) o += "\t" + esc(e.expr);
        if (tail) {
            snprintf(b, sizeof b, "\t%d\t%d\t%d\t%d\t%d", e.animDelay, e.prop, e.dur, e.ease, e.target2);
            o += b;
        }
    }
    return o + "\n";
}

// 로직 플로우: 노드 한 줄(+ 동작), 연결선 한 줄
static std::string logicLines(const Screen& s) {
    char b[256];
    std::string o;
    for (auto& n : s.nodes) {
        snprintf(b, sizeof b, "n\t%d\t%s\t%d\t%d\t%d\t%s\t%d\t%d\t", n.id, lkKey(n.kind), n.x, n.y, n.widget, eventKey(n.code), n.ms, n.repeat ? 1 : 0);
        o += b + esc(n.expr) + "\t" + esc(n.var) + "\t" + esc(n.text);
        for (auto& c : n.cases) o += "\t" + esc(c);
        o += "\n";
        if (n.kind == LK_ACTION || n.kind == LK_GOTO) o += eventLine("na", n.act);
    }
    for (auto& l : s.links) {
        snprintf(b, sizeof b, "nl\t%d\t%d\t%d\n", l.from, l.out, l.to);
        o += b;
    }
    return o;
}

static std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> f;
    size_t st = 0;
    for (size_t i = 0; i <= line.size(); i++)
        if (i == line.size() || line[i] == '\t') { f.push_back(line.substr(st, i - st)); st = i + 1; }
    return f;
}

std::string serializeDocument(const Document& d, bool withData) {
    std::string o = "HG\t1\tHigenis Studio\n";
    char b[128];
    o += "project\t" + esc(d.project) + "\n";
    snprintf(b, sizeof b, "res\t%d\t%d\t%d\n", d.resW, d.resH, d.depth); o += b;
    snprintf(b, sizeof b, "theme\t%d\t%06X\n", d.dark ? 1 : 0, d.primary); o += b;
    if (d.round) o += "round\t1\n";
    if (!d.about.empty()) o += "about\t" + esc(d.about) + "\n";
    if (!d.credit.empty()) o += "credit\t" + esc(d.credit) + "\n";
    const Board def;
    for (int i = 0; i < kBoardFieldCount; i++)
        if (d.board.*kBoardFields[i].p != def.*kBoardFields[i].p) {
            snprintf(b, sizeof b, "board\t%s\t%d\n", kBoardFields[i].key, d.board.*kBoardFields[i].p);
            o += b;
        }
    // 어느 부품도 쓰지 않는 그림은 파일에 남기지 않는다
    for (auto& a : d.images) {
        bool used = false;
        for (auto& sc : d.screens) for (auto& w : sc.widgets) if (usesImage(w, a->name)) used = true;
        if (!used) continue;
        o += "image\t" + esc(a->name) + "\t" + esc(a->file) + "\t";
        if (withData) o += a->b64;
        else { snprintf(b, sizeof b, "%p", (const void*)a.get()); o += b; }
        o += "\n";
    }
    if (!d.fonts.empty()) {
        const fontgen::Plan pl = withData ? fontgen::plan(d) : fontgen::Plan();
        for (auto& f : d.fonts) {
            bool used = false;
            for (auto& sc : d.screens) for (auto& w : sc.widgets) for (auto& i : w.style.items) if (StyleSet::propOf(i.key) == SP_FACE && i.v == f->id) used = true;
            if (!used) continue;
            int a = 0, de = 0, g = 0;
            float em = 1000;
            const fonthint::Font* src = f->file ? f->file.get() : f->pack.get();
            if (src) { fonthint::vmetrics(src, a, de, g); em = fonthint::unitsPerEm(src); }
            o += "font\t" + std::to_string(f->id) + "\t" + esc(f->name) + "\t" + esc(f->key) + "\t" + std::to_string(f->index);
            snprintf(b, sizeof b, "\t%d\t%d\t%d\n", (int)em, a, de);
            o += b;
            if (!withData || (!f->key.empty() && f->key[0] == '@')) continue;   // 함께 든 글꼴은 윤곽을 담지 않아도 된다
            std::set<uint32_t> cps;
            for (auto& [k, v] : pl.faces) if (k.first == f->id) cps.insert(v.begin(), v.end());
            o += fontface::packLines(*f, std::vector<uint32_t>(cps.begin(), cps.end()));
        }
    }
    snprintf(b, sizeof b, "nextid\t%d\n", d.nextId); o += b;
    for (auto& v : d.vars) {   // 정수는 예전 모양 그대로, 다른 종류는 뒤에 종류와 값을 붙인다
        o += "var\t" + esc(v.name);
        switch (v.kind) {
        case VK_FLOAT: snprintf(b, sizeof b, "\t0\t0\t0\tfloat\t%.9g\t%.9g\t%.9g\n", v.finit, v.fmin, v.fmax); o += b; break;
        case VK_BOOL: snprintf(b, sizeof b, "\t%d\t0\t1\tbool\n", v.init ? 1 : 0); o += b; break;
        case VK_STRING: snprintf(b, sizeof b, "\t0\t0\t0\tstring\t%d\t", v.len); o += b + esc(v.sinit) + "\n"; break;
        case VK_COLOR: snprintf(b, sizeof b, "\t%06X\t0\t0\tcolor\n", v.init & 0xFFFFFF); o += b; break;
        default: snprintf(b, sizeof b, "\t%d\t%d\t%d\n", v.init, v.minv, v.maxv); o += b; break;
        }
    }
    if (!d.themes.empty()) { o += "themes"; for (auto& t : d.themes) o += "\t" + esc(t); o += "\n"; }
    for (auto& c : d.colors) {
        o += "color\t" + esc(c.name);
        snprintf(b, sizeof b, "\t%06X", c.rgb & 0xFFFFFF); o += b;
        for (size_t t = 1; t < d.themes.size(); t++) { snprintf(b, sizeof b, "\t%06X", themeColor(c, (int)t) & 0xFFFFFF); o += b; }
        o += "\n";
    }
    if (!d.langs.empty()) { o += "langs"; for (auto& l : d.langs) o += "\t" + esc(l); o += "\n"; }
    for (auto& s : d.styles) {
        o += "style\t" + esc(s.name) + (s.parent.empty() ? "" : "\t" + esc(s.parent)) + "\n";
        o += styleLines("ss", s.v);
    }
    for (int v : d.guidesV) o += "guide\tv\t" + std::to_string(v) + "\n";
    for (int v : d.guidesH) o += "guide\th\t" + std::to_string(v) + "\n";
    if (!d.common.nodes.empty()) o += "common\n" + logicLines(d.common);   // 공통 로직(시트보다 먼저)
    std::vector<std::pair<const Screen*, bool>> blocks;   // 시트, 그다음 컴포넌트 정의
    for (auto& s : d.screens) blocks.push_back({&s, false});
    for (auto& c : d.comps) blocks.push_back({&c, true});
    for (auto& [sp, isComp] : blocks) {
        const Screen& s = *sp;
        if (isComp) {
            o += "compdef\t" + esc(s.name) + "\n";
        } else {
            snprintf(b, sizeof b, "\t%d\t%06X", s.bgSet ? 1 : 0, s.bg);
            o += "screen\t" + esc(s.name) + b;
            if (!s.next.empty()) o += "\t" + esc(s.next) + "\t" + std::to_string(s.nextMs);   // 저절로 넘어가기
            if (!s.next.empty() && (s.nextAnim != TR_NONE || s.nextAnimMs != 300)) o += std::string("\t") + transKey(s.nextAnim) + "\t" + std::to_string(s.nextAnimMs);
            o += "\n";
            if (s.keep) o += "keep\t1\n";
            for (auto& e : s.events) o += eventLine("se", e);
            o += logicLines(s);
        }
        for (auto& w : s.widgets) {
            o += "w\t" + std::to_string(w.id) + "\t" + std::to_string(w.parent) + "\t" + typeInfo(w.type).key + "\t" +
                 esc(w.name);
            snprintf(b, sizeof b, "\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t", w.x, w.y, w.w, w.h, w.align, w.autoSize, w.hidden);
            o += b;
            o += esc(w.text) + "\t" + esc(w.text2);
            snprintf(b, sizeof b, "\t%d\t%d\t%d\t%d\t%06X", w.value, w.minv, w.maxv, w.checked, w.color);
            o += b;
            if (!w.text3.empty()) o += "\t" + esc(w.text3);   // 셋째 글자는 있을 때만(옛 도면과 같은 줄)
            o += "\n";
            o += styleLines("s", w.style);
            {
                Extra cur = w.x2, dx;
                for (int i = 0; i < kExtraFieldCount; i++)
                    if (kExtraFields[i].get(cur) != kExtraFields[i].get(dx)) {
                        snprintf(b, sizeof b, "x\t%s\t%d\n", kExtraFields[i].key, kExtraFields[i].get(cur));
                        o += b;
                    }
            }
            if (w.locked) o += "lock\t1\n";
            for (auto& e : w.events) o += eventLine("e", e);
            if (!w.bind.empty()) o += "bind\t" + esc(w.bind) + "\n";
            if (!w.bindMin.empty()) o += "bindmin\t" + esc(w.bindMin) + "\n";
            if (!w.bindMax.empty()) o += "bindmax\t" + esc(w.bindMax) + "\n";
            if (!w.bindOpts.empty()) o += "bindopts\t" + esc(w.bindOpts) + "\n";
            if (!w.bindColor.empty()) o += "bindcolor\t" + esc(w.bindColor) + "\t" + std::to_string(w.bindColorProp) + "\n";
            for (int k = 0; k < SB_COUNT; k++)
                if (!w.sb[k].var.empty()) o += std::string("if\t") + sbKey(k) + "\t" + esc(w.sb[k].var) + "\t" + sboKey(w.sb[k].op) + "\t" + std::to_string(w.sb[k].val) + "\n";
            if (!w.styleName.empty()) o += "use\t" + esc(w.styleName) + "\n";
            if (!w.compName.empty()) o += "comp\t" + esc(w.compName) + "\t" + std::to_string(w.compId) + "\n";
            for (size_t i = 0; i < w.tr.size(); i++)
                if (!w.tr[i].empty()) o += "tr\t" + std::to_string(i + 1) + "\t" + esc(w.tr[i]) + "\n";
            for (auto& m : w.motions) {
                snprintf(b, sizeof b, "m\t%s\t%d\t%d\t%s\t%d\t%d\t%d\n", motionInfo(m.kind).key, m.delay, m.dur, motionEaseKey(m.ease), m.dir, m.amount, m.repeat ? 1 : 0);
                o += b;
            }
        }
    }
    return o;
}

bool saveDocument(const Document& d, const std::wstring& path, std::string& err) {
    const std::string o = serializeDocument(d);
    const std::wstring tmp = path + L".tmp";   // 다 쓴 뒤에 바꿔치기해서, 도중에 실패해도 원본이 남는다
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    if (!f) { err = "파일을 쓸 수 없음"; return false; }
    const bool wrote = fwrite(o.data(), 1, o.size(), f) == o.size();
    const bool closed = fclose(f) == 0;
    if (!wrote || !closed || !replaceFile(tmp, path)) {
        _wremove(tmp.c_str());
        err = "파일을 쓸 수 없음";
        return false;
    }
    return true;
}

bool loadDocument(Document& out, const std::wstring& path, std::string& err) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) { err = "파일을 열 수 없음"; return false; }
    std::string data;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) data.append(buf, n);
    fclose(f);
    Document d;
    d.screens.clear();
    Screen* cs = nullptr;
    Widget* cw = nullptr;
    std::shared_ptr<FontAsset> cf;
    size_t st = 0;
    bool header = false;
    while (st < data.size()) {
        size_t e = data.find('\n', st);
        if (e == std::string::npos) e = data.size();
        std::string line = data.substr(st, e - st);
        st = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        auto F = splitTabs(line);
        const std::string& k = F[0];
        auto I = [&](size_t i) { return i < F.size() ? atoi(F[i].c_str()) : 0; };
        auto H = [&](size_t i) { return i < F.size() ? (int)strtol(F[i].c_str(), nullptr, 16) : 0; };
        auto S = [&](size_t i) { return i < F.size() ? unesc(F[i]) : std::string(); };
        if (k == "HG" || k == "VELLUM") header = true;
        else if (k == "project") d.project = S(1);
        else if (k == "res") { d.resW = I(1); d.resH = I(2); d.depth = I(3); }
        else if (k == "theme") { d.dark = I(1) != 0; d.primary = H(2); }
        else if (k == "round") d.round = I(1) != 0;
        else if (k == "about") d.about = S(1);
        else if (k == "credit") d.credit = S(1);
        else if (k == "board") {
            for (int i = 0; i < kBoardFieldCount; i++) if (F.size() > 2 && F[1] == kBoardFields[i].key) d.board.*kBoardFields[i].p = I(2);
        } else if (k == "image" && F.size() >= 4) {
            const std::string nm = sanitizeIdent(S(1));
            if (!nm.empty() && !image::find(d, nm))
                if (auto a = image::fromBytes(image::unbase64(F[3]), nm, S(2))) d.images.push_back(a);
        }
        else if (k == "font" && F.size() >= 8) {
            auto f = fontface::open(S(3), std::max(0, I(4)), S(2));
            f->id = I(1);
            f->pack = std::shared_ptr<fonthint::Font>(fonthint::newPack((float)std::max(1, I(5)), I(6), I(7)), fonthint::close);
            if (f->id > 0 && !fontface::find(d, f->id)) { d.fonts.push_back(f); cf = f; } else cf.reset();
        } else if (k == "fg" && cf && F.size() >= 4) fontface::unpackLine(*cf, F[1], F[2], F[3]);
        else if (k == "nextid") d.nextId = I(1);
        else if (k == "langs") { d.langs.clear(); for (size_t i = 1; i < F.size(); i++) d.langs.push_back(S(i)); }
        else if (k == "themes") { d.themes.clear(); for (size_t i = 1; i < F.size(); i++) d.themes.push_back(S(i)); }
        else if (k == "color" && F.size() >= 3) { NamedColor c; c.name = S(1); c.rgb = H(2); for (size_t i = 3; i < F.size(); i++) c.alt.push_back(H(i)); d.colors.push_back(c); }
        else if (k == "style" && F.size() >= 2) { d.styles.push_back({}); d.styles.back().name = S(1); d.styles.back().parent = S(2); }
        else if (k == "ss" && !d.styles.empty() && F.size() >= 4) readStyleLine(F, d.styles.back().v);
        else if (k == "var" && F.size() >= 2) {
            Var v;
            v.name = S(1); v.init = I(2); v.minv = I(3); v.maxv = I(4);
            for (int t = 0; t < VK_COUNT; t++) if (F.size() > 5 && F[5] == varKindKey(t)) v.kind = t;
            if (v.kind == VK_FLOAT) { v.finit = atof(S(6).c_str()); v.fmin = atof(S(7).c_str()); v.fmax = atof(S(8).c_str()); }
            if (v.kind == VK_BOOL) { v.init = v.init ? 1 : 0; v.minv = 0; v.maxv = 1; }
            if (v.kind == VK_STRING) { v.len = std::clamp(I(6), 2, 4096); v.sinit = S(7); }
            if (v.kind == VK_COLOR) v.init = H(2);
            d.vars.push_back(v);
        }
        else if (k == "guide" && F.size() >= 3) (S(1) == "v" ? d.guidesV : d.guidesH).push_back(I(2));
        else if (k == "common") { cs = &d.common; cw = nullptr; }   // 공통 로직
        else if (k == "screen") {
            d.screens.push_back({});
            cs = &d.screens.back();
            cs->name = S(1); cs->bgSet = I(2) != 0; cs->bg = H(3);
            cs->next = S(4); cs->nextMs = std::clamp(I(5), 0, 600000);
            for (int t = 0; t < TR_COUNT; t++) if (F.size() > 6 && F[6] == transKey(t)) cs->nextAnim = t;
            if (F.size() > 7) cs->nextAnimMs = std::clamp(I(7), 0, 10000);
            cw = nullptr;
        } else if (k == "w" && cs && F.size() >= 19) {
            Widget w;
            w.id = I(1); w.parent = I(2);
            int t = typeFromKey(F[3].c_str());
            if (t < 0) continue;
            w.type = (WType)t; w.name = S(4);
            w.x = I(5); w.y = I(6); w.w = I(7); w.h = I(8); w.align = std::clamp(I(9), 0, 8);
            w.autoSize = I(10) != 0; w.hidden = I(11) != 0;
            w.text = S(12); w.text2 = S(13);
            w.value = I(14); w.minv = I(15); w.maxv = I(16); w.checked = I(17) != 0; w.color = H(18);
            if (F.size() > 19) w.text3 = S(19);
            cs->widgets.push_back(w);
            cw = &cs->widgets.back();
        } else if (k == "s" && cw && F.size() >= 4) {
            readStyleLine(F, cw->style);
        } else if (k == "x" && cw && F.size() >= 3) {
            for (int i = 0; i < kExtraFieldCount; i++)
                if (F[1] == kExtraFields[i].key) kExtraFields[i].get(cw->x2) = std::clamp(I(2), kExtraFields[i].minv, kExtraFields[i].maxv);
        } else if (k == "lock" && cw) {
            cw->locked = I(1) != 0;
        } else if (k == "n" && cs && !cw && F.size() >= 12) {   // 로직 노드
            LogicNode n;
            n.id = I(1);
            for (int i = 0; i < LK_COUNT; i++) if (F[2] == lkKey(i)) n.kind = i;
            n.x = I(3); n.y = I(4); n.widget = I(5);
            for (int i = 0; i < EV_COUNT; i++) if (F[6] == eventKey(i)) n.code = i;
            n.ms = std::clamp(I(7), 0, 3600000); n.repeat = I(8) != 0;
            n.expr = S(9); n.var = S(10); n.text = S(11);
            for (size_t i = 12; i < F.size(); i++) n.cases.push_back(S(i));
            cs->nodes.push_back(n);
        } else if (k == "nl" && cs && !cw && F.size() >= 4) {
            cs->links.push_back({I(1), I(2), I(3)});
        } else if (((k == "e" && cw) || (k == "se" && cs && !cw) || (k == "na" && cs && !cw && !cs->nodes.empty())) && F.size() >= 3) {   // 위젯의 이벤트, 시트의 이벤트, 노드의 동작
            int c = -1;
            for (int i = 0; i < EV_COUNT; i++) if (F[1] == eventKey(i)) c = i;
            if (c >= 0) {
                EventBind e;
                e.code = c; e.cb = S(2); e.go = S(3);
                for (int t = 0; t < TR_COUNT; t++) if (F.size() > 4 && F[4] == transKey(t)) e.anim = t;
                if (F.size() > 5) e.animMs = std::clamp(I(5), 0, 10000);
                for (int a = 0; a < ACT_COUNT; a++) if (F.size() > 6 && F[6] == actKey(a)) e.act = a;
                e.target = I(7); e.var = S(8); e.val = I(9); e.expr = S(10);
                if (F.size() > 11) e.animDelay = std::clamp(I(11), 0, 60000);
                if (F.size() > 12) e.prop = std::max(0, I(12));
                if (F.size() > 13) e.dur = std::clamp(I(13), 0, 60000);
                if (F.size() > 14) e.ease = std::clamp(I(14), 0, ME_COUNT - 1);
                if (F.size() > 15) e.target2 = I(15);
                if (k == "na") cs->nodes.back().act = e;
                else (k == "e" ? cw->events : cs->events).push_back(e);
            }
        } else if (k == "keep" && cs && !cw) {
            cs->keep = I(1) != 0;
        } else if (k == "bind" && cw) {
            cw->bind = S(1);
        } else if (k == "bindmin" && cw) {
            cw->bindMin = S(1);
        } else if (k == "bindmax" && cw) {
            cw->bindMax = S(1);
        } else if (k == "bindopts" && cw) {
            cw->bindOpts = S(1);
        } else if (k == "bindcolor" && cw) {
            cw->bindColor = S(1); cw->bindColorProp = std::clamp(I(2), 0, 2);
        } else if (k == "if" && cw && F.size() >= 5) {   // 상태 조건
            for (int a = 0; a < SB_COUNT; a++)
                if (F[1] == sbKey(a)) {
                    StateBind& b = cw->sb[a];
                    b.var = S(2);
                    for (int o = 0; o < SBO_COUNT; o++) if (F[3] == sboKey(o)) b.op = o;
                    b.val = I(4);
                }
        } else if (k == "use" && cw) {
            cw->styleName = S(1);
        } else if (k == "comp" && cw) {
            cw->compName = S(1); cw->compId = I(2);
        } else if (k == "compdef") {
            d.comps.push_back({});
            cs = &d.comps.back();
            cs->name = S(1);
            cw = nullptr;
        } else if (k == "tr" && cw && F.size() >= 3) {
            const int i = I(1);
            if (i >= 1 && i < 64) { if ((int)cw->tr.size() < i) cw->tr.resize(i); cw->tr[i - 1] = S(2); }
        } else if (k == "m" && cw && F.size() >= 8) {   // 움직임
            int kind = -1, ease = ME_OUT;
            for (int i = 0; i < MO_COUNT; i++) if (F[1] == motionInfo(i).key) kind = i;
            for (int i = 0; i < ME_COUNT; i++) if (F[4] == motionEaseKey(i)) ease = i;
            if (kind >= 0) {
                Motion m;
                const MotionInfo& mi = motionInfo(kind);
                m.kind = kind;
                m.delay = std::clamp(I(2), 0, 600000);
                m.dur = std::clamp(I(3), 1, 60000);
                m.ease = ease;
                m.dir = std::clamp(I(5), 0, 3);
                m.amount = mi.amountKo ? std::clamp(I(6), mi.amountMin, mi.amountMax) : 0;
                m.repeat = I(7) != 0;
                cw->motions.push_back(m);
            }
        }
    }
    if (!header || d.screens.empty()) { err = "Higenis Studio 도면 파일(.hg)이 아님"; return false; }
    d.resW = std::clamp(d.resW, 16, 2048);
    d.resH = std::clamp(d.resH, 16, 2048);
    d.depth = d.depth == 32 ? 32 : 16;
    d.nextId = std::max(d.nextId, 1);
    {   // 보드 설정은 쓸 수 있는 범위로
        Board& bd = d.board;
        bd.driver = std::clamp(bd.driver, 0, 4); bd.rotation = std::clamp(bd.rotation, 0, 3); bd.touch = std::clamp(bd.touch, 0, 3); bd.sdmmc = std::clamp(bd.sdmmc, 0, 1);
        bd.buf = std::clamp(bd.buf, 0, 3); bd.period = std::clamp(bd.period, 5, 500); bd.mhz = std::clamp(bd.mhz, 1, 80); bd.sdmhz = std::clamp(bd.sdmhz, 1, 40);
    }
    for (auto& s : d.screens)
        for (auto& w : s.widgets) d.nextId = std::max(d.nextId, w.id + 1);
    // 번호 중복·없는 부모·순환 참조를 바로잡고, 전위 순서(부모 → 하위 트리)로 다시 놓는다
    for (auto& s : d.screens) {
        std::set<int> seen;
        for (auto& w : s.widgets) {
            if (w.id <= 0 || seen.count(w.id)) w.id = d.nextId++;
            if (!seen.count(w.parent) || !typeInfo(findWidget(s, w.parent)->type).canParent) w.parent = 0;
            seen.insert(w.id);
            if (w.maxv <= w.minv) w.maxv = w.minv + 1;
            w.w = std::clamp(w.w, 0, 8192);
            w.h = std::clamp(w.h, 0, 8192);
        }
        std::vector<Widget> flat;
        std::vector<int> stack = {0};
        while (!stack.empty()) {
            int p = stack.back();
            stack.pop_back();
            if (p) flat.push_back(*findWidget(s, p));
            for (int i = (int)s.widgets.size() - 1; i >= 0; i--)
                if (s.widgets[i].parent == p) stack.push_back(s.widgets[i].id);
        }
        s.widgets.swap(flat);
    }
    out = d;
    return true;
}

// ───────────────────────── 표준도 ─────────────────────────
std::vector<Standard> loadStandards(const std::wstring& dir) {
    std::vector<Standard> out;
    std::error_code ec;
    std::vector<std::wstring> files;
    for (auto it = std::filesystem::directory_iterator(dir, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
        if (it->path().extension() == L".hg" || it->path().extension() == L".vellum") files.push_back(it->path().wstring());
    std::sort(files.begin(), files.end());
    for (auto& f : files) {
        Standard s;
        std::string err;
        s.path = f;
        if (loadDocument(s.doc, f, err)) out.push_back(std::move(s));   // 깨진 파일은 건너뛴다
    }
    return out;
}
