// 창: 검사, 히스토리, 템플릿, 글꼴 고르기, 정보, 번역 표, 저장 확인, 알림
#include "ui.h"
#include "docio.h"
#include "fontface.h"
#include "fontgen.h"
#include "lvhost.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

// 번역 표: 모든 시트의 글자를 언어별로 한눈에
static void drawTranslations(ImGuiViewport* vp) {
    if (g.openTr) { g.openTr = false; if (g.doc.langs.size() > 1) ImGui::OpenPopup("##tr"); }
    const ImVec2 es(std::min(px(980), vp->Size.x - px(80)), std::min(px(680), vp->Size.y - px(60)));
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(24), px(18)));
    if (ImGui::BeginPopupModal("##tr", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        Document& d = g.doc;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        pushFont(F.ui, 15);
        sectionHeader("", "번역 표", "빈 칸은 첫 번째 언어의 텍스트를 사용합니다", false);
        const float W = ImGui::GetContentRegionAvail().x;
        const float nameW = px(190);
        const int L = (int)d.langs.size();
        const float colW = floorf((W - nameW - px(8) * L) / L);
        {
            const ImVec2 hp = ImGui::GetCursorScreenPos();
            textAt(dl, F.ui, 13, hp, col::ink3, "시트 · 위젯");
            for (int i = 0; i < L; i++) textAt(dl, F.mono, 13, hp + ImVec2(nameW + (colW + px(8)) * i, 0), i == g.lang ? col::red : col::ink2, d.langs[i].c_str());
            ImGui::Dummy(ImVec2(W, px(20)));
        }
        ImGui::BeginChild("##trrows", ImVec2(0, ImGui::GetContentRegionAvail().y - px(48)), 0, 0);
        dl = ImGui::GetWindowDrawList();   // 스크롤 영역 안에서 잘리게
        char b[128];
        for (int si = 0; si < (int)d.screens.size(); si++)
            for (auto& w : d.screens[si].widgets) {
                std::string* src = trSource(w);
                if (!src) continue;
                ImGui::PushID(si * 100000 + w.id);
                const bool multi = w.type == WType::Dropdown || w.type == WType::Roller || src->find('\n') != std::string::npos;
                const float h = multi ? px(58) : px(28);
                const ImVec2 rp = ImGui::GetCursorScreenPos();
                snprintf(b, sizeof b, "%02d %s", si + 1, d.screens[si].name.c_str());
                textAt(dl, F.mono, 11, rp + ImVec2(0, px(1)), col::ink3, b);
                textAt(dl, F.ui, 14, rp + ImVec2(0, px(13)), col::ink, ellipsize(F.ui, 14, w.name, nameW - px(8)).c_str());
                if ((int)w.tr.size() < L - 1) w.tr.resize(L - 1);
                for (int i = 0; i < L; i++) {
                    ImGui::SetCursorScreenPos(rp + ImVec2(nameW + (colW + px(8)) * i, 0));
                    ImGui::PushID(i);
                    std::string* t = i == 0 ? src : &w.tr[i - 1];
                    const std::string note = w.name + " " + d.langs[i] + " 텍스트";
                    if (multi) handleField(fieldMultiline("##t", t, colW, h - px(4)), note);
                    else handleField(fieldText("##t", t, colW, i == 0 ? nullptr : src->c_str()), note);
                    ImGui::PopID();
                }
                ImGui::SetCursorScreenPos(rp + ImVec2(0, h + px(4)));
                hline(dl, rp.x, rp.x + W, rp.y + h + px(1), col::hair);
                ImGui::Dummy(ImVec2(W, px(2)));
                ImGui::PopID();
            }
        ImGui::EndChild();
        dl = ImGui::GetWindowDrawList();
        gap(8);
        if (lineButton("닫기", ImVec2(px(120), px(34)), 0, "Esc") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            flushLive();
            g.needsBuild = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

// 프로그램 정보와 함께 쓴 것들의 라이선스
static void drawAbout(ImGuiViewport* vp) {
    if (g.openAbout) { g.openAbout = false; ImGui::OpenPopup("##about"); }
    const ImVec2 es(std::min(px(620), vp->Size.x - px(80)), std::min(px(600), vp->Size.y - px(60)));
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    if (ImGui::BeginPopupModal("##about", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->AddRectFilled(wp, wp + ws, col::sheet);
        dl->AddRect(ImFloor(wp + ImVec2(px(10), px(10))), ImFloor(wp + ws - ImVec2(px(10), px(10))), col::ink);
        const float L = wp.x + px(32), R = wp.x + ws.x - px(32);
        float y = wp.y + px(28);
        textAt(dl, F.med, 26, ImVec2(L, y), col::ink, "HIGENIS", 8.f);
        textAt(dl, F.mono, 13, ImVec2(L + textW(F.med, 26, "HIGENIS", 8.f) + px(12), y + px(14)), col::ink2, "studio for LVGL");
        y += px(46);
        textAt(dl, F.ui, 15, ImVec2(L, y), col::ink, "LVGL 화면을 그리고, 눌러 보고, C 코드와 아두이노 스케치로 내보내는 편집기");
        y += px(26);
        textAt(dl, F.mono, 12, ImVec2(L, y), col::ink2, "버전 1.1.0  ·  © 2026 Higenis");
        y += px(30);
        hline(dl, L, R, y, col::ink);
        y += px(14);
        textAt(dl, F.med, 15, ImVec2(L, y), col::ink, "오픈소스 구성 요소");
        y += px(28);
        static const char* rows[][2] = {
            {"LVGL 9.6", "MIT · 미리보기와 시뮬레이터의 화면"},
            {"Dear ImGui 1.93", "MIT · 편집기 화면"},
            {"stb_truetype · stb_image_write", "MIT 또는 퍼블릭 도메인"},
            {"QR Code generator (Nayuki, LVGL 안)", "MIT · QR 코드 위젯"},
            {"IBM Plex Sans KR", "SIL OFL 1.1"},
            {"Barlow Condensed · Chivo Mono · Montserrat", "SIL OFL 1.1"},
            {"Font Awesome 5 Free (기호)", "글꼴 SIL OFL 1.1 · 아이콘 CC BY 4.0"},
        };
        for (auto& r : rows) {
            textAt(dl, F.ui, 15, ImVec2(L, y), col::ink, r[0]);
            textAt(dl, F.ui, 14, ImVec2(R - textW(F.ui, 14, r[1]), y + px(1)), col::ink2, r[1]);
            y += px(22);
            hline(dl, L, R, y + px(2), col::hair);
            y += px(8);
        }
        y += px(6);
        ImGui::SetCursorScreenPos(ImVec2(L, y));
        ImGui::PushTextWrapPos(R - wp.x);   // 창 기준 좌표
        pushFont(F.ui, 14);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col::ink2));
        ImGui::TextWrapped("LVGL은 해당 권리자의 상표이며, 이 제품은 LVGL 프로젝트와 관계가 없습니다. "
                           "템플릿은 공개 프로젝트의 화면 배치만 참고했습니다(각 템플릿에 출처). "
                           "라이선스 전문은 assets\\THIRD_PARTY_NOTICES.txt와 assets\\fonts에 있습니다.");
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::PopTextWrapPos();
        const float by = wp.y + ws.y - px(64);
        ImGui::SetCursorScreenPos(ImVec2(R - px(120), by));
        if (lineButton("닫기", ImVec2(px(120), px(34)), 1) || ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter)) ImGui::CloseCurrentPopup();
        ImGui::SetCursorScreenPos(ImVec2(R - px(120) - px(10) - px(170), by));
        if (lineButton("라이선스 전문 보기", ImVec2(px(170), px(34)))) platformOpenNotices();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

// 단축키: 도움말 메뉴에서 연다
static void drawKeys(ImGuiViewport* vp) {
    if (g.openKeys) { g.openKeys = false; ImGui::OpenPopup("##keys"); }
    static const char* keys[][2] = {
        {"Space + 드래그", "화면 이동"}, {"휠", "확대/축소"}, {"0", "화면에 맞추기"}, {"G", "격자 스냅"}, {"P", "픽셀 미리보기"},
        {"T", "어니언 스킨"}, {"N", "위젯 번호 표시"}, {"눈금자 드래그", "안내선"}, {"F5", "시뮬레이터"}, {"F6", "로직 플로우"}, {"Ctrl + E", "내보내기"},
        {"Shift + 클릭", "다중 선택"}, {"빈 곳 드래그", "영역 선택"}, {"Ctrl + A", "모두 선택"}, {"Tab", "다음 위젯"}, {"Ctrl + C · V", "복사 · 붙여넣기"},
        {"Shift + 드래그", "축 고정"}, {"Ctrl + 드래그", "스냅 끄기"}, {"Alt", "선택한 위젯 기준 거리 측정"}, {"L", "잠금"}, {"Ctrl+Shift+N", "템플릿에서 시작"},
        {"Ctrl + \\", "패널 숨기기"}};
    const int n = (int)(sizeof keys / sizeof keys[0]), half = (n + 1) / 2;
    const ImVec2 es(std::min(px(680), vp->Size.x - px(80)), px(96) + half * px(30) + px(84));
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    if (ImGui::BeginPopupModal("##keys", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->AddRectFilled(wp, wp + ws, col::sheet);
        dl->AddRect(ImFloor(wp + ImVec2(px(10), px(10))), ImFloor(wp + ws - ImVec2(px(10), px(10))), col::ink);
        const float L = wp.x + px(32), R = wp.x + ws.x - px(32);
        float y = wp.y + px(28);
        textAt(dl, F.head, 26, ImVec2(L, y), col::ink, "단축키", 8.f);
        y += px(46);
        hline(dl, L, R, y, col::ink);
        y += px(14);
        const float colW = (R - L - px(32)) * 0.5f;
        for (int i = 0; i < n; i++) {
            const float x = L + (i / half) * (colW + px(32)), ry = y + (i % half) * px(30);
            textAt(dl, F.mono, 12, ImVec2(x, ry + px(4)), col::ink, keys[i][0]);
            textAt(dl, F.ui, 15, ImVec2(x + px(128), ry + px(1)), col::ink2, keys[i][1]);
            hline(dl, x, x + colW, ry + px(25), col::hair);
        }
        ImGui::SetCursorScreenPos(ImVec2(R - px(120), wp.y + ws.y - px(64)));
        if (lineButton("닫기", ImVec2(px(120), px(34)), 1) || ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

// PC 글꼴 고르기
static void drawFontPicker(ImGuiViewport* vp) {
    static std::string query, text;
    static bool onlyKo = true;
    static int sel = -1;
    const int SW = (int)px(330), SH = (int)px(34), ROWS = 40;
    struct Entry { int font = -1; bool tried = false, ok = false, ko = false; std::string koName; int slot = -1; };
    static std::vector<Entry> info;
    static std::vector<uint32_t> atlas;
    static std::vector<int> slotOwner;
    static std::string sampled;
    static int atlasW = 0;
    if (g.openFonts) {
        g.openFonts = false;
        sel = -1;
        const Widget* w = findWidget(curScreen(), g.fontFor);
        text = w && !w->text.empty() && !symbolOf(fontgen::decode(w->text).empty() ? 0 : fontgen::decode(w->text)[0]) ? w->text.substr(0, w->text.find('\n')) : "다람쥐 헌 쳇바퀴 Abc 123";
        ImGui::OpenPopup("##fonts");
    }
    g.fontsPending = false;
    const ImVec2 es(std::min(px(860), vp->Size.x - px(80)), std::min(px(700), vp->Size.y - px(60)));
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    if (ImGui::BeginPopupModal("##fonts", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) {
        const auto& fonts = fontface::installed();
        if (info.size() != fonts.size()) info.assign(fonts.size(), {});
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->AddRectFilled(wp, wp + ws, col::sheet);
        dl->AddRect(ImFloor(wp + ImVec2(px(10), px(10))), ImFloor(wp + ws - ImVec2(px(10), px(10))), col::ink);
        const float L = wp.x + px(32), R = wp.x + ws.x - px(32), T = wp.y + px(26);
        textAt(dl, F.head, 26, ImVec2(L, T - px(8)), col::ink, "글꼴", 7.f);
        char b[200];
        // 견본 글자가 바뀌면 다시 그린다
        ImGui::SetCursorScreenPos(ImVec2(L + px(110), T - px(2)));
        pushFont(F.ui, 15);
        fieldText("##q", &query, px(170), "이름 검색");
        ImGui::SetCursorScreenPos(ImVec2(L + px(300), T - px(2)));
        fieldText("##t", &text, px(240), "미리보기 텍스트");
        ImGui::PopFont();
        ImGui::SetCursorScreenPos(ImVec2(L + px(560), T));
        toggleField("##ko", &onlyKo);
        textAt(dl, F.ui, 15, ImVec2(L + px(598), T + px(4)), col::ink2, "한글 지원 글꼴만");
        {
            ImVec2 cp(wp.x + ws.x - px(52), wp.y + px(22));
            ImGui::SetCursorScreenPos(cp);
            if (ImGui::InvisibleButton("##close", ImVec2(px(26), px(26))) || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive())) ImGui::CloseCurrentPopup();
            const bool hv = ImGui::IsItemHovered();
            const ImVec2 c = cp + ImVec2(px(13), px(13));
            const float k = px(6);
            dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), hv ? col::red : col::ink, 1.4f);
            dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), hv ? col::red : col::ink, 1.4f);
        }
        hline(dl, L, R, T + px(40), col::ink);
        if (sampled != text || atlasW != SW) {
            sampled = text;
            atlasW = SW;
            atlas.assign((size_t)SW * SH * ROWS, 0);
            slotOwner.assign(ROWS, -1);
            for (Entry& e : info) { e.slot = -1; if (e.ok) e.tried = false; }
        }
        // 목록
        std::string ql = query;
        for (char& c : ql) c = (char)tolower((unsigned char)c);
        std::vector<int> shown;
        for (int i = 0; i < (int)fonts.size(); i++) {
            const Entry& e = info[i];
            if (e.tried && !e.ok) continue;
            if (onlyKo && e.tried && !e.ko) continue;
            if (!ql.empty()) {
                std::string n = fonts[i].name + " " + e.koName;
                for (char& c : n) c = (char)tolower((unsigned char)c);
                if (n.find(ql) == std::string::npos) continue;
            }
            shown.push_back(i);
        }
        ImGui::SetCursorScreenPos(ImVec2(L, T + px(46)));
        ImGui::BeginChild("##list", ImVec2(R - L, wp.y + ws.y - px(86) - (T + px(46))), 0, 0);
        ImDrawList* ll = ImGui::GetWindowDrawList();
        const float rowH = px(42), LW = ImGui::GetContentRegionAvail().x - px(8);
        bool dirty = false, start = false;
        int budget = 2;   // 한 프레임에 두 개까지만 읽는다(멈칫하지 않게)
        ImGuiListClipper clip;
        clip.Begin((int)shown.size(), rowH);
        while (clip.Step())
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
                const int i = shown[r];
                Entry& e = info[i];
                const ImVec2 rp = ImGui::GetCursorScreenPos();
                ImGui::PushID(i);
                if (ImGui::InvisibleButton("##row", ImVec2(LW, rowH))) sel = i;
                const bool hv = ImGui::IsItemHovered();
                if (hv && ImGui::IsMouseDoubleClicked(0)) { sel = i; start = true; }
                ImGui::PopID();
                if (hv) { ll->AddRectFilled(rp, rp + ImVec2(LW, rowH - 1), col::hover); ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
                if ((!e.tried || (e.ok && e.slot < 0)) && budget > 0) {
                    budget--;
                    std::vector<uint8_t> bm;
                    bool ko = false;
                    e.tried = true;
                    e.ok = fontface::sample(fonts[i], sampled, SW, SH, px(21), bm, ko, e.koName);
                    e.ko = ko;
                    if (e.ok) {
                        // 화면에서 가장 먼 자리를 비운다
                        int slot = -1;
                        for (int k = 0; k < ROWS && slot < 0; k++) if (slotOwner[k] < 0) slot = k;
                        if (slot < 0) {
                            for (int k = 0; k < ROWS && slot < 0; k++) {
                                bool vis = false;
                                for (int q = clip.DisplayStart; q < clip.DisplayEnd; q++) if (shown[q] == slotOwner[k]) vis = true;
                                if (!vis) slot = k;
                            }
                            if (slot >= 0) info[slotOwner[slot]].slot = -1;
                        }
                        if (slot >= 0) {
                            slotOwner[slot] = i;
                            e.slot = slot;
                            for (int y = 0; y < SH; y++)
                                for (int x = 0; x < SW; x++) atlas[((size_t)slot * SH + y) * SW + x] = (uint32_t)bm[(size_t)y * SW + x] << 24 | 0x002A2926u;
                            dirty = true;
                        }
                    }
                }
                if (!e.tried || (e.ok && e.slot < 0)) g.fontsPending = true;
                const bool on = sel == i;
                const std::string& nm = e.koName.empty() ? fonts[i].name : e.koName;
                textAt(ll, on ? F.med : F.ui, 15, rp + ImVec2(px(6), px(10)), on ? col::red : col::ink, ellipsize(F.ui, 15, nm, LW - SW - px(40)).c_str());
                if (e.slot >= 0)
                    if (void* tex = platformCanvasTexture(4)) {
                        const ImVec2 o = ImFloor(rp + ImVec2(LW - SW - px(6), (rowH - SH) * 0.5f));
                        ll->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), o, o + ImVec2((float)SW, (float)SH), ImVec2(0, (float)e.slot / ROWS), ImVec2(1, (float)(e.slot + 1) / ROWS));
                    }
                hline(ll, rp.x, rp.x + LW, rp.y + rowH - 1, on ? col::red : col::hair);
            }
        ImGui::EndChild();
        if (dirty) platformUploadCanvas(atlas.data(), SW, SH * ROWS, 1, 4);
        // 아래
        const float by = wp.y + ws.y - px(66);
        hline(dl, L, R, by - px(10), col::ink);
        snprintf(b, sizeof b, "%d개  ·  도면에는 사용한 글자의 윤곽만 저장됩니다. 배포할 때는 글꼴의 사용 조건을 확인하세요.", (int)shown.size());
        textAt(dl, F.ui, 14, ImVec2(L, by + px(8)), col::ink2, ellipsize(F.ui, 14, b, R - L - px(170)).c_str());
        ImGui::SetCursorScreenPos(ImVec2(R - px(150), by));
        if (lineButton("이 글꼴 사용", ImVec2(px(150), px(34)), sel >= 0 ? 1 : 2)) start = true;
        if (ImGui::IsKeyPressed(ImGuiKey_Enter) && sel >= 0) start = true;
        if (start && sel >= 0 && sel < (int)fonts.size()) {
            if (Widget* w = findWidget(curScreen(), g.fontFor)) {
                const std::string nm = info[sel].koName.empty() ? fonts[sel].name : info[sel].koName;
                const int id = fontface::add(g.doc, wideToUtf8(fonts[sel].path), fonts[sel].index, nm);
                if (id) {
                    w->style.set(ImClamp(g.fontState, 0, ST_COUNT - 1), SP_FACE, id);
                    commit(w->name + " 글꼴 " + nm);
                } else showToast("글꼴을 열 수 없습니다 · " + nm);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

// 표준도 고르기: 견본은 LVGL로 바로 그려 한 장의 텍스처에 모은다
struct StdThumb { int w = 0, h = 0; ImVec2 uv0, uv1; };

static std::vector<StdThumb> g_stdThumbs;

static void buildStandardThumbs(int tw, int th) {
    const auto& st = standards();
    const int cols = 3, rows = std::max(1, ((int)st.size() + cols - 1) / cols), W = cols * tw, H = rows * th;
    std::vector<uint32_t> atlas((size_t)W * H, 0), one;
    g_stdThumbs.assign(st.size(), {});
    for (int i = 0; i < (int)st.size(); i++) {
        StdThumb& t = g_stdThumbs[i];
        lvhost::thumbnail(st[i].doc, tw, th, one, t.w, t.h);
        const int ox = (i % cols) * tw, oy = (i / cols) * th;
        for (int y = 0; y < t.h; y++) memcpy(&atlas[(size_t)(oy + y) * W + ox], &one[(size_t)y * t.w], (size_t)t.w * 4);
        t.uv0 = ImVec2((float)ox / W, (float)oy / H);
        t.uv1 = ImVec2((float)(ox + t.w) / W, (float)(oy + t.h) / H);
    }
    platformUploadCanvas(atlas.data(), W, H, 1, 2);
    g.traceKey.clear();
    rebuildNow();   // 화면 객체를 지금 도면으로 되돌린다
}

static void drawStandards(ImGuiViewport* vp) {
    static double hoverT = 0;
    static int hoverIdx = -1;
    static int builtW = 0;
    const ImVec2 es(std::min(px(1060), vp->Size.x - px(60)), std::min(px(800), vp->Size.y - px(40)));
    const float padX = px(32), gapc = px(16);
    const float matH = px(152), ch = matH + px(40), footH = px(88);
    const bool scroll = ((standardCount() + 2) / 3) * (ch + px(12)) > es.y - footH - px(78);   // 다 보이면 오른쪽 끝까지 쓴다
    const float cw = floorf((es.x - padX * 2 - gapc * 2 - (scroll ? px(12) : 0)) / 3);
    const int tw = (int)(cw - px(56)), th = (int)(matH - px(40));
    if (g.openStd) {
        g.openStd = false;
        if (standardCount() == 0) showToast("템플릿 폴더가 비어 있습니다");
        else {
            if (builtW != tw) { buildStandardThumbs(tw, th); builtW = tw; }
            g.stdSel = ImClamp(g.stdSel, 0, standardCount() - 1);
            ImGui::OpenPopup("##std");
        }
    }
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    if (ImGui::BeginPopupModal("##std", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        const auto& st = standards();
        const int n = (int)st.size();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->AddRectFilled(wp, wp + ws, col::sheet);
        dl->AddRect(ImFloor(wp + ImVec2(px(10), px(10))), ImFloor(wp + ws - ImVec2(px(10), px(10))), col::ink);
        char b[160];
        const float L = wp.x + padX, T = wp.y + px(26), R = wp.x + ws.x - padX;
        textAt(dl, F.head, 26, ImVec2(L, T - px(8)), col::ink, "템플릿", 7.f);
        snprintf(b, sizeof b, "템플릿 도면으로 시작합니다  ·  %d개", n);
        textAt(dl, F.ui, 15, ImVec2(L + px(124), T + px(5)), col::ink2, b);
        {
            ImVec2 cp(wp.x + ws.x - px(54), wp.y + px(22));
            ImGui::SetCursorScreenPos(cp);
            if (ImGui::InvisibleButton("##close", ImVec2(px(26), px(26))) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
            bool hv = ImGui::IsItemHovered();
            ImVec2 c = cp + ImVec2(px(13), px(13));
            float k = px(6);
            dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), hv ? col::red : col::ink, 1.4f);
            dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), hv ? col::red : col::ink, 1.4f);
        }
        hline(dl, L, R, T + px(40), col::ink);
        // 방향키로 고르기
        int sel = g.stdSel;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) sel = std::min(n - 1, sel + 1);
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) sel = std::max(0, sel - 1);
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) sel = std::min(n - 1, sel + 3);
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) sel = std::max(0, sel - 3);
        const bool moved = sel != g.stdSel;
        g.stdSel = sel;
        bool start = ImGui::IsKeyPressed(ImGuiKey_Enter), add = false;

        ImGui::SetCursorScreenPos(ImVec2(L, T + px(52)));
        ImGui::BeginChild("##stdgrid", ImVec2(R - L, wp.y + ws.y - footH - (T + px(52))), 0, 0);
        ImDrawList* gl = ImGui::GetWindowDrawList();
        ImVec2 o = ImGui::GetCursorScreenPos();
        int hov = -1;
        for (int i = 0; i < n; i++) {
            ImVec2 a = ImFloor(o + ImVec2((i % 3) * (cw + gapc), (i / 3) * (ch + px(12))));
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##card", ImVec2(cw, ch))) g.stdSel = i;
            bool hv = ImGui::IsItemHovered();
            if (hv && ImGui::IsMouseDoubleClicked(0)) start = true;
            ImGui::PopID();
            if (moved && i == g.stdSel) ImGui::ScrollToItem();
            if (hv) { hov = i; ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
            const bool on = i == g.stdSel;
            const Document& d = st[i].doc;
            gl->AddRectFilled(a, a + ImVec2(cw, matH), col::paper);
            gl->AddRect(a, a + ImVec2(cw, matH), on ? col::red : hv ? col::ink2 : col::hair2);
            const StdThumb& t = g_stdThumbs[i];
            ImVec2 ia = ImFloor(a + ImVec2((cw - t.w) * 0.5f + px(6), (matH - t.h) * 0.5f + px(6))), ib = ia + ImVec2((float)t.w, (float)t.h);
            if (void* tex = platformCanvasTexture(2)) gl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), ia, ib, t.uv0, t.uv1);
            if (d.round) gl->AddCircle((ia + ib) * 0.5f, t.w * 0.5f + 0.5f, on ? col::red : col::ink, 120, 1.f);
            else gl->AddRect(ia - ImVec2(1, 1), ib + ImVec2(1, 1), on ? col::red : col::ink);
            // 올려놓거나 고르면 치수선이 그려진다
            if (hv || on) {
                float tm = hv && hoverIdx == i ? (float)ImClamp((g.now - hoverT) / 0.25, 0.0, 1.0) : 1.f;
                snprintf(b, sizeof b, "%d", d.resW);
                dimH(gl, ia.x, ib.x, ia.y - px(13), ia.y, b, col::red, tm);
                snprintf(b, sizeof b, "%d", d.resH);
                dimV(gl, ia.y, ib.y, ia.x - px(13), ia.x, b, col::red, tm);
            }
            snprintf(b, sizeof b, "%02d", i + 1);
            textAt(gl, F.mono, 12, a + ImVec2(0, matH + px(9)), col::red, b);
            textAt(gl, F.med, 15, a + ImVec2(px(26), matH + px(6)), on ? col::red : col::ink, ellipsize(F.med, 15, d.project, cw - px(120)).c_str());
            int parts = 0;
            for (auto& sc : d.screens) parts += (int)sc.widgets.size();
            snprintf(b, sizeof b, "%s위젯 %d", d.round ? "원형 · " : "", parts);
            textAt(gl, F.ui, 14, a + ImVec2(cw - textW(F.ui, 14, b), matH + px(8)), col::ink2, b);
        }
        if (hov != hoverIdx) { hoverIdx = hov; hoverT = g.now; }
        ImGui::SetCursorScreenPos(o);
        ImGui::Dummy(ImVec2(1, ((n + 2) / 3) * (ch + px(12))));
        ImGui::EndChild();

        // 아래: 설명과 단추
        const Document& d = st[g.stdSel].doc;
        const float by = wp.y + ws.y - footH + px(12);
        hline(dl, L, R, by - px(8), col::ink);
        textAt(dl, F.ui, 15, ImVec2(L, by + px(2)), col::ink, ellipsize(F.ui, 15, d.about, R - L - px(340)).c_str());
        textAt(dl, F.ui, 14, ImVec2(L, by + px(26)), col::ink2, ellipsize(F.ui, 14, d.credit, R - L - px(340)).c_str());
        const bool same = d.resW == g.doc.resW && d.resH == g.doc.resH;
        ImGui::SetCursorScreenPos(ImVec2(R - px(150), by + px(6)));
        if (lineButton("이 도면으로 시작", ImVec2(px(150), px(34)), 1)) start = true;
        ImGui::SetCursorScreenPos(ImVec2(R - px(150) - px(10) - px(150), by + px(6)));
        if (lineButton("새 시트로 추가", ImVec2(px(150), px(34)), same ? 0 : 2)) add = true;
        if (!same) {
            snprintf(b, sizeof b, "지금 도면은 %d × %d라서 더할 수 없습니다", g.doc.resW, g.doc.resH);
            tooltip(b);
        }
        if (add && same) { ImGui::CloseCurrentPopup(); addStandardSheet(g.stdSel); }
        else if (add) { snprintf(b, sizeof b, "해상도가 달라 시트로 더할 수 없습니다 · 지금 %d × %d", g.doc.resW, g.doc.resH); showToast(b); }
        if (start) { ImGui::CloseCurrentPopup(); startStandard(g.stdSel); }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

void drawModals() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    char b[256];

    // 검도
    if (g.openLint) { ImGui::OpenPopup("##lint"); g.openLint = false; }
    g.lintOpen = false;
    g.lintHover = 0;
    ImGui::SetNextWindowPos(g.lintAnchor, ImGuiCond_Appearing, ImVec2(1, 1));
    ImGui::SetNextWindowSize(ImVec2(px(400), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    if (ImGui::BeginPopup("##lint")) {
        g.lintOpen = true;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        int errors = 0, advice = 0;
        for (auto& is : g.issues) (is.error ? errors : advice)++;
        snprintf(b, sizeof b, "오류 %d · 경고 %d", errors, advice);
        {
            char t[160];
            snprintf(t, sizeof t, "%s  ·  %s", curScreen().name.c_str(), b);
            sectionHeader("", "검사", t, false);
        }
        if (g.issues.empty()) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            stamp(dl, p + ImVec2(px(34), px(34)), px(28), "검사", todayStamp().c_str() + 2, -0.18f, 1.f);
            textAt(dl, F.med, 16, p + ImVec2(px(76), px(16)), col::ink, "문제 없음");
            textAt(dl, F.ui, 14, p + ImVec2(px(76), px(38)), col::ink2, "이대로 내보내도 좋습니다.");
            ImGui::Dummy(ImVec2(px(300), px(72)));
        }
        for (int i = 0; i < (int)g.issues.size(); i++) {
            const Issue& is = g.issues[i];
            const Widget* w = findWidget(curScreen(), is.widget);
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            float W = ImGui::GetContentRegionAvail().x;
            float h = px(42);
            if (ImGui::InvisibleButton("##is", ImVec2(W, h))) { selectWidget(is.widget); ImGui::CloseCurrentPopup(); }
            bool hv = ImGui::IsItemHovered();
            if (hv) { dl->AddRectFilled(p, p + ImVec2(W, h), col::hover); g.lintHover = is.widget; ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); }
            ImVec2 c = p + ImVec2(px(7), px(13));
            if (is.error) dl->AddCircleFilled(c, px(3.5f), col::red);
            else dl->AddCircle(c, px(3.5f), col::ink2, 12, 1.2f);
            if (is.widget) snprintf(b, sizeof b, "%02d", widgetNumber(is.widget));
            else snprintf(b, sizeof b, "--");   // 시트의 것(시트 이벤트)
            textAt(dl, F.mono, 12, p + ImVec2(px(18), px(5)), is.error ? col::red : col::ink2, b);
            textAt(dl, F.med, 14, p + ImVec2(px(42), px(3)), col::ink, w ? w->name.c_str() : is.widget ? "?" : curScreen().name.c_str());
            textAt(dl, F.ui, 14, p + ImVec2(px(42), px(21)), col::ink2, ellipsize(F.ui, 14, is.msg, W - px(48)).c_str());
            dl->AddLine(ImVec2(p.x, p.y + h - 0.5f), ImVec2(p.x + W, p.y + h - 0.5f), col::hair);
            ImGui::PopID();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();

    // 개정 이력 전체
    if (g.openRevs) { ImGui::OpenPopup("##revs"); g.openRevs = false; }
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(480), std::min(px(76) + (float)g.hist.revs.size() * px(26), px(520))));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(18), px(16)));
    if (ImGui::BeginPopup("##revs")) {
        snprintf(b, sizeof b, "%d건", (int)g.hist.revs.size());
        sectionHeader("", "히스토리", b, false);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        ImGui::BeginChild("##revlist", ImVec2(0, 0));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int i = (int)g.hist.revs.size() - 1; i >= 0; i--) {
            const Revision& r = g.hist.revs[i];
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            float W = ImGui::GetContentRegionAvail().x;
            if (ImGui::InvisibleButton("##r", ImVec2(W, px(26)))) { gotoRevision(i); ImGui::CloseCurrentPopup(); }
            bool hv = ImGui::IsItemHovered();
            if (hv) dl->AddRectFilled(p, p + ImVec2(W, px(26)), col::hover);
            bool cur = i == g.hist.cur, fut = i > g.hist.cur;
            textAt(dl, F.mono, 12, p + ImVec2(px(4), px(5)), cur ? col::red : fut ? col::ink3 : col::ink2, g.hist.label(i).c_str());
            textAt(dl, F.ui, 15, p + ImVec2(px(48), px(3)), fut ? col::ink3 : col::ink, ellipsize(F.ui, 15, r.note, W - px(140)).c_str());
            textAt(dl, F.mono, 11, p + ImVec2(W - px(80), px(6)), col::ink3, r.time.c_str());
            dl->AddLine(ImVec2(p.x, p.y + px(26) - 0.5f), ImVec2(p.x + W, p.y + px(26) - 0.5f), col::hair);
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();

    drawExportDialog(vp);

    drawStandards(vp);
    drawFontPicker(vp);
    drawAbout(vp);
    drawKeys(vp);
    drawStock(vp);
    drawTranslations(vp);

    // 저장 확인
    if (g.pending && !ImGui::IsPopupOpen("##confirm")) ImGui::OpenPopup("##confirm");
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(440), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(24), px(20)));
    if (ImGui::BeginPopupModal("##confirm", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        textAt(dl, F.med, 19, p, col::ink, "저장하지 않은 변경 사항이 있습니다");
        int unsaved = std::max(1, g.hist.cur);
        snprintf(b, sizeof b, "%s 도면의 REV %s까지가 아직 파일에 저장되지 않았습니다.", g.doc.project.c_str(), g.hist.label(g.hist.cur).c_str());
        textAt(dl, F.ui, 15, p + ImVec2(0, px(32)), col::ink2, b);
        (void)unsaved;
        ImGui::Dummy(ImVec2(px(380), px(66)));
        float W = ImGui::GetContentRegionAvail().x;
        ImVec2 bp = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(bp.x + W - px(110), bp.y));
        if (lineButton("저장", ImVec2(px(110), px(32)), 1)) {
            int a = g.pending;
            if (saveCurrent(false)) { g.pending = 0; ImGui::CloseCurrentPopup(); doAction(a); }
        }
        ImGui::SetCursorScreenPos(ImVec2(bp.x + W - px(230), bp.y));
        if (lineButton("저장 안 함", ImVec2(px(110), px(32)))) {
            int a = g.pending;
            g.pending = 0;
            g.dirty = false;
            ImGui::CloseCurrentPopup();
            doAction(a);
        }
        ImGui::SetCursorScreenPos(ImVec2(bp.x, bp.y));
        if (lineButton("취소", ImVec2(px(80), px(32)), 2) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { g.pending = 0; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();

    // 쪽지(알림)
    if (g.now - g.toastT < 2.6 && !g.toast.empty()) {
        float t = (float)(g.now - g.toastT);
        float a = t < 0.15f ? t / 0.15f : t > 2.2f ? (2.6f - t) / 0.4f : 1.f;
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        float w = textW(F.med, 15, g.toast.c_str()) + px(32);
        // 제도판 가운데 아래. 좁은 창에서 표제란과 겹치면 왼쪽으로 비킨다
        const ImVec2 cv = canvasCenter(), tl = canvasTitleLeft();
        float tx = cv.x - w * 0.5f;
        if (tx + w > tl.x - px(10)) tx = tl.x - px(10) - w;
        ImVec2 p = ImFloor(ImVec2(std::max(tx, vp->Pos.x + px(10)), vp->Pos.y + vp->Size.y - px(28) - px(62) + (1 - a) * px(6)));
        fg->AddRectFilled(p, p + ImVec2(w, px(36)), alpha(col::sheet, a));
        fg->AddRect(p, p + ImVec2(w, px(36)), alpha(col::ink, a), 0, 1.2f);
        fg->AddLine(p + ImVec2(px(3), px(36) + px(2)), p + ImVec2(w + px(2), px(36) + px(2)), alpha(col::hair2, a));
        fg->AddLine(p + ImVec2(w + px(2), px(3)), p + ImVec2(w + px(2), px(36) + px(2)), alpha(col::hair2, a));
        textAt(fg, F.med, 15, p + ImVec2(px(16), px(8)), alpha(col::ink, a), g.toast.c_str());
    }
}
