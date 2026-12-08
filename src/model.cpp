// 모델: 위젯 트리 조작과 질의(담기, 모달·탭 펼침, 번역, 글꼴 물려받기)
#include "model.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <set>

// ───────────────────────── 스타일 값 모음 ─────────────────────────
const StyleSet::Item* StyleSet::find(uint32_t k) const {
    auto it = std::lower_bound(items.begin(), items.end(), k, [](const Item& a, uint32_t b) { return a.key < b; });
    return it != items.end() && it->key == k ? &*it : nullptr;
}
void StyleSet::setKey(uint32_t k, int v, const std::string& s) {
    auto it = std::lower_bound(items.begin(), items.end(), k, [](const Item& a, uint32_t b) { return a.key < b; });
    if (it != items.end() && it->key == k) { it->v = v; it->s = s; }
    else items.insert(it, Item{k, v, s});
}
void StyleSet::setStr(int st, int p, const std::string& s, int part) { setKey(key(st, p, part), 0, s); }
void StyleSet::unsetKey(uint32_t k) {
    auto it = std::lower_bound(items.begin(), items.end(), k, [](const Item& a, uint32_t b) { return a.key < b; });
    if (it != items.end() && it->key == k) items.erase(it);
}
bool StyleSet::any(int part, int st) const {
    for (const Item& i : items) if (partOf(i.key) == part && stateOf(i.key) == st) return true;
    return false;
}
bool StyleSet::operator==(const StyleSet& o) const {
    if (items.size() != o.items.size()) return false;
    for (size_t i = 0; i < items.size(); i++)
        if (items[i].key != o.items[i].key || items[i].v != o.items[i].v || items[i].s != o.items[i].s) return false;
    return true;
}
bool sameItem(const StyleSet::Item* a, const StyleSet::Item* b) { return a && b ? a->v == b->v && a->s == b->s : a == b; }
std::vector<uint32_t> styleKeys(const StyleSet& a, const StyleSet& b) {
    std::vector<uint32_t> out;
    size_t i = 0, j = 0;
    while (i < a.items.size() || j < b.items.size()) {
        if (j >= b.items.size() || (i < a.items.size() && a.items[i].key < b.items[j].key)) out.push_back(a.items[i++].key);
        else if (i >= a.items.size() || b.items[j].key < a.items[i].key) out.push_back(b.items[j++].key);
        else { out.push_back(a.items[i].key); i++; j++; }
    }
    return out;
}

void resolveFont(const Screen& s, const Widget& w, int state, int& size, int& face, int part) {
    size = 0;
    face = -1;
    if (part != PT_MAIN) {   // 파트에 정한 것이 먼저, 없으면 메인 파트처럼
        if (const StyleSet::Item* i = w.style.find(state, SP_TEXT_FONT, part)) size = i->v;
        else if (const StyleSet::Item* d = w.style.find(ST_DEFAULT, SP_TEXT_FONT, part)) size = d->v;
        if (const StyleSet::Item* i = w.style.find(state, SP_FACE, part)) face = i->v;
        else if (const StyleSet::Item* d = w.style.find(ST_DEFAULT, SP_FACE, part)) face = d->v;
    }
    const Widget* p = &w;
    int st = state;
    while (p) {
        if (size <= 0) {
            if (p->style.has(st, SP_TEXT_FONT)) size = p->style.value(st, SP_TEXT_FONT, 0);
            else if (p->style.has(ST_DEFAULT, SP_TEXT_FONT)) size = p->style.value(ST_DEFAULT, SP_TEXT_FONT, 0);
        }
        if (face < 0) {
            if (p->style.has(st, SP_FACE)) face = p->style.value(st, SP_FACE, 0);
            else if (p->style.has(ST_DEFAULT, SP_FACE)) face = p->style.value(ST_DEFAULT, SP_FACE, 0);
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

const Widget* gridParentOf(const Screen& s, const Widget& w) {
    const Widget* p = w.parent ? findWidget(s, w.parent) : nullptr;
    return p && isGridBox(*p) ? p : nullptr;
}

std::vector<GridTrack> parseTracks(const std::string& s) {
    std::vector<GridTrack> o;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == ',' || s[i] == '\t')) i++;
        size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != ',' && s[j] != '\t') j++;
        if (j > i) {
            std::string t = s.substr(i, j - i);
            for (char& c : t) c = (char)tolower((unsigned char)c);
            GridTrack k;
            if (t == "content" || t == "auto") k = {2, 0};
            else if (t.size() > 2 && t.compare(t.size() - 2, 2, "fr") == 0) k = {1, std::clamp(atoi(t.c_str()), 1, 100)};
            else k = {0, std::clamp(atoi(t.c_str()), 0, 4096)};
            if (o.size() < 64) o.push_back(k);
        }
        i = j;
    }
    if (o.empty()) o.push_back({1, 1});
    return o;
}

// 한 방향의 트랙: 크기와 시작 자리
static void lineUp(const std::vector<GridTrack>& tr, const std::vector<int>& content, int start, int total, int gap, int align, std::vector<int>& pos, std::vector<int>& size) {
    const int n = (int)tr.size();
    size.assign(n, 0);
    int used = gap * std::max(0, n - 1), frs = 0;
    for (int k = 0; k < n; k++) {
        if (tr[k].kind == 0) size[k] = tr[k].v;
        else if (tr[k].kind == 2) size[k] = content[k];
        else frs += tr[k].v;
        if (tr[k].kind != 1) used += size[k];
    }
    const int free = std::max(0, total - used);
    if (frs) {   // 남는 자리를 fr 비율로
        for (int k = 0; k < n; k++) if (tr[k].kind == 1) size[k] = free * tr[k].v / frs;
    }
    int off = 0, g = gap;
    const int left = frs ? 0 : free;
    switch (align) {
    case 1: off = left / 2; break;                                                   // CENTER
    case 2: off = left; break;                                                       // END
    case 3: off = left / (n + 1); g += left / (n + 1); break;                       // SPACE_EVENLY
    case 4: off = left / n / 2; g += left / n; break;                               // SPACE_AROUND
    case 5: if (n > 1) g += left / (n - 1); else off = left / 2; break;             // SPACE_BETWEEN
    default: break;
    }
    pos.assign(n, 0);
    int at = start + off;
    for (int k = 0; k < n; k++) { pos[k] = at; at += size[k] + g; }
}

GridLines gridLines(const Screen& s, const Widget& grid, const Rect& content, const std::map<int, Rect>& coords) {
    const std::vector<GridTrack> cols = parseTracks(grid.text2), rows = parseTracks(grid.text3);
    std::vector<int> cw(cols.size(), 0), rh2(rows.size(), 0);   // content 트랙: 스팬 1인 위젯의 그린 크기 중 큰 것
    for (const Widget& c : s.widgets) {
        if (c.parent != grid.id || c.hidden) continue;
        auto it = coords.find(c.id);
        if (it == coords.end()) continue;
        const int col = std::clamp(c.x2.cellCol, 0, (int)cols.size() - 1), row = std::clamp(c.x2.cellRow, 0, (int)rows.size() - 1);
        if (c.x2.cellColSpan <= 1) cw[col] = std::max(cw[col], rw(it->second));
        if (c.x2.cellRowSpan <= 1) rh2[row] = std::max(rh2[row], rh(it->second));
    }
    GridLines g;
    lineUp(cols, cw, content.x1, rw(content), grid.x2.flexGap, grid.x2.gridColAlign, g.x, g.w);
    lineUp(rows, rh2, content.y1, rh(content), grid.x2.flexGap, grid.x2.gridRowAlign, g.y, g.h);
    return g;
}

std::string* trSource(Widget& w) {
    switch (w.type) {
    case WType::Label: case WType::Button: case WType::Checkbox: case WType::TabPage: case WType::MenuPage: case WType::Menu: case WType::Win: return &w.text;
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
    if (isPage(child)) return p && pageType(p->type) == child;  // 페이지는 자기 형식의 담는 위젯에만
    if (!p) return true;
    if (isPager(p->type)) return false;                         // 탭 뷰·메뉴·타일 뷰에는 페이지만
    return typeInfo(p->type).canParent;
}

int modalOf(const Screen& s, int id) {
    for (const Widget* w = findWidget(s, id); w; w = w->parent ? findWidget(s, w->parent) : nullptr)
        if (w->type == WType::Modal) return w->id;
    return 0;
}

int pageIndex(const Screen& s, int pageId) {
    const Widget* pg = findWidget(s, pageId);
    if (!pg) return -1;
    int k = 0;
    for (const Widget& w : s.widgets) {
        if (w.parent != pg->parent || !isPage(w.type)) continue;
        if (w.id == pageId) return k;
        k++;
    }
    return -1;
}

std::vector<int> pagesOf(const Screen& s, int pagerId) {
    std::vector<int> o;
    for (const Widget& w : s.widgets) if (w.parent == pagerId && isPage(w.type)) o.push_back(w.id);
    return o;
}

int shownPage(const Screen& s, const Widget& pv, int sel) {
    for (const Widget* w = findWidget(s, sel); w; w = w->parent ? findWidget(s, w->parent) : nullptr)
        if (isPage(w->type) && w->parent == pv.id) return pageIndex(s, w->id);
    const int n = (int)pagesOf(s, pv.id).size();
    if (pv.type == WType::Menu) return pv.checked && n > 0 ? 0 : -1;   // 메뉴는 처음에 목록(옆 목록이면 첫 페이지)
    return std::clamp(pv.value, 0, std::max(0, n - 1));
}

bool editorShown(const Screen& s, int id, int sel) {
    const int open = modalOf(s, sel);
    for (const Widget* w = findWidget(s, id); w; w = w->parent ? findWidget(s, w->parent) : nullptr) {
        if (w->type == WType::Modal && w->id != open) return false;
        if (isPage(w->type)) {
            const Widget* tv = findWidget(s, w->parent);
            if (tv && pageIndex(s, w->id) != shownPage(s, *tv, sel)) return false;
        }
    }
    return true;
}

std::string editorViewKey(const Screen& s, int sel) {
    std::string k = std::to_string(modalOf(s, sel));
    for (const Widget& w : s.widgets)
        if (isPager(w.type)) k += "," + std::to_string(shownPage(s, w, sel));
    return k;
}

bool bindable(WType t) {
    return t == WType::Label || t == WType::Slider || t == WType::Bar || t == WType::Arc || t == WType::Roller || t == WType::Dropdown ||
           t == WType::Switch || t == WType::Checkbox || t == WType::Scale ||   // 스케일: 바늘 값
           t == WType::Spinbox || t == WType::Textarea;                          // 텍스트 영역: 문자열 변수
}

// 라벨 글자의 값 자리(%d, %s, %f, %.2f 중 맨 앞 하나)에 변수 값을, 없으면 값만. 자리는 변수 종류에 맞춰 바꾸고 나머지 %는 %%로 지킨다
std::string bindFormat(const Widget& w, int kind, int decimals) {
    std::string spec = "%d";
    if (kind == VK_STRING) spec = "%s";
    else if (kind == VK_FLOAT) spec = "%." + std::to_string(std::clamp(decimals, 0, 6)) + "f";
    const std::string& t = w.text;
    size_t at = std::string::npos, len = 0;
    for (size_t i = 0; i + 1 < t.size() && at == std::string::npos; i++) {
        if (t[i] != '%') continue;
        if (t[i + 1] == '%') { i++; continue; }
        // %[0+- ][폭][.자리]d|s|f  예: %d %02d %3d %+d %.1f %5.2f %s
        size_t j = i + 1;
        while (j < t.size() && (t[j] == '0' || t[j] == '+' || t[j] == '-' || t[j] == ' ')) j++;
        while (j < t.size() && j - i < 6 && t[j] >= '0' && t[j] <= '9') j++;
        if (j < t.size() && t[j] == '.') {
            j++;
            while (j < t.size() && j - i < 8 && t[j] >= '0' && t[j] <= '9') j++;
        }
        if (j >= t.size() || (t[j] != 'd' && t[j] != 's' && t[j] != 'f')) continue;
        at = i; len = j - i + 1;
        const std::string written = t.substr(i, len);
        // 종류에 맞으면 적은 틀(폭·채움·자리 수)을 따른다
        if (t[j] == 'd' && (kind == VK_INT || kind == VK_BOOL) && written.find('.') == std::string::npos) spec = written;
        else if (t[j] == 'f' && kind == VK_FLOAT) spec = written;
        else if (t[j] == 's' && kind == VK_STRING && written.find('.') == std::string::npos) spec = written;
    }
    if (at == std::string::npos) return spec;
    std::string o;
    for (size_t i = 0; i < t.size(); i++) {
        if (i == at) { o += spec; i += len - 1; continue; }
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
        if (!w.bind.empty()) { static const std::string digits = "-0123456789."; return {&w.text, &digits}; }   // 바인딩한 값이 숫자로 나온다
        return {&w.text};
    case WType::Button: case WType::Checkbox: case WType::TabPage: case WType::Menu: case WType::MenuPage: case WType::Win: case WType::Span: return {&w.text};
    case WType::Dropdown: case WType::Roller: case WType::ButtonMatrix: case WType::List: case WType::Table: return {&w.text2};
    case WType::Textarea: return {&w.text, &w.text2};
    case WType::Msgbox: return {&w.text, &w.text2, &w.text3};
    case WType::Calendar: {
        if (!w.checked) return {};
        static std::string days;
        if (days.empty()) for (int i = 0; i < 7; i++) days += koDayNames()[i];
        return {&days};
    }
    case WType::Scale: return {&w.text2};   // 눈금 숫자 대신 쓸 글자
    case WType::Spinbox: { static const std::string digits = "-+.0123456789"; return {&digits}; }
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

int addNode(Screen& s, int kind, int x, int y) {
    LogicNode n;
    for (auto& o : s.nodes) n.id = std::max(n.id, o.id);
    n.id++;
    n.kind = std::clamp(kind, 0, LK_COUNT - 1);
    n.x = x; n.y = y;
    switch (n.kind) {
    case LK_EVENT:   // 첫 버튼의 CLICKED(없으면 시트의 SCREEN_LOADED)
        n.code = EV_SCREEN_LOADED;
        for (auto& w : s.widgets) if (w.type == WType::Button) { n.widget = w.id; n.code = EV_CLICKED; break; }
        break;
    case LK_TIMER: n.ms = 1000; break;
    case LK_SWITCH: n.cases = {"", ""}; break;
    case LK_DELAY: n.ms = 500; break;
    case LK_LOOP: n.expr = "3"; break;
    case LK_COUNTER: n.ms = 3; break;
    case LK_CALL: n.text = "on_logic"; break;
    case LK_LOG: n.text = "log"; break;
    case LK_NOTE: n.text = "메모"; break;
    default: break;
    }
    s.nodes.push_back(n);
    return n.id;
}

void removeNode(Screen& s, int id) {
    s.links.erase(std::remove_if(s.links.begin(), s.links.end(), [&](const LogicLink& l) { return l.from == id || l.to == id; }), s.links.end());
    s.nodes.erase(std::remove_if(s.nodes.begin(), s.nodes.end(), [&](const LogicNode& n) { return n.id == id; }), s.nodes.end());
}

int nodeIndex(const Screen& s, int id) {
    for (size_t i = 0; i < s.nodes.size(); i++) if (s.nodes[i].id == id) return (int)i;
    return -1;
}
LogicNode* findNode(Screen& s, int id) {
    const int i = nodeIndex(s, id);
    return i < 0 ? nullptr : &s.nodes[i];
}
const LogicNode* findNode(const Screen& s, int id) {
    const int i = nodeIndex(s, id);
    return i < 0 ? nullptr : &s.nodes[i];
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

bool isGroupBox(const Widget& w) { return w.x2.group && w.type == WType::Container; }
bool keepsSquare(const Widget& w) { return w.type == WType::Scale && w.x2.sclMode < 2; }

std::vector<Widget> groupKids(const Screen& s, int id) {
    const int i = widgetIndex(s, id);
    if (i < 0) return {};
    return std::vector<Widget>(s.widgets.begin() + i + 1, s.widgets.begin() + subtreeEnd(s, i));
}

void scaleGroupKids(Screen& s, const std::vector<Widget>& kids0, double k) {
    auto sc = [&](int v) { return (int)std::lround(v * k); };
    auto scW = [&](int v) { return v > 0 ? std::max(1, sc(v)) : sc(v); };   // 굵기: 있던 선은 사라지지 않게
    for (const Widget& o : kids0) {
        Widget* w = findWidget(s, o.id);
        if (!w) continue;
        *w = o;
        if (!o.x2.ux) w->x = sc(o.x);
        if (!o.x2.uy) w->y = sc(o.y);
        if (!o.x2.uw) w->w = std::max(1, sc(o.w));
        if (!o.x2.uh) w->h = std::max(1, sc(o.h));
        if (o.x2.tabSize > 0) w->x2.tabSize = std::max(2, sc(o.x2.tabSize));   // 바늘 굵기, 탭 줄 크기
        for (StyleSet::Item& it : w->style.items) {
            switch (StyleSet::propOf(it.key)) {
            case SP_TEXT_FONT: {   // 쓸 수 있는 글자 크기 가운데 가까운 것
                const double want = it.v * k;
                int best = kFontSizes[0];
                for (int f = 0; f < kFontSizeCount; f++) if (std::fabs(kFontSizes[f] - want) < std::fabs(best - want)) best = kFontSizes[f];
                it.v = best;
                break;
            }
            case SP_RADIUS: if (it.v < 999) it.v = sc(it.v); break;   // 999: 원
            case SP_BORDER_WIDTH: case SP_ARC_WIDTH: case SP_LINE_WIDTH: case SP_OUTLINE_WIDTH: case SP_SHADOW:
            case SP_LINE_DASH_WIDTH: case SP_LINE_DASH_GAP:
                it.v = scW(it.v); break;
            case SP_PAD: case SP_PAD_TOP: case SP_PAD_BOTTOM: case SP_PAD_LEFT: case SP_PAD_RIGHT: case SP_PAD_ROW: case SP_PAD_COLUMN:
            case SP_MARGIN_TOP: case SP_MARGIN_BOTTOM: case SP_MARGIN_LEFT: case SP_MARGIN_RIGHT:
            case SP_OUTLINE_PAD: case SP_SHADOW_OFS_X: case SP_SHADOW_OFS_Y: case SP_SHADOW_SPREAD:
            case SP_TRANSLATE_X: case SP_TRANSLATE_Y: case SP_LETTER: case SP_LINE:
                it.v = sc(it.v); break;
            default: break;
            }
        }
    }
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
        w.style.set(ST_DEFAULT, SP_BG_COLOR, 0x000000);
        w.style.set(ST_DEFAULT, SP_BG_OPA, 128);
        w.style.set(ST_DEFAULT, SP_BORDER_WIDTH, 0);
        w.style.set(ST_DEFAULT, SP_RADIUS, 0);
        w.style.set(ST_DEFAULT, SP_PAD, 0);
        break;
    case WType::TabPage: w.text = "Tab"; break;
    case WType::Qrcode: w.text = "https://lvgl.io"; w.color = 0x000000; break;
    case WType::Scale: w.value = 60; w.checked = true; w.color = 0xE53935; break;
    case WType::Chart: w.text2 = "20,45,30,70,55,80,65"; break;
    case WType::AnimImg: w.checked = true; break;
    case WType::ButtonMatrix: w.text2 = "1|2|3\n4|5|6\n7|8|9\n*|0|#"; break;
    case WType::Calendar: {
        const time_t now = time(nullptr);
        tm t{};
        localtime_s(&t, &now);
        char b[16];
        snprintf(b, sizeof b, "%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
        w.text = b;
        break;
    }
    case WType::Canvas: w.color = 0xFFFFFF; break;
    case WType::Line: w.text2 = "0,50 40,10 80,40 120,0"; w.value = 4; w.checked = true; break;
    case WType::List:   // 소제목과 기호 붙은 항목(와이파이, 블루투스, 설정, 알림)
        w.text2 = "# Connect\n\xEF\x87\xAB Wi-Fi\n\xEF\x8A\x93 Bluetooth\n# Device\n\xEF\x80\x93 Settings\n\xEF\x83\xB3 Sound";
        break;
    case WType::Menu: w.text = "Settings"; break;
    case WType::MenuPage: w.text = "Page"; break;
    case WType::Msgbox: w.text = "Notice"; w.text2 = "Saved."; w.text3 = "OK"; w.checked = true; break;
    case WType::Span: w.text = "Temp \n24.5\n \xC2\xB0" "C"; w.text2 = "-\nE53935 28 0\n-"; w.autoSize = true; break;
    case WType::Spinbox: w.minv = 0; w.maxv = 9999; break;
    case WType::Table: w.text2 = "Name|Value\nTemp|24.5\nHumidity|40%"; break;
    case WType::Tile: w.text = "Tile"; break;
    case WType::Win: w.text = "Window"; w.checked = true; break;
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
    } else if (isPager(t)) {   // 탭 뷰는 탭 셋, 타일 뷰는 타일 셋, 메뉴는 페이지 둘로 시작한다
        static const char* menuPages[] = {"Display", "Sound"};
        const int n = t == WType::Menu ? 2 : 3;
        for (int k = 1; k <= n; k++) {
            const int pg = addWidget(d, s, pageType(t), nw.id, 0, 0, 0, 0);
            findWidget(s, pg)->text = t == WType::Menu ? std::string(menuPages[k - 1]) : std::string(t == WType::Tabview ? "Tab " : "Tile ") + std::to_string(k);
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
        for (auto& e : w.events) {
            if (remap.count(e.target)) e.target = remap[e.target];
            if (remap.count(e.target2)) e.target2 = remap[e.target2];
        }   // 함께 복제된 위젯을 가리키게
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
    return !w.events.empty() && (w.type == WType::Label || w.type == WType::Image || w.type == WType::Bar || w.type == WType::Spinner ||
                                 w.type == WType::AnimImg || w.type == WType::Canvas || w.type == WType::Line || w.type == WType::Span);
}

int screenByName(const Document& d, const std::string& name) {
    for (size_t i = 0; i < d.screens.size(); i++) if (d.screens[i].name == name) return (int)i;
    return -1;
}

// ───────────────────────── 새 위젯의 글자 풀기 ─────────────────────────
std::vector<std::string> splitLines(const std::string& t) {
    std::vector<std::string> o;
    size_t a = 0;
    while (a <= t.size()) {
        size_t e = t.find('\n', a);
        if (e == std::string::npos) e = t.size();
        std::string l = t.substr(a, e - a);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        o.push_back(l);
        a = e + 1;
    }
    if (!o.empty() && o.back().empty()) o.pop_back();
    return o;
}

static std::string trimmed(const std::string& s) {
    size_t a = 0, e = s.size();
    while (a < e && (s[a] == ' ' || s[a] == '\t')) a++;
    while (e > a && (s[e - 1] == ' ' || s[e - 1] == '\t')) e--;
    return s.substr(a, e - a);
}

std::vector<std::vector<std::string>> splitCells(const std::string& t) {
    std::vector<std::vector<std::string>> rows;
    for (const std::string& l : splitLines(t)) {
        std::vector<std::string> r;
        size_t a = 0;
        while (true) {
            const size_t e = l.find('|', a);
            r.push_back(trimmed(l.substr(a, e == std::string::npos ? std::string::npos : e - a)));
            if (e == std::string::npos) break;
            a = e + 1;
        }
        rows.push_back(r);
    }
    return rows;
}

std::vector<LinePt> linePoints(const std::string& t) {
    const std::vector<int> n = chartPoints(t);
    std::vector<LinePt> o;
    for (size_t i = 0; i + 1 < n.size() && o.size() < 100; i += 2) o.push_back({n[i], n[i + 1]});
    return o;
}

std::vector<SpanPart> spanParts(const Widget& w) {
    const std::vector<std::string> texts = splitLines(w.text), looks = splitLines(w.text2);
    std::vector<SpanPart> o;
    for (size_t i = 0; i < texts.size(); i++) {
        SpanPart p;
        p.text = texts[i];
        if (i < looks.size()) {
            char c[16] = "";
            int size = 0, decor = 0;
            const int n = sscanf(looks[i].c_str(), "%15s %d %d", c, &size, &decor);
            if (n >= 1 && c[0] != '-') p.color = (int)(strtoul(c, nullptr, 16) & 0xFFFFFF);
            if (n >= 2) p.size = std::clamp(size, 0, 48);
            if (n >= 3) p.decor = std::clamp(decor, 0, 3);
        }
        o.push_back(p);
    }
    return o;
}

void setSpanParts(Widget& w, const std::vector<SpanPart>& parts) {
    std::string t, l;
    char b[48];
    for (size_t i = 0; i < parts.size(); i++) {
        const SpanPart& p = parts[i];
        if (i) { t += '\n'; l += '\n'; }
        t += p.text;
        if (p.color < 0) snprintf(b, sizeof b, "- %d %d", p.size, p.decor);
        else snprintf(b, sizeof b, "%06X %d %d", p.color & 0xFFFFFF, p.size, p.decor);
        l += b;
    }
    w.text = t;
    w.text2 = l;
}

bool parseDate(const std::string& t, Ymd& out) {
    int y = 0, m = 0, d = 0;
    if (sscanf(t.c_str(), "%d-%d-%d", &y, &m, &d) != 3 && sscanf(t.c_str(), "%d.%d.%d", &y, &m, &d) != 3) return false;
    if (y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31) return false;
    out = {y, m, d};
    return true;
}

std::vector<Ymd> parseDates(const std::string& t) {
    std::vector<Ymd> o;
    std::string cur;
    auto flush = [&]() {
        Ymd v;
        if (!cur.empty() && parseDate(cur, v) && o.size() < 31) o.push_back(v);
        cur.clear();
    };
    for (char ch : t) {
        if (ch == ' ' || ch == ',' || ch == '\n' || ch == '\r' || ch == '\t') flush();
        else cur += ch;
    }
    flush();
    return o;
}

BmCell bmCell(const std::string& raw) {
    BmCell c;
    std::string t = trimmed(raw);
    while (!t.empty() && (t[0] == '~' || t[0] == '^' || t[0] == '!')) {
        if (t[0] == '~') c.disabled = true;
        if (t[0] == '^') c.checkable = true;
        if (t[0] == '!') c.checkable = c.checked = true;
        t.erase(0, 1);
    }
    const size_t star = t.rfind('*');
    if (star != std::string::npos && star + 1 < t.size() && t.find_first_not_of("0123456789", star + 1) == std::string::npos) {
        c.width = std::clamp(atoi(t.c_str() + star + 1), 1, 15);
        t.erase(star);
    }
    c.text = trimmed(t);
    c.hidden = c.text.empty();
    return c;
}

std::vector<ScaleSection> scaleSections(const std::string& t) {
    std::vector<ScaleSection> o;
    for (const std::string& l : splitLines(t)) {
        ScaleSection s;
        char c[16] = "";
        if (sscanf(l.c_str(), "%d %d %15s", &s.minv, &s.maxv, c) < 2) continue;
        s.color = c[0] ? (int)(strtoul(c[0] == '#' ? c + 1 : c, nullptr, 16) & 0xFFFFFF) : 0xE53935;
        if (s.minv > s.maxv) std::swap(s.minv, s.maxv);
        if (o.size() < 8) o.push_back(s);
    }
    return o;
}

std::vector<int> hexColors(const std::string& t) {
    std::vector<int> o;
    const char* p = t.c_str();
    while (*p) {
        while (*p && !isxdigit((unsigned char)*p)) p++;
        if (!*p) break;
        char* e = nullptr;
        o.push_back((int)(strtoul(p, &e, 16) & 0xFFFFFF));
        p = e;
    }
    return o;
}

const int* chartPalette() {
    static const int c[8] = {0x2196F3, 0xE53935, 0x43A047, 0xFB8C00, 0x8E24AA, 0x00ACC1, 0x6D4C41, 0x546E7A};
    return c;
}

std::vector<std::vector<int>> chartSeries(const Widget& w) {
    std::vector<std::vector<int>> o;
    for (const std::string& l : splitLines(w.text2)) {
        std::vector<int> v = chartPoints(l);
        if (!v.empty() && o.size() < 8) o.push_back(v);
    }
    return o;
}

int chartColor(const Widget& w, int i) {
    if (i <= 0) return w.color;
    const std::vector<int> c = hexColors(w.text3);
    return i - 1 < (int)c.size() ? c[i - 1] : chartPalette()[i % 8];
}

std::vector<int> tableWidths(const Widget& w, int cols) {
    cols = std::max(1, cols);
    const std::vector<int> given = chartPoints(w.text3);
    std::vector<int> o(cols, 0);
    int used = 0, rest = 0;
    for (int c = 0; c < cols; c++) {
        if (c < (int)given.size() && given[c] > 0) { o[c] = given[c]; used += given[c]; }
        else rest++;
    }
    for (int c = 0; c < cols; c++)
        if (!o[c]) o[c] = std::max(20, (w.w - used) / std::max(1, rest));
    return o;
}

TilePos tilePos(const Screen& s, const Widget& tv, int tileId) {
    enum { L = 0x01, R = 0x02, T = 0x04, B = 0x08 };   // LV_DIR_LEFT·RIGHT·TOP·BOTTOM
    const int n = (int)pagesOf(s, tv.id).size(), k = std::max(0, pageIndex(s, tileId));
    TilePos p;
    const int cols = tv.x2.tileCols > 0 ? tv.x2.tileCols : tv.checked ? 1 : std::max(1, n);   // 0: 한 줄(세로로면 한 열)
    p.col = k % cols;
    p.row = k / cols;
    auto has = [&](int c, int r) { return c >= 0 && r >= 0 && c < cols && r * cols + c < n; };
    if (has(p.col - 1, p.row)) p.dir |= L;
    if (has(p.col + 1, p.row)) p.dir |= R;
    if (has(p.col, p.row - 1)) p.dir |= T;
    if (has(p.col, p.row + 1)) p.dir |= B;
    return p;
}

const char* const* koDayNames() {
    static const char* const n[7] = {"일", "월", "화", "수", "목", "금", "토"};
    return n;
}

std::vector<std::string> imageNames(const Widget& w) {
    switch (w.type) {
    case WType::Image: return {w.text};
    case WType::ImageButton: {   // 평소, 눌림, 그리고 text3 줄마다 켜짐·켜짐 눌림·비활성
        std::vector<std::string> o;
        auto add = [&](const std::string& n) { if (!n.empty() && std::find(o.begin(), o.end(), n) == o.end()) o.push_back(n); };
        add(w.text);
        add(w.text2);
        for (const std::string& l : splitLines(w.text3)) add(trimmed(l));
        return o;
    }
    case WType::AnimImg: {
        std::vector<std::string> o;
        for (const std::string& l : splitLines(w.text2)) {
            const std::string n = trimmed(l);
            if (!n.empty()) o.push_back(n);
        }
        return o;
    }
    case WType::Scale: return w.text.empty() ? std::vector<std::string>{} : std::vector<std::string>{w.text};   // 이미지 바늘
    default: return {};
    }
}

void needleSize(const Widget& w, int& L, int& T, int& p0) {
    const double pv = std::clamp(w.x2.pivotX, 0, 90) / 100.0;
    L = std::max(8, (int)std::lround(std::min(w.w, w.h) * 0.5 * 0.9 / (1.0 - pv)));
    T = std::clamp(w.x2.tabSize, 2, 200);
    p0 = (int)std::lround(L * pv);
}

Widget imageProxy(const Widget& w, const std::string& name) {
    Widget p = w;
    p.type = WType::Image;
    p.text = name;
    p.text2.clear();
    if (w.type != WType::Image) {   // 플래시에, 위젯 크기대로, 손보지 않고
        p.value = 0;
        p.autoSize = false;
        p.x2.img = ImageFx();
    }
    if (w.type == WType::Scale) {   // 바늘: 길이 × 두께로 늘려서
        int p0;
        needleSize(w, p.w, p.h, p0);
        p.minv = 2;   // image::FIT_STRETCH
    }
    return p;
}

Widget bgImageProxy(const std::string& name) {
    Widget p;
    p.type = WType::Image;
    p.text = name;
    p.autoSize = true;   // 원래 크기
    return p;
}

std::vector<std::string> styleImages(const StyleSet& s) {
    std::vector<std::string> o;
    for (const auto& i : s.items)
        if (stylePropInfo(StyleSet::propOf(i.key)).kind == SK_IMAGE && !i.s.empty() && std::find(o.begin(), o.end(), i.s) == o.end()) o.push_back(i.s);
    return o;
}

bool usesImage(const Widget& w, const std::string& name) {
    for (const std::string& n : imageNames(w)) if (n == name) return true;
    for (const std::string& n : styleImages(w.style)) if (n == name) return true;
    return false;
}

void renameImageRefs(Widget& w, const std::string& from, const std::string& to) {
    for (auto& i : w.style.items)
        if (stylePropInfo(StyleSet::propOf(i.key)).kind == SK_IMAGE && i.s == from) i.s = to;
    if ((w.type == WType::Image || w.type == WType::ImageButton) && w.text == from) w.text = to;
    if (w.type == WType::ImageButton && w.text2 == from) w.text2 = to;
    if (w.type == WType::AnimImg || w.type == WType::ImageButton) {
        std::string& t = w.type == WType::AnimImg ? w.text2 : w.text3;
        const std::vector<std::string> ls = splitLines(t);
        std::string o;
        for (size_t i = 0; i < ls.size(); i++) o += (i ? "\n" : "") + (trimmed(ls[i]) == from ? to : ls[i]);
        t = o;
    }
}

std::string lineAt(const std::string& t, int k) {
    const std::vector<std::string> ls = splitLines(t);
    return k >= 0 && k < (int)ls.size() ? trimmed(ls[k]) : std::string();
}

void setLineAt(std::string& t, int k, const std::string& v) {
    std::vector<std::string> ls = splitLines(t);
    if ((int)ls.size() <= k) ls.resize(k + 1);
    ls[k] = v;
    while (!ls.empty() && ls.back().empty()) ls.pop_back();
    std::string o;
    for (size_t i = 0; i < ls.size(); i++) o += (i ? "\n" : "") + ls[i];
    t = o;
}
