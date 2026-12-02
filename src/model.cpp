// 모델: 위젯 트리 조작과 질의(담기, 모달·탭 펼침, 번역, 글꼴 물려받기)
#include "model.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

void resolveFont(const Screen& s, const Widget& w, int state, int& size, int& face) {
    size = 0;
    face = -1;
    const Widget* p = &w;
    int st = state;
    while (p) {
        if (size <= 0) {
            if (p->style[st][SP_TEXT_FONT].set) size = p->style[st][SP_TEXT_FONT].v;
            else if (p->style[ST_DEFAULT][SP_TEXT_FONT].set) size = p->style[ST_DEFAULT][SP_TEXT_FONT].v;
        }
        if (face < 0) {
            if (p->style[st][SP_FACE].set) face = p->style[st][SP_FACE].v;
            else if (p->style[ST_DEFAULT][SP_FACE].set) face = p->style[ST_DEFAULT][SP_FACE].v;
        }
        if (size > 0 && face >= 0) return;
        st = ST_DEFAULT;
        p = p->parent ? findWidget(s, p->parent) : nullptr;
    }
    if (size <= 0) size = 14;
    if (face < 0) face = 0;
}

const Widget* flexParentOf(const Screen& s, const Widget& w) {
    const Widget* p = w.parent ? findWidget(s, w.parent) : nullptr;
    return p && p->type == WType::Container && p->x2.flex ? p : nullptr;
}

bool flexRow(int flex) { return flex == 1 || flex == 3; }

std::string* trSource(Widget& w) {
    switch (w.type) {
    case WType::Label: case WType::Button: case WType::Checkbox: case WType::TabPage: return &w.text;
    case WType::Dropdown: case WType::Roller: case WType::Textarea: return &w.text2;
    default: return nullptr;
    }
}

const std::string* trSource(const Widget& w) { return trSource(const_cast<Widget&>(w)); }

Document translatedDoc(const Document& d, int lang) {
    Document o = d;
    if (lang <= 0 || lang >= (int)d.langs.size()) return o;
    for (auto& s : o.screens)
        for (auto& w : s.widgets)
            if (std::string* t = trSource(w))
                if (lang - 1 < (int)w.tr.size() && !w.tr[lang - 1].empty()) *t = w.tr[lang - 1];
    return o;
}

void removeLang(Document& d, int lang) {
    if (lang <= 0 || lang >= (int)d.langs.size()) return;
    d.langs.erase(d.langs.begin() + lang);
    for (auto& s : d.screens)
        for (auto& w : s.widgets)
            if (lang - 1 < (int)w.tr.size()) w.tr.erase(w.tr.begin() + (lang - 1));
    if (d.langs.size() < 2) {   // 언어가 하나면 번역이 없는 것과 같다
        d.langs.clear();
        for (auto& s : d.screens) for (auto& w : s.widgets) w.tr.clear();
    }
}

bool canHold(const Screen& s, int parentId, WType child) {
    const Widget* p = parentId ? findWidget(s, parentId) : nullptr;
    if (parentId && !p) return false;
    if (child == WType::Modal) return !p;                       // 모달은 시트 바로 위에만
    if (child == WType::TabPage) return p && p->type == WType::Tabview;
    if (!p) return true;
    if (p->type == WType::Tabview) return false;                // 탭 뷰에는 탭 페이지만
    return typeInfo(p->type).canParent;
}

int modalOf(const Screen& s, int id) {
    for (const Widget* w = findWidget(s, id); w; w = w->parent ? findWidget(s, w->parent) : nullptr)
        if (w->type == WType::Modal) return w->id;
    return 0;
}

int tabIndex(const Screen& s, int pageId) {
    const Widget* pg = findWidget(s, pageId);
    if (!pg) return -1;
    int k = 0;
    for (const Widget& w : s.widgets) {
        if (w.parent != pg->parent || w.type != WType::TabPage) continue;
        if (w.id == pageId) return k;
        k++;
    }
    return -1;
}

int shownTab(const Screen& s, const Widget& tv, int sel) {
    for (const Widget* w = findWidget(s, sel); w; w = w->parent ? findWidget(s, w->parent) : nullptr)
        if (w->type == WType::TabPage && w->parent == tv.id) return tabIndex(s, w->id);
    int n = 0;
    for (const Widget& w : s.widgets) n += w.parent == tv.id && w.type == WType::TabPage;
    return std::clamp(tv.value, 0, std::max(0, n - 1));
}

bool editorShown(const Screen& s, int id, int sel) {
    const int open = modalOf(s, sel);
    for (const Widget* w = findWidget(s, id); w; w = w->parent ? findWidget(s, w->parent) : nullptr) {
        if (w->type == WType::Modal && w->id != open) return false;
        if (w->type == WType::TabPage) {
            const Widget* tv = findWidget(s, w->parent);
            if (tv && tabIndex(s, w->id) != shownTab(s, *tv, sel)) return false;
        }
    }
    return true;
}

std::string editorViewKey(const Screen& s, int sel) {
    std::string k = std::to_string(modalOf(s, sel));
    for (const Widget& w : s.widgets)
        if (w.type == WType::Tabview) k += "," + std::to_string(shownTab(s, w, sel));
    return k;
}

bool bindable(WType t) {
    return t == WType::Label || t == WType::Slider || t == WType::Bar || t == WType::Arc || t == WType::Roller || t == WType::Dropdown ||
           t == WType::Switch || t == WType::Checkbox;
}

// 라벨 글자에 %d가 하나 있으면 그 자리에 값을, 없으면 값만. %는 %%로 지킨다
std::string bindFormat(const Widget& w) {
    const std::string& t = w.text;
    const size_t at = t.find("%d");
    if (at == std::string::npos) return "%d";
    std::string o;
    for (size_t i = 0; i < t.size(); i++) {
        if (i == at) { o += "%d"; i++; continue; }
        if (t[i] == '%') o += "%%";
        else o += t[i];
    }
    return o;
}

static std::vector<const std::string*> renderedBase(const Widget& w);

std::vector<const std::string*> renderedTexts(const Widget& w) {
    std::vector<const std::string*> o = renderedBase(w);
    if (trSource(w)) for (auto& t : w.tr) if (!t.empty()) o.push_back(&t);   // 번역도 글꼴에 담는다
    return o;
}

static std::vector<const std::string*> renderedBase(const Widget& w) {
    switch (w.type) {
    case WType::Label:
        if (!w.bind.empty()) { static const std::string digits = "-0123456789"; return {&w.text, &digits}; }   // 묶인 값이 숫자로 나온다
        return {&w.text};
    case WType::Button: case WType::Checkbox: case WType::TabPage: return {&w.text};
    case WType::Dropdown: case WType::Roller: return {&w.text2};
    case WType::Textarea: return {&w.text, &w.text2};
    default: return {};   // 이미지의 글자는 C 이름이라 화면에 나오지 않는다
    }
}

int alignAnchor(int a, bool vertical, int parentSize, int size) {
    int k = vertical ? a / 3 : a % 3;
    if (k == 0) return 0;
    if (k == 1) return (parentSize - size) / 2;
    return parentSize - size;
}

// ───────────────────────── 트리 조작 ─────────────────────────
int widgetIndex(const Screen& s, int id) {
    for (int i = 0; i < (int)s.widgets.size(); i++)
        if (s.widgets[i].id == id) return i;
    return -1;
}

Widget* findWidget(Screen& s, int id) {
    int i = widgetIndex(s, id);
    return i < 0 ? nullptr : &s.widgets[i];
}

const Widget* findWidget(const Screen& s, int id) {
    int i = widgetIndex(s, id);
    return i < 0 ? nullptr : &s.widgets[i];
}

int widgetDepth(const Screen& s, int id) {
    int d = 0;
    const Widget* w = findWidget(s, id);
    while (w && w->parent) { d++; w = findWidget(s, w->parent); }
    return d;
}

bool isAncestor(const Screen& s, int anc, int id) {
    const Widget* w = findWidget(s, id);
    while (w && w->parent) {
        if (w->parent == anc) return true;
        w = findWidget(s, w->parent);
    }
    return false;
}

int subtreeEnd(const Screen& s, int index) {
    int id = s.widgets[index].id;
    int e = index + 1;
    while (e < (int)s.widgets.size() && isAncestor(s, id, s.widgets[e].id)) e++;
    return e;
}

bool isLastSibling(const Screen& s, int index) {
    int p = s.widgets[index].parent;
    for (int i = subtreeEnd(s, index); i < (int)s.widgets.size(); i++)
        if (s.widgets[i].parent == p) return false;
    return true;
}

bool validIdent(const std::string& s) {
    if (s.empty() || (!isalpha((unsigned char)s[0]) && s[0] != '_')) return false;
    for (char c : s)
        if (!isalnum((unsigned char)c) && c != '_') return false;
    static const std::set<std::string> kw = {
        "auto", "break", "case", "char", "const", "continue", "default", "do", "double", "else", "enum", "extern",
        "float", "for", "goto", "if", "inline", "int", "long", "register", "restrict", "return", "short", "signed",
        "sizeof", "static", "struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while"};
    return !kw.count(s);
}

// C 식별자로 다듬는다. 쓸 수 있는 글자가 하나도 없으면(예: 한글만) 빈 문자열
std::string sanitizeIdent(const std::string& in) {
    std::string o;
    bool any = false;
    for (char c : in) {
        if (isalnum((unsigned char)c)) { o += (char)tolower((unsigned char)c); any = true; }
        else if (c == '_') o += c;
        else if (!o.empty() && o.back() != '_') o += '_';
    }
    while (o.size() > 1 && o.back() == '_' && (in.empty() || in.back() != '_')) o.pop_back();
    if (!any) return "";
    if (isdigit((unsigned char)o[0])) o = "s_" + o;
    if (!validIdent(o)) o += "_";
    return o;
}

std::string uniqueName(const Screen& s, const std::string& base, int ignoreId) {
    auto taken = [&](const std::string& n) {
        for (auto& w : s.widgets)
            if (w.id != ignoreId && w.name == n) return true;
        return false;
    };
    if (!taken(base)) return base;
    for (int i = 2;; i++) {
        std::string n = base + "_" + std::to_string(i);
        if (!taken(n)) return n;
    }
}

static void applyTypeDefaults(Widget& w) {
    switch (w.type) {
    case WType::Label: w.text = "Label"; w.autoSize = true; break;
    case WType::Button: w.text = "Button"; break;
    case WType::Checkbox: w.text = "Option"; w.autoSize = true; break;
    case WType::Slider: case WType::Bar: w.value = 40; break;
    case WType::Arc: w.value = 60; break;
    case WType::Dropdown: w.text2 = "Option 1\nOption 2\nOption 3"; break;
    case WType::Roller: w.text2 = "00\n15\n30\n45"; break;
    case WType::Textarea: w.text2 = "Type here"; w.checked = true; break;
    case WType::Led: w.checked = true; break;
    case WType::Modal:   // 어두운 막: 모양은 스타일이라 고칠 수 있다
        w.checked = true;
        w.style[ST_DEFAULT][SP_BG_COLOR] = {true, 0x000000};
        w.style[ST_DEFAULT][SP_BG_OPA] = {true, 128};
        w.style[ST_DEFAULT][SP_BORDER_WIDTH] = {true, 0};
        w.style[ST_DEFAULT][SP_RADIUS] = {true, 0};
        w.style[ST_DEFAULT][SP_PAD] = {true, 0};
        break;
    case WType::TabPage: w.text = "Tab"; break;
    case WType::Qrcode: w.text = "https://lvgl.io"; w.color = 0x000000; break;
    case WType::Scale: w.value = 60; w.checked = true; w.color = 0xE53935; break;
    case WType::Chart: w.text2 = "20,45,30,70,55,80,65"; break;
    default: break;
    }
}

int addWidget(Document& d, Screen& s, WType t, int parent, int x, int y, int w, int h) {
    Widget nw;
    nw.id = d.nextId++;
    nw.parent = parent;
    nw.type = t;
    for (int k = 1;; k++) {   // btn_1, btn_2 … 시트 안에서 비어 있는 가장 작은 번호
        nw.name = std::string(typeInfo(t).abbr) + "_" + std::to_string(k);
        if (uniqueName(s, nw.name) == nw.name) break;
    }
    nw.x = x; nw.y = y; nw.w = w; nw.h = h;
    applyTypeDefaults(nw);
    int at = (int)s.widgets.size();
    if (parent) {
        int pi = widgetIndex(s, parent);
        if (pi >= 0) at = subtreeEnd(s, pi);
    }
    s.widgets.insert(s.widgets.begin() + at, nw);
    if (t == WType::Modal) {   // 모달은 화면 전체. 안에 가운데 판과 제목, 닫기 버튼을 함께 놓는다
        Widget* m = findWidget(s, nw.id);
        const int pw = std::max(w, 160), ph = std::max(h, 100);
        m->x = 0; m->y = 0; m->w = d.resW; m->h = d.resH; m->align = 0;
        const int panel = addWidget(d, s, WType::Container, nw.id, 0, 0, pw, ph);
        findWidget(s, panel)->align = 4;
        const int title = addWidget(d, s, WType::Label, panel, 0, 4, 80, 20);
        findWidget(s, title)->text = "Title";
        findWidget(s, title)->align = 1;
        const int close = addWidget(d, s, WType::Button, panel, 0, -4, 90, 36);
        Widget* cb = findWidget(s, close);
        cb->text = "Close";
        cb->align = 7;
        EventBind e;
        e.code = EV_CLICKED;
        e.act = ACT_HIDE;
        e.target = nw.id;
        cb->events.push_back(e);
    } else if (t == WType::Tabview) {
        for (int k = 1; k <= 3; k++) {
            const int pg = addWidget(d, s, WType::TabPage, nw.id, 0, 0, 0, 0);
            findWidget(s, pg)->text = "Tab " + std::to_string(k);
        }
    }
    return nw.id;
}

void deleteWidget(Screen& s, int id) {
    int i = widgetIndex(s, id);
    if (i < 0) return;
    s.widgets.erase(s.widgets.begin() + i, s.widgets.begin() + subtreeEnd(s, i));
}

int duplicateWidget(Document& d, Screen& s, int id) {
    int i = widgetIndex(s, id);
    if (i < 0) return 0;
    int e = subtreeEnd(s, i);
    std::vector<Widget> copy(s.widgets.begin() + i, s.widgets.begin() + e);
    std::map<int, int> remap;
    for (auto& w : copy) remap[w.id] = d.nextId++;
    for (auto& w : copy) {
        w.id = remap[w.id];
        if (remap.count(w.parent)) w.parent = remap[w.parent];
        for (auto& e : w.events) if (remap.count(e.target)) e.target = remap[e.target];   // 함께 복제된 위젯을 가리키게
        w.name = uniqueName(s, w.name);
        s.widgets.push_back(w);  // 이름 충돌 검사를 위해 임시로 뒤에 추가
    }
    s.widgets.resize(s.widgets.size() - copy.size());
    copy[0].x += 12; copy[0].y += 12;
    copy[0].locked = false;
    if (copy[0].compId != 1)   // 인스턴스의 일부만 복제하면 보통 위젯
        for (auto& w : copy) if (w.compName == copy[0].compName) { w.compName.clear(); w.compId = 0; }
    s.widgets.insert(s.widgets.begin() + e, copy.begin(), copy.end());
    return copy[0].id;
}

void moveZ(Screen& s, int id, int dir) {
    int i = widgetIndex(s, id);
    if (i < 0) return;
    int p = s.widgets[i].parent;
    std::vector<int> sib;  // 같은 부모의 형제 시작 인덱스
    for (int k = 0; k < (int)s.widgets.size(); k++)
        if (s.widgets[k].parent == p) sib.push_back(k);
    int pos = (int)(std::find(sib.begin(), sib.end(), i) - sib.begin());
    int target = pos;
    if (dir == -1) target = std::max(0, pos - 1);
    if (dir == 1) target = std::min((int)sib.size() - 1, pos + 1);
    if (dir == -2) target = 0;
    if (dir == 2) target = (int)sib.size() - 1;
    moveSiblingTo(s, id, target);
}

std::vector<int> chartPoints(const std::string& text) {
    std::vector<int> out;
    const char* p = text.c_str();
    while (*p && out.size() < 100) {
        char* e = nullptr;
        const long v = strtol(p, &e, 10);
        if (e == p) { p++; continue; }
        out.push_back((int)v);
        p = e;
    }
    return out;
}

bool moveSiblingTo(Screen& s, int id, int target) {
    int i = widgetIndex(s, id);
    if (i < 0) return false;
    int p = s.widgets[i].parent;
    std::vector<int> sib;  // 같은 부모의 형제 시작 인덱스
    for (int k = 0; k < (int)s.widgets.size(); k++)
        if (s.widgets[k].parent == p) sib.push_back(k);
    int pos = (int)(std::find(sib.begin(), sib.end(), i) - sib.begin());
    target = std::clamp(target, 0, (int)sib.size() - 1);
    if (target == pos) return false;
    // 하위 트리 묶음 단위로 재배열
    std::vector<std::vector<Widget>> blocks;
    for (int k : sib) blocks.emplace_back(s.widgets.begin() + k, s.widgets.begin() + subtreeEnd(s, k));
    auto blk = blocks[pos];
    blocks.erase(blocks.begin() + pos);
    blocks.insert(blocks.begin() + target, blk);
    int start = sib.front();
    int end = subtreeEnd(s, sib.back());
    std::vector<Widget> flat;
    for (auto& b : blocks) flat.insert(flat.end(), b.begin(), b.end());
    // 형제 사이에 끼어 있던 다른 항목은 없음(전위 순서) → 그대로 교체
    s.widgets.erase(s.widgets.begin() + start, s.widgets.begin() + end);
    s.widgets.insert(s.widgets.begin() + start, flat.begin(), flat.end());
    return true;
}

bool wantsClick(const Widget& w) {
    return !w.events.empty() && (w.type == WType::Label || w.type == WType::Image || w.type == WType::Bar || w.type == WType::Spinner);
}

int screenByName(const Document& d, const std::string& name) {
    for (size_t i = 0; i < d.screens.size(); i++) if (d.screens[i].name == name) return (int)i;
    return -1;
}
