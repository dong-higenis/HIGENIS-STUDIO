// 내보내기 창: 파일 목록, 코드 보기, 보드 설정
#include "ui.h"
#include "fontgen.h"
#include "platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

static void drawCodeView(const std::string& text, ImVec2 size) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12), px(10)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.985f, 0.98f, 0.965f, 1.f));
    ImGui::BeginChild("##code", size, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    std::vector<std::pair<size_t, size_t>> lines;
    size_t st = 0;
    for (size_t i = 0; i <= text.size(); i++)
        if (i == text.size() || text[i] == '\n') { lines.push_back({st, i}); st = i + 1; }
    // 여러 줄 주석 상태를 미리 계산
    std::vector<char> inC(lines.size(), 0);
    bool c = false;
    for (size_t li = 0; li < lines.size(); li++) {
        inC[li] = c;
        for (size_t i = lines[li].first; i + 1 < lines[li].second; i++) {
            if (!c && text[i] == '/' && text[i + 1] == '*') c = true;
            else if (c && text[i] == '*' && text[i + 1] == '/') c = false;
        }
    }
    const float lh = px(21);
    ImGuiListClipper clip;
    clip.Begin((int)lines.size(), lh);
    while (clip.Step()) {
        for (int li = clip.DisplayStart; li < clip.DisplayEnd; li++) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            char nb[8];
            snprintf(nb, sizeof nb, "%3d", li + 1);
            textAt(dl, F.mono, 12, p + ImVec2(0, px(2)), col::ink3, nb);
            float x = p.x + px(40);
            bool comment = inC[li], str = false;
            size_t i = lines[li].first, e = lines[li].second, seg = i;
            auto flush = [&](size_t to, ImU32 cc) {
                if (to <= seg) return;
                std::string s(text.begin() + seg, text.begin() + to);
                textAt(dl, F.mono, 13, ImVec2(x, p.y + px(1)), cc, s.c_str());
                x += textW(F.mono, 13, s.c_str());
                seg = to;
            };
            for (; i < e; i++) {
                if (!comment && !str && i + 1 < e && text[i] == '/' && text[i + 1] == '*') { flush(i, col::ink); comment = true; }
                else if (comment && i + 1 < e && text[i] == '*' && text[i + 1] == '/') { flush(i + 2, col::ink2); comment = false; i++; }
                else if (!comment && text[i] == '"') {
                    if (!str) { flush(i, col::ink); str = true; }
                    else { flush(i + 1, col::blueInk); str = false; }
                }
            }
            flush(e, comment ? col::ink2 : str ? col::blueInk : col::ink);
            ImGui::Dummy(ImVec2(x - p.x + px(20), lh));
        }
    }
    ImGui::EndChild();
    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddRect(a, b, col::hair2);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

static void regenerateKeepTab() {
    const std::string name = g.genTab < (int)g.gen.size() ? g.gen[g.genTab].name : "";
    regenerateExport();
    for (int i = 0; i < (int)g.gen.size(); i++) if (g.gen[i].name == name) g.genTab = i;
}

// 아두이노 보드 설정. 바뀌면 true
static bool drawBoard() {
    Board& bd = g.doc.board;
    bool changed = false;
    char b[160];
    const float W = ImGui::GetContentRegionAvail().x - px(8);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px(8), px(2)));
    auto done = [&](const char* note) { commit(std::string("보드 ") + note); changed = true; };
    auto combo = [&](const char* label, int* v, int n, const char* (*name)(int)) {
        fieldLabel(label);
        if (comboField((std::string("##") + label).c_str(), name(*v), W - px(96))) {
            for (int i = 0; i < n; i++) if (ImGui::Selectable(name(i), i == *v) && i != *v) { *v = i; done(label); }
            endComboField();
        }
    };
    auto num = [&](const char* label, int* v, int mn, int mx) {
        fieldLabel(label);
        if (scrubInt((std::string("##n") + label).c_str(), "", v, mn, mx, W - px(96)) == 2) done(label);
    };
    // 핀은 한 줄에 둘씩
    auto pins = [&](const char* l1, int* v1, const char* l2, int* v2) {
        const float w = (W - px(16)) * 0.5f;
        ImGui::PushID((const void*)v1);
        if (scrubInt("##a", l1, v1, -1, 99, w) == 2) done(l1);
        if (v2) {
            ImGui::SameLine(0, px(16));
            if (scrubInt("##b", l2, v2, -1, 99, w) == 2) done(l2);
        }
        ImGui::PopID();
    };
    auto flag = [&](const char* label, int* v) {
        fieldLabel(label);
        bool on = *v != 0;
        if (toggleField((std::string("##f") + label).c_str(), &on)) { *v = on ? 1 : 0; done(label); }
    };

    // 고른 보드의 핀·해상도를 한 번에 채운다
    fieldLabel("보드");
    if (comboField("##preset", "Select a Board…", W - px(96))) {
        if (ImGui::Selectable("CYD  ·  ESP32-2432S028 (2.8인치 320×240)")) {
            const int keepBuf = bd.buf, keepDbl = bd.dbl, keepPer = bd.period;
            bd = Board();
            bd.driver = 1; bd.touch = 1;
            bd.buf = keepBuf; bd.dbl = keepDbl; bd.period = keepPer;
            done("CYD");
        }
        if (ImGui::Selectable("JC1060P470  ·  ESP32-P4 (7인치 1024×600)")) {
            boardPresetJC1060(bd);
            done("JC1060P470");
        }
        endComboField();
    }
    auto warn = [&](const char* t) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col::red));
        pushFont(F.ui, 14);
        ImGui::PushTextWrapPos(0);
        ImGui::TextUnformatted(t);
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::PopStyleColor();
    };
    gap(10);
    if (sectionHeader("01", "화면", "핀 -1은 안 씀")) {
        combo("드라이버", &bd.driver, 5, boardDriverKo);
        combo("방향", &bd.rotation, 4, [](int i) { static const char* k[] = {"0  세로", "1  가로", "2  세로 뒤집힘", "3  가로 뒤집힘"}; return k[i & 3]; });
        if (bd.driver == 1 && !(g.doc.resW * g.doc.resH == 320 * 240 && std::max(g.doc.resW, g.doc.resH) == 320)) {
            snprintf(b, sizeof b, "ILI9341은 320 × 240입니다. 지금 도면은 %d × %d라 맞지 않습니다.", g.doc.resW, g.doc.resH);
            warn(b);
        }
        if (bd.driver == 2 && (std::max(g.doc.resW, g.doc.resH) > 320 || std::min(g.doc.resW, g.doc.resH) > 240)) {
            snprintf(b, sizeof b, "ST7789는 240 × 320까지입니다. 지금 도면은 %d × %d입니다.", g.doc.resW, g.doc.resH);
            warn(b);
        }
        if (bd.driver == 4) {
            const bool land = (bd.rotation & 1) != 0;
            const int ew = land ? 1024 : 600, eh = land ? 600 : 1024;
            if (g.doc.resW != ew || g.doc.resH != eh) {
                snprintf(b, sizeof b, "이 화면은 %d × %d입니다(방향 %d). 지금 도면은 %d × %d입니다.", ew, eh, bd.rotation, g.doc.resW, g.doc.resH);
                warn(b);
                snprintf(b, sizeof b, "도면을 %d × %d로 바꾸기", ew, eh);
                if (textLink(b, col::red)) {
                    g.doc.resW = ew;
                    g.doc.resH = eh;
                    g.needFit = true;
                    done(b);
                }
            }
        } else if (g.doc.resW != g.doc.resH && (g.doc.resW > g.doc.resH) != ((bd.rotation & 1) != 0))
            warn(g.doc.resW > g.doc.resH ? "가로 도면입니다. 방향 1이나 3을 선택하세요." : "세로 도면입니다. 방향 0이나 2를 선택하세요.");
        if (bd.driver == 0) noteText("칩과 핀은 TFT_eSPI의 User_Setup.h를 따릅니다.");
        if (bd.driver == 1 || bd.driver == 2) {
            pins("SCK", &bd.sck, "MOSI", &bd.mosi);
            pins("MISO", &bd.miso, "CS", &bd.cs);
            pins("DC", &bd.dc, "RST", &bd.rst);
            pins("백라이트", &bd.bl, "MHz", &bd.mhz);
        }
        if (bd.driver == 4) {
            pins("RST", &bd.rst, "백라이트", &bd.bl);
        }
        if (bd.driver < 3) flag("색 반전", &bd.invert);
    }
    gap(12);
    if (sectionHeader("02", "터치")) {
        combo("방식", &bd.touch, 4, boardTouchKo);
        if (bd.touch == 3) {
            pins("SDA", &bd.tsda, "SCL", &bd.tscl);
            pins("RST", &bd.trst, "INT", &bd.tint);
            if (bd.driver != 4) flag("X·Y 바꿈", &bd.tswap);
        }
        if (bd.touch == 1) {
            pins("CS", &bd.tcs, "IRQ", &bd.tirq);
            pins("SCK", &bd.tsck, "MOSI", &bd.tmosi);
            pins("MISO", &bd.tmiso, nullptr, nullptr);
            const float w = (W - px(16)) * 0.5f;
            if (scrubInt("##tx0", "X 시작", &bd.tx0, 0, 4095, w) == 2) done("보정");
            ImGui::SameLine(0, px(16));
            if (scrubInt("##tx1", "X 끝", &bd.tx1, 0, 4095, w) == 2) done("보정");
            if (scrubInt("##ty0", "Y 시작", &bd.ty0, 0, 4095, w) == 2) done("보정");
            ImGui::SameLine(0, px(16));
            if (scrubInt("##ty1", "Y 끝", &bd.ty1, 0, 4095, w) == 2) done("보정");
            flag("X·Y 바꿈", &bd.tswap);
        }
        if (bd.touch == 2 && bd.driver != 0) noteText("TFT_eSPI 드라이버를 쓸 때만 됩니다.");
    }
    gap(12);
    const int lines = boardBufLines(g.doc);
    const double kb = g.doc.resW * 2.0 * lines * (bd.dbl ? 2 : 1) / 1024.0;
    snprintf(b, sizeof b, bd.driver == 4 ? "RAM %.1f KB + PSRAM 1.2 MB" : "RAM %.1f KB", kb);
    if (sectionHeader("03", "프레임", b)) {
        combo("그리기 버퍼", &bd.buf, 4, boardBufKo);
        flag("두 장 쓰기", &bd.dbl);
        flag("버퍼를 PSRAM에", &bd.psram);
        fieldLabel("화면 주기");
        snprintf(b, sizeof b, "%d ms  ·  초당 %d장", bd.period, 1000 / std::max(1, bd.period));
        if (comboField("##period", b, W - px(96))) {
            for (int p : {16, 20, 33, 50, 100}) {
                snprintf(b, sizeof b, "%d ms  ·  초당 %d장", p, 1000 / p);
                if (ImGui::Selectable(b, p == bd.period) && p != bd.period) { bd.period = p; done("화면 주기"); }
            }
            endComboField();
        }
        if (!bd.psram && kb > (bd.driver == 4 ? 480 : 160)) noteText("내부 RAM에는 클 수 있습니다. 버퍼를 줄이거나 PSRAM을 쓰세요.");
    }
    gap(12);
    const bool need = usesSd(g.doc);
    if (sectionHeader("04", "SD 카드", need ? "이미지에 사용" : bd.sd ? "씀" : "안 씀")) {
        if (!need) flag("카드 쓰기", &bd.sd);
        if (need || bd.sd) {
            combo("연결", &bd.sdmmc, 2, [](int i) { return i ? "SDMMC 4비트 (ESP32-P4·S3)" : "SPI"; });
            if (bd.sdmmc) {
                pins("CLK", &bd.sdclk, "CMD", &bd.sdcmd);
                pins("D0", &bd.sdd0, "D1", &bd.sdd1);
                pins("D2", &bd.sdd2, "D3", &bd.sdd3);
            } else {
                pins("CS", &bd.sdcs, "MHz", &bd.sdmhz);
                pins("SCK", &bd.sdsck, "MOSI", &bd.sdmosi);
                pins("MISO", &bd.sdmiso, nullptr, nullptr);
            }
            noteText("내보낸 sd 폴더 안의 것을 카드 맨 위에 복사하세요. LVGL에서는 S: 드라이브입니다.");
        }
    }
    {   // 펌웨어 크기 어림과 Partition Scheme 추천(내보낸 파일이 바뀔 때만 다시 센다)
        static const void* of = nullptr;
        static size_t ofN = 0;
        static FlashPlan fp;
        static SdMove mv;
        if (of != (const void*)g.gen.data() || ofN != g.gen.size()) { fp = flashPlan(g.doc, g.gen); mv = sdMove(g.doc, fp); of = g.gen.data(); ofN = g.gen.size(); }
        char hb[96];
        snprintf(hb, sizeof hb, "약 %.2f MB", fp.total / 1048576.0);
        gap(10);
        if (sectionHeader("05", "플래시", hb)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float W = ImGui::GetContentRegionAvail().x;
            if (!fp.scheme.empty()) {   // 앱 칸 막대: 기본·그림·글꼴
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float h = px(10);
                float x = p.x;
                auto seg = [&](int bytes, ImU32 c) {
                    const float w = W * (float)bytes / (float)fp.appMax;
                    dl->AddRectFilled(ImVec2(x, p.y), ImVec2(std::min(x + w, p.x + W), p.y + h), c);
                    x += w;
                };
                seg(fp.base, col::ink3);
                seg(fp.images, col::ink);
                seg(fp.fonts + fp.builtin, col::ink2);
                dl->AddRect(p, p + ImVec2(W, h), col::hair2);
                ImGui::Dummy(ImVec2(W, h + px(4)));
                snprintf(hb, sizeof hb, "LVGL·보드 %d KB · 이미지 %d KB · 글꼴 %d KB", fp.base / 1024, fp.images / 1024, (fp.fonts + fp.builtin) / 1024);
                noteText(hb);
                snprintf(hb, sizeof hb, " · 앱 칸 %.1f MB의 약 %d%%", fp.appMax / 1048576.0, (int)(100.0 * fp.total / fp.appMax + 0.5));
                noteText((std::string(fp.p4 ? "" : "ESP32라면 ") + "도구 > Partition Scheme > " + fp.scheme + hb).c_str());
            }
            if (!fp.note.empty()) noteText(fp.note.c_str());
            if (mv.images) {   // 넘칠 때: 큰 이미지부터 SD 카드로 보내는 일을 여기서 한 번에
                snprintf(hb, sizeof hb, "큰 이미지 %d개를 SD 카드로 옮기기 · %.1f MB", mv.images, mv.bytes / 1048576.0);
                const bool enough = mv.fits;
                if (textLink(hb, col::red)) {
                    applySdMove(g.doc, mv);
                    commit("이미지 " + std::to_string(mv.images) + "개 저장 위치 SD 카드");
                    mv = SdMove();
                    changed = true;
                }
                tooltip(enough ? "플래시에 든 이미지를 큰 것부터 SD 카드에 두면 들어갑니다. 이미지마다 설정의 저장 위치에서 바꿀 수도 있습니다"
                                : "이것만으로는 모자랍니다. 이미지마다 설정의 저장 위치에서 바꿀 수도 있습니다");
            }
        }
    }
    ImGui::PopStyleVar();
    return changed;
}

static void exportToFolder() {
    std::wstring dir;
    const bool ard = g.genMode == 1;
    if (!platformPickFolder(dir, ard ? L"스케치를 만들 폴더 (그 안에 스케치 폴더가 생깁니다)" : L"내보낼 폴더")) return;
    if (ard) dir += L"\\" + utf8ToWide(sketchName(g.doc));
    int kept = 0;
    const int ok = writeFiles(g.gen, dir, kept);
    if (ok == (int)g.gen.size()) {
        g.stampT = g.now;
        const int gone = removeStale(g.gen, dir);   // 다 쓴 뒤에만 옛 파일을 치운다
        showToast("내보내기 완료 · 파일 " + std::to_string(ok - kept) + "개 → " + wideToUtf8(dir) + (kept ? " (.ino는 그대로 둠)" : "") +
                  (gone ? " · 옛 파일 " + std::to_string(gone) + "개는 휴지통으로" : ""));
    } else {
        showToast("일부 파일을 쓰지 못함 · " + std::to_string(ok) + "/" + std::to_string(g.gen.size()));
    }
}

void drawExportDialog(ImGuiViewport* vp) {
    char b[256];
    if (g.openExport) { ImGui::OpenPopup("##export"); g.openExport = false; }
    ImVec2 es(std::min(px(g.genMode == 1 ? 1200.f : 1000.f), vp->Size.x - px(80)), std::min(px(g.genMode == 1 ? 780.f : 680.f), vp->Size.y - px(60)));
    ImGui::SetNextWindowPos(vp->Pos + vp->Size * 0.5f, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(es);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    if (ImGui::BeginPopupModal("##export", nullptr,
                               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        dl->AddRectFilled(wp, wp + ws, col::sheet);
        dl->AddRect(ImFloor(wp + ImVec2(px(10), px(10))), ImFloor(wp + ws - ImVec2(px(10), px(10))), col::ink);
        float L = wp.x + px(32), T = wp.y + px(28);
        textAt(dl, F.head, 26, ImVec2(L, T - px(8)), col::ink, "내보내기", 7.f);
        // 줄 수는 파일이 바뀔 때만 센다
        static std::vector<int> lineCount;
        static const void* counted = nullptr;
        static size_t countedN = 0;
        if (counted != (const void*)g.gen.data() || countedN != g.gen.size() || lineCount.size() != g.gen.size()) {
            lineCount.clear();
            for (auto& f : g.gen) lineCount.push_back(f.binary ? 0 : (int)std::count(f.text.begin(), f.text.end(), '\n'));
            counted = g.gen.data();
            countedN = g.gen.size();
        }
        {
            const char* modes[2] = {"C 코드", "아두이노"};
            int m = g.genMode;
            ImGui::SetCursorScreenPos(ImVec2(L + px(166), T - px(2)));
            ImGui::PushClipRect(ImVec2(L, T - px(8)), ImVec2(L + px(370), T + px(40)), true);
            ImGui::BeginChild("##modes", ImVec2(px(190), px(36)), 0, ImGuiWindowFlags_NoScrollbar);
            if (segTabs("##mode", modes, 2, &m) && m != g.genMode) { g.genMode = m; regenerateExport(); counted = nullptr; }
            ImGui::EndChild();
            ImGui::PopClipRect();
        }
        snprintf(b, sizeof b, "파일 %d개  ·  REV %s", (int)g.gen.size(), g.hist.label(g.hist.cur).c_str());
        textAt(dl, F.ui, 15, ImVec2(L + px(380), T + px(4)), col::ink2, b);
        // 닫기
        {
            ImVec2 cp(wp.x + ws.x - px(52), wp.y + px(24));
            ImGui::SetCursorScreenPos(cp);
            if (ImGui::InvisibleButton("##close", ImVec2(px(26), px(26))) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
            bool hv = ImGui::IsItemHovered();
            ImVec2 c = cp + ImVec2(px(13), px(13));
            float k = px(6);
            dl->AddLine(c - ImVec2(k, k), c + ImVec2(k, k), hv ? col::red : col::ink, 1.4f);
            dl->AddLine(c + ImVec2(-k, k), c + ImVec2(k, -k), hv ? col::red : col::ink, 1.4f);
        }
        float top = T + px(52);
        hline(dl, L, wp.x + ws.x - px(32), top - px(10), col::ink);
        // 파일 목록
        float listW = px(g.genMode == 1 ? 210.f : 200.f);
        const float boardW = g.genMode == 1 ? px(372) : 0.f;
        ImGui::SetCursorScreenPos(ImVec2(L, top));
        ImGui::BeginChild("##files", ImVec2(listW + px(8), wp.y + ws.y - px(72) - top), 0, 0);
        ImDrawList* mainDl = dl;
        dl = ImGui::GetWindowDrawList();
        const ImVec2 fo = ImGui::GetCursorScreenPos();
        for (int i = 0; i < (int)g.gen.size(); i++) {
            ImGui::PushID(i);
            ImVec2 a(fo.x, fo.y + i * px(28));
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("##f", ImVec2(listW, px(28)))) g.genTab = i;
            bool hv = ImGui::IsItemHovered(), on = i == g.genTab;
            if (hv && !on) dl->AddRectFilled(a, a + ImVec2(listW, px(28)), col::hover);
            textAt(dl, F.mono, 13, a + ImVec2(px(6), px(6)), on ? col::red : col::ink, ellipsize(F.mono, 13, g.gen[i].name, listW - px(54)).c_str());
            const int ln = i < (int)lineCount.size() ? lineCount[i] : 0;
            if (g.gen[i].binary) snprintf(b, sizeof b, "%.0fK", std::max(1.0, g.gen[i].text.size() / 1024.0));
            else snprintf(b, sizeof b, "%d", ln);
            textAt(dl, F.mono, 11, a + ImVec2(listW - textW(F.mono, 11, b) - px(6), px(8)), col::ink3, b);
            if (on) dl->AddLine(ImVec2(a.x, a.y + px(28) - 0.5f), ImVec2(a.x + listW, a.y + px(28) - 0.5f), col::red);
            ImGui::PopID();
        }
        ImGui::SetCursorScreenPos(fo);
        ImGui::Dummy(ImVec2(1, g.gen.size() * px(28)));
        ImGui::EndChild();
        dl = mainDl;
        float codeX = L + listW + px(18);
        float bottomH = px(64);
        ImGui::SetCursorScreenPos(ImVec2(codeX, top));
        if (!g.gen.empty()) {
            g.genTab = ImClamp(g.genTab, 0, (int)g.gen.size() - 1);
            const GenFile& gf = g.gen[g.genTab];
            static std::string shown;
            static const void* shownOf = nullptr;
            static size_t shownLen = 0;
            if (shownOf != (const void*)gf.text.data() || shownLen != gf.text.size()) {   // 그림 배열처럼 긴 것은 앞부분만
                shownOf = gf.text.data();
                shownLen = gf.text.size();
                if (gf.binary) shown = "이진 파일 " + std::to_string(gf.text.size()) + " 바이트\n\nLVGL 이미지 파일(.bin)입니다.\nSD 카드의 " + gf.name.substr(2) + " 에 두세요.";
                else shown = gf.text.size() > 120000 ? gf.text.substr(0, 4000) + "\n… 이하 생략" : gf.text;
            }
            drawCodeView(shown, ImVec2(wp.x + ws.x - px(32) - codeX - (boardW > 0 ? boardW + px(18) : 0.f), wp.y + ws.y - bottomH - top - px(8)));
        }
        if (g.genMode == 1) {
            ImGui::SetCursorScreenPos(ImVec2(wp.x + ws.x - px(32) - boardW, top));
            ImGui::BeginChild("##board", ImVec2(boardW, wp.y + ws.y - bottomH - top - px(8)), 0, 0);
            if (drawBoard()) { regenerateKeepTab(); counted = nullptr; }
            ImGui::EndChild();
        }
        // 아래 단추
        float by = wp.y + ws.y - bottomH + px(8);
        textAt(dl, F.ui, 14, ImVec2(L, by - px(2)), col::ink2, g.genMode == 1 ? "LVGL 9.1 이상이 필요합니다. .ino는 처음 한 번만 만들고 다시 덮어쓰지 않습니다." : "lv_conf.h에 필요한 설정은 ui.h 머리말에 적혀 있습니다.");
        {
            const fontgen::Plan pl = fontgen::plan(g.doc);
            if (!pl.sizes.empty()) {
                int bytes = 0;
                std::string sz;
                for (auto& [size, cps] : pl.sizes) { bytes += pl.bytes(size); sz += (sz.empty() ? "" : " · ") + std::to_string(size); (void)cps; }
                snprintf(b, sizeof b, "한글 글꼴 ui_font.c  ·  %s px  ·  %.1f KB", sz.c_str(), bytes / 1024.0);
                textAt(dl, F.ui, 14, ImVec2(L, by + px(17)), col::ink2, b);
            }
        }
        float bx = wp.x + ws.x - px(32);
        ImGui::SetCursorScreenPos(ImVec2(bx - px(150), by));
        if (lineButton(g.genMode == 1 ? "스케치 저장…" : "폴더에 저장…", ImVec2(px(150), px(32)), 1)) exportToFolder();
        ImGui::SetCursorScreenPos(ImVec2(bx - px(150) - px(10) - px(110), by));
        if (lineButton("복사", ImVec2(px(110), px(32)), 0, g.gen.empty() ? nullptr : "현재 파일") && !g.gen.empty()) {
            ImGui::SetClipboardText(g.gen[g.genTab].text.c_str());
            showToast("복사됨 · " + g.gen[g.genTab].name);
        }
        // 내보내기 도장
        if (g.stampT > 0) {
            float t = (float)(g.now - g.stampT);
            float k = easeOut(t / 0.22f);
            float r = px(50) * (1.f + 0.5f * (1.f - k));
            stamp(dl, ImVec2(wp.x + ws.x - px(118), wp.y + px(64)), r, "완료", todayStamp().c_str(), -0.21f, std::min(1.f, t / 0.1f));
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}
