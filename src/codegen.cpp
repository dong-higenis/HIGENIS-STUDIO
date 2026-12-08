// 내보내기: 도면 → LVGL v9 C 코드
#include "codegen_in.h"
#include "history.h"
#include "platform.h"
#include "fontgen.h"
#include "fontface.h"
#include "image.h"
#include "higenis_fx_text.h"

#include <algorithm>
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <tuple>

static std::string hex(int v) {
    char b[16];
    snprintf(b, sizeof b, "0x%06X", v & 0xFFFFFF);
    return b;
}
// 팔레트에 이름이 있는 색은 UI_COLOR_이름으로 (내보내는 동안만 쓰는 도면)
static const Document* g_cgDoc = nullptr;
static std::string colorName(const NamedColor& c);

namespace codegen {

std::string cmt(const std::string& s, int maxChars) {
    std::string r;
    int n = 0;
    for (size_t i = 0; i < s.size(); i++) {
        const unsigned char c = (unsigned char)s[i];
        if ((c & 0xC0) != 0x80 && ++n > maxChars) { r += "..."; break; }
        if (c < 0x20 || c == 0x7F) { r += ' '; continue; }
        if (!r.empty() && ((r.back() == '*' && c == '/') || (r.back() == '/' && c == '*'))) r += ' ';
        r += (char)c;
    }
    return r;
}
std::string cstr(const std::string& s) {
    std::string o;
    bool open = false;
    for (uint32_t cp : fontgen::decode(s)) {
        if (const SymbolInfo* y = symbolOf(cp)) {
            if (open) { o += '"'; open = false; }
            if (!o.empty()) o += ' ';
            o += y->macro;
            continue;
        }
        if (!open) {
            if (!o.empty()) o += ' ';
            o += '"';
            open = true;
        }
        if (cp == '\\') o += "\\\\";
        else if (cp == '"') o += "\\\"";
        else if (cp == '\n') o += "\\n";
        else if (cp == '\r') o += "\\r";
        else if (cp == '\t') o += "\\t";
        else if (cp == '?') o += "\\?";   // 트라이그래프 방지
        else o += fontgen::encode(cp);
    }
    if (open) o += '"';
    return o.empty() ? "\"\"" : o;
}
std::string col(int v) {
    if (g_cgDoc)
        if (const NamedColor* c = paletteOf(*g_cgDoc, v)) return colorName(*c);
    return hex(v);
}
std::vector<std::pair<std::string, std::string>> styleCalls(const Document& d, int p, const StyleSet::Item& it, std::vector<std::string>& images) {
    const int v = it.v;
    const std::string n = std::to_string(v);
    const StylePropInfo& pi = stylePropInfo(p);
    switch (p) {
    case SP_TEXT_FONT: case SP_FACE: return {};
    case SP_PAD: return {{"pad_all", n}};
    case SP_SHADOW: return {{"shadow_width", n}};
    case SP_LETTER: return {{"text_letter_space", n}};
    case SP_LINE: return {{"text_line_space", n}};
    case SP_IMG_TINT: return {{"image_recolor", "lv_color_hex(" + col(v) + ")"}};
    case SP_IMG_TINT_OPA: return {{"image_recolor_opa", n}};
    case SP_TALIGN: {
        static const char* al[] = {"AUTO", "LEFT", "CENTER", "RIGHT"};
        return {{"text_align", std::string("LV_TEXT_ALIGN_") + al[v & 3]}};
    }
    case SP_DECOR: {
        static const char* dc[] = {"LV_TEXT_DECOR_NONE", "LV_TEXT_DECOR_UNDERLINE", "LV_TEXT_DECOR_STRIKETHROUGH", "(lv_text_decor_t)(LV_TEXT_DECOR_UNDERLINE | LV_TEXT_DECOR_STRIKETHROUGH)"};
        return {{"text_decor", dc[v & 3]}};
    }
    case SP_GRAD_DIR: return {{"bg_grad_dir", v == 1 ? "LV_GRAD_DIR_VER" : v == 2 ? "LV_GRAD_DIR_HOR" : "LV_GRAD_DIR_NONE"}};
    case SP_BG_IMAGE_SRC: {
        if (it.s.empty() || !image::find(d, it.s)) return {};
        const Widget pw = bgImageProxy(it.s);
        if (image::onSd(pw)) return {{"bg_image_src", cstr("S:" + image::sdPath(d, pw))}};
        const std::string id = image::ident(d, pw);
        if (std::find(images.begin(), images.end(), id) == images.end()) images.push_back(id);
        return {{"bg_image_src", "&" + id}};
    }
    case SP_COLOR_FILTER_OPA: return {{"color_filter_dsc", "&lv_color_filter_shade"}, {"color_filter_opa", n}};
    case SP_TRANSITION: return {{"transition", "higenis_transition_dsc(" + n + ")"}};
    default: break;
    }
    if (pi.kind == SK_COLOR) return {{pi.key, "lv_color_hex(" + col(v) + ")"}};
    if (pi.kind == SK_BOOL) return {{pi.key, v ? "true" : "false"}};
    if (pi.kind == SK_ENUM) return {{pi.key, enumC(p, v)}};
    return {{pi.key, n}};
}

bool styleNeedsWg(const StyleSet& s) {
    for (const auto& i : s.items) if (StyleSet::propOf(i.key) == SP_TRANSITION) return true;
    return false;
}

std::string styleSel(int part, int st) {
    if (part == PT_MAIN) return st == ST_DEFAULT ? "0" : stateLv(st);   // LV_PART_MAIN == 0
    if (st == ST_DEFAULT) return partLv(part);
    return std::string("(lv_style_selector_t)") + partLv(part) + " | (lv_style_selector_t)" + stateLv(st);
}

std::string upper(std::string s) {
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    return s;
}
std::string fontRef(const fontgen::Plan& pl, int size, int face) {
    if (pl.usesFace(face, size)) return "ui_face" + std::to_string(face) + "_" + std::to_string(size);
    return (pl.uses(size) ? "ui_font_" : "lv_font_montserrat_") + std::to_string(size);
}
std::string varIdent(const std::string& name) { return "subj_" + sanitizeIdent(name); }
std::string goFn(const std::string& target, int anim, int ms) {
    if (anim == TR_NONE) return "go_to_" + target;
    return "go_to_" + target + "_" + transKey(anim) + "_" + std::to_string(ms);
}

}  // namespace codegen
using namespace codegen;

// 글꼴 파일: 쓴 글자만 담은 4bpp 비트맵
template <class GlyphFn>
static std::string fontTables(const std::string& n, const std::vector<uint32_t>& cps, GlyphFn glyphOf) {
    std::string c = "static const uint8_t bitmap_" + n + "[] = {\n", dsc, list;
    char b[256];
    size_t idx = 0;
    int col = 0;
    for (uint32_t cp : cps) {
        const fontgen::Glyph& g = glyphOf(cp);
        snprintf(b, sizeof b, "    /* U+%04X %s */\n   ", cp, cp == '/' || cp == '*' || cp == '\\' ? "" : fontgen::encode(cp).c_str());
        c += b;
        for (size_t i = 0; i < g.bits.size(); i++) {
            snprintf(b, sizeof b, " 0x%02x,", g.bits[i]);
            c += b;
            if (i % 16 == 15 && i + 1 < g.bits.size()) c += "\n   ";
        }
        c += "\n";
        snprintf(b, sizeof b, "    {.bitmap_index = %u, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = %d, .ofs_y = %d},\n", (unsigned)idx, g.adv16, g.w, g.h, g.ox, g.oy);
        dsc += b;
        snprintf(b, sizeof b, " 0x%x,", cp - cps.front());
        if (col++ % 12 == 0) list += "\n   ";
        list += b;
        idx += g.bits.size();
    }
    if (idx == 0) c += "    0x00\n";
    c += "};\n\nstatic const lv_font_fmt_txt_glyph_dsc_t glyphs_" + n + "[] = {\n    {.bitmap_index = 0}, /* 0번은 비워 둔다 */\n" + dsc + "};\n\n";
    c += "static const uint16_t unicode_" + n + "[] = {" + list + "\n};\n\n";
    snprintf(b, sizeof b, "static const lv_font_fmt_txt_cmap_t cmaps_%s[] = {{\n    .range_start = 0x%x, .range_length = %u, .glyph_id_start = 1,\n", n.c_str(), cps.front(),
             (unsigned)(uint16_t)(cps.back() - cps.front() + 1));
    c += b;
    c += "    .unicode_list = unicode_" + n + ", .glyph_id_ofs_list = NULL, .list_length = " + std::to_string(cps.size()) + ",\n    .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY,\n}};\n\n";
    c += "static const lv_font_fmt_txt_dsc_t dsc_" + n + " = {\n    .glyph_bitmap = bitmap_" + n + ",\n    .glyph_dsc = glyphs_" + n + ",\n    .cmaps = cmaps_" + n + ",\n    .cmap_num = 1,\n    .bpp = 4,\n};\n\n";
    return c;
}
static std::string fontObject(const std::string& decl, const std::string& n, int lh, int bl, const std::string& fallback) {
    return decl + " = {\n    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,\n    .line_height = " + std::to_string(lh) + ",\n    .base_line = " + std::to_string(bl) +
           ",\n#if LV_VERSION_CHECK(9, 3, 0)\n    .static_bitmap = 1,\n#endif\n    .dsc = &dsc_" + n + ",\n" + (fallback.empty() ? "" : "    .fallback = " + fallback + ",\n") + "};\n";
}
// 함께 든 글꼴(OFL 1.1)의 저작권과 라이선스 원문. 내보낸 글리프와 함께 원문을 넣어야 한다
struct Ofl { const char* prefix; const char* file; const char* copyright; };
static const Ofl kOfl[] = {
    {"IBMPlexSansKR", "OFL-plexkr.txt", "Copyright (c) 2017 IBM Corp. with Reserved Font Name \"Plex\""},
    {"BarlowCondensed", "OFL-barlow.txt", "Copyright 2017 The Barlow Project Authors"},
    {"ChivoMono", "OFL-chivomono.txt", "Copyright 2018 The Chivo Project Authors, 2022 The Chivo Mono Project Authors"},
};
static const Ofl* oflFor(const std::string& key) {   // key: "@파일 이름"
    for (auto& o : kOfl)
        if (key.size() > 1 && key[0] == '@' && key.compare(1, strlen(o.prefix), o.prefix) == 0) return &o;
    return nullptr;
}

static void generateFont(const Document& d, const fontgen::Plan& pl, const std::string& stamp, std::vector<GenFile>& files) {
    std::string h, c, notice;
    char b[256];
    std::vector<const Ofl*> ofl;   // ui_font_OFL.txt에 넣을 원문(겹치지 않게)
    auto needOfl = [&](const Ofl* o) { if (o && std::find(ofl.begin(), ofl.end(), o) == ofl.end()) ofl.push_back(o); };
    if (!pl.sizes.empty()) {
        notice = " * 한글 글리프는 IBM Plex Sans KR에서 뽑았습니다.\n"
                 " * " + std::string(kOfl[0].copyright) + "\n"
                 " * SIL Open Font License 1.1 (전문: ui_font_OFL.txt)\n";
        needOfl(&kOfl[0]);
    }
    int total = 0;
    for (auto& [size, cps] : pl.sizes) { total += pl.bytes(size); (void)cps; }
    for (auto& [k, cps] : pl.faces) total += fontgen::faceBytes(d, k.first, k.second, cps);
    for (auto& f : d.fonts) {
        bool used = false;
        for (auto& [k, cps] : pl.faces) if (k.first == f->id) used = true;
        if (!used) continue;
        if (const Ofl* o = oflFor(f->key)) {
            notice += " * 글꼴 " + cmt(f->name) + ": " + o->copyright + "\n *   SIL Open Font License 1.1 (전문: ui_font_OFL.txt)\n";
            needOfl(o);
        } else {
            notice += " * 글꼴 " + cmt(f->name) + " — 배포하기 전에 이 글꼴의 사용 조건을 확인하세요\n";
        }
    }
    h += "/**\n * ui_font.h — Higenis Studio에서 내보냄 " + stamp + "\n" + notice + " */\n#ifndef UI_FONT_H\n#define UI_FONT_H\n\n#include \"lvgl.h\"\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
    h += "/* 쓰기 전에 ui_font_init()을 부른다(여러 번 불러도 된다) */\n";
    for (auto& [size, cps] : pl.sizes) { h += "extern lv_font_t ui_font_" + std::to_string(size) + ";\n"; (void)cps; }
    for (auto& [k, cps] : pl.faces) { h += "extern const lv_font_t " + fontRef(pl, k.second, k.first) + ";\n"; (void)cps; }
    h += "\nvoid ui_font_init(void);\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";

    snprintf(b, sizeof b, " · 약 %.1f KB\n", total / 1024.0);
    c += "/**\n * ui_font.c — Higenis Studio에서 내보냄 " + stamp + b + notice + " */\n#include \"ui_font.h\"\n";
    int lh, bl;
    for (auto& [size, cps] : pl.sizes) {
        const int sz = size;
        const std::string n = std::to_string(size);
        snprintf(b, sizeof b, "\n/* ───── %d px · %d자 · %d 바이트 ───── */\n", size, (int)cps.size(), pl.bytes(size));
        c += b + fontTables(n, cps, [&](uint32_t cp) -> const fontgen::Glyph& { return fontgen::glyph(sz, cp); });
        fontgen::metrics(size, lh, bl);
        c += fontObject("static const lv_font_t font_kr_" + n, n, lh, bl, "") + "\nlv_font_t ui_font_" + n + ";\n";
    }
    for (auto& [k, cps] : pl.faces) {
        const auto* f = fontface::find(d, k.first);
        if (!f) continue;
        const int sz = k.second;
        const std::string n = "f" + std::to_string(k.first) + "_" + std::to_string(sz);
        snprintf(b, sizeof b, "\n/* ───── %s · %d px · %d자 ───── */\n", cmt((*f)->name, 40).c_str(), sz, (int)cps.size());
        c += b + fontTables(n, cps, [&](uint32_t cp) -> const fontgen::Glyph& { return fontface::glyph(**f, sz, cp); });
        fontface::metrics(**f, sz, lh, bl);
        c += fontObject("const lv_font_t " + fontRef(pl, sz, k.first), n, lh, bl, "&" + fontRef(pl, sz, 0));
    }
    c += "\nvoid ui_font_init(void)\n{\n";
    for (auto& [size, cps] : pl.sizes) {
        const std::string n = std::to_string(size);
        c += "    ui_font_" + n + " = lv_font_montserrat_" + n + ";\n    ui_font_" + n + ".fallback = &font_kr_" + n + ";\n";
        (void)cps;
    }
    c += "}\n";
    files.push_back({"ui_font.c", c});
    files.push_back({"ui_font.h", h});
    if (!ofl.empty()) {
        std::string lic;
        for (const Ofl* o : ofl) {
            if (!lic.empty()) lic += "\n\n------------------------------------------------------------------------------\n\n";
            lic += fontLicenseText(o->file);
        }
        files.push_back({"ui_font_OFL.txt", lic});
    }
}

// 내보낼 그림: 위젯이 그리는 것과 스타일의 배경 이미지
static std::vector<Widget> exportImages(const Widget& w) {
    std::vector<Widget> o;
    for (const std::string& name : imageNames(w)) o.push_back(imageProxy(w, name));
    for (const std::string& name : styleImages(w.style)) o.push_back(bgImageProxy(name));
    return o;
}

// 그림: 플래시에 둘 것은 C 배열, SD 카드에 둘 것은 LVGL .bin 파일
static void generateImages(const Document& d, const std::string& stamp, std::vector<GenFile>& files) {
    std::set<std::string> done;
    std::vector<Widget> all;
    for (auto& s : d.screens)
        for (auto& w0 : s.widgets)
            for (const Widget& w : exportImages(w0)) all.push_back(w);
    for (const SharedStyle& ss : d.styles)
        for (const std::string& n : styleImages(ss.v)) all.push_back(bgImageProxy(n));
    {
        for (const Widget& w : all) {   // 애니 이미지·이미지 버튼은 그림마다 이미지처럼, 배경 이미지는 원래 크기로
            const auto* a = image::find(d, w.text);
            if (!a) continue;
            int W, H;
            image::size(d, w, W, H);
            const auto v = image::variant(*a, W, H, image::fit(w), d.depth, w.x2.img);
            const std::string id = image::ident(d, w);
            if (image::onSd(w)) {
                const std::string path = "sd" + image::sdPath(d, w);
                if (!done.insert(path).second) continue;
                const std::vector<uint8_t> bin = v->bin();
                files.push_back({path, std::string(bin.begin(), bin.end()), true});
                continue;
            }
            if (!done.insert(id).second) continue;
            std::string c = "/**\n * " + id + ".c — Higenis Studio에서 내보냄 " + stamp + "\n * " + cmt((*a)->file) + " · " + std::to_string(W) + "x" + std::to_string(H) + " · " + v->cfName() + " · " +
                            std::to_string(v->data.size()) + " 바이트\n */\n#include \"lvgl.h\"\n\nstatic const LV_ATTRIBUTE_MEM_ALIGN LV_ATTRIBUTE_LARGE_CONST uint8_t map[] = {";
            static const char* hx = "0123456789abcdef";
            c.reserve(c.size() + v->data.size() * 5 + 1024);
            for (size_t i = 0; i < v->data.size(); i++) {
                if (i % 20 == 0) c += "\n    ";
                c += "0x"; c += hx[v->data[i] >> 4]; c += hx[v->data[i] & 15]; c += ',';
            }
            c += "\n};\n\nconst lv_image_dsc_t " + id + " = {\n    .header.magic = LV_IMAGE_HEADER_MAGIC,\n    .header.cf = " + v->cfName() + ",\n    .header.w = " + std::to_string(W) +
                 ",\n    .header.h = " + std::to_string(H) + ",\n    .header.stride = " + std::to_string(v->stride) + ",\n    .data_size = sizeof(map),\n    .data = map,\n};\n";
            files.push_back({id + ".c", c});
        }
    }
}

int writeFiles(const std::vector<GenFile>& files, const std::wstring& dir, int& kept) {
    int ok = 0;
    kept = 0;
    for (auto& f : files) {
        std::wstring path = dir + L"\\" + utf8ToWide(f.name);
        for (wchar_t& ch : path) if (ch == L'/') ch = L'\\';
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
        if (f.keep && std::filesystem::exists(path, ec)) { kept++; ok++; continue; }
        FILE* fp = _wfopen(path.c_str(), L"wb");
        if (!fp) continue;
        const bool w = fwrite(f.text.data(), 1, f.text.size(), fp) == f.text.size();
        if (fclose(fp) == 0 && w) ok++;
    }
    return ok;
}

// 머리말에 이 프로그램의 표시가 있는가 (옛 VELLUM 표시 포함) (사람이 만든 파일은 건드리지 않으려고)
static bool madeByUs(const std::filesystem::path& p) {
    FILE* f = _wfopen(p.c_str(), L"rb");
    if (!f) return false;
    char b[640];
    const size_t n = fread(b, 1, sizeof b, f);
    fclose(f);
    const std::string h(b, n);
    for (const char* m : {"Higenis Studio에서 내보냄", "Higenis Studio가 만든 파일", "VELLUM에서 내보냄", "VELLUM이 만든 파일"})
        if (h.find(m) != std::string::npos) return true;
    return false;
}

int removeStale(const std::vector<GenFile>& files, const std::wstring& dir, std::vector<std::string>* gone) {
    auto lower = [](std::wstring s) { for (wchar_t& c : s) c = (wchar_t)towlower(c); return s; };
    std::set<std::wstring> now;
    for (auto& f : files) {
        std::wstring n = utf8ToWide(f.name);
        for (wchar_t& ch : n) if (ch == L'/') ch = L'\\';
        now.insert(lower(n));
    }
    std::error_code ec;
    // 예전(VELLUM) 스케치의 .ino는 "vellum_port.h"를 부른다. .ino는 사람 몫이라 고치지 않고, 그 이름을 새 머리 파일로 잇는다
    if (now.count(L"higenis_port.h")) {
        for (auto it = std::filesystem::directory_iterator(dir, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
            if (lower(it->path().extension().wstring()) != L".ino") continue;
            std::ifstream in(it->path(), std::ios::binary);
            const std::string ino((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (ino.find("vellum_port.h") == std::string::npos) continue;
            std::ofstream(std::filesystem::path(dir) / L"vellum_port.h", std::ios::binary)
                << "/* Higenis Studio가 만든 파일입니다. 예전 이름을 쓰는 .ino를 위해 남겨 둡니다. */\n#include \"higenis_port.h\"\n"
                   "#define vellum_begin higenis_begin\n#define vellum_loop higenis_loop\n#define vellum_sd_ok higenis_sd_ok\n";
            now.insert(L"vellum_port.h");
            break;
        }
        ec.clear();
    }
    std::wstring list;   // SHFileOperation: 널로 나누고 널 두 개로 끝낸다
    int n = 0;
    // 용도별 폴더 안까지 본다. 예전처럼 한 폴더에 쌓였던 도우미(higenis_fx 등)도 이름으로 알아본다(그대로 두면 함수가 두 벌이 된다)
    static const wchar_t* oldFlat[] = {L"higenis_fx.c", L"higenis_fx.h", L"higenis_widgets.c", L"higenis_widgets.h", L"ui_font_ofl.txt"};
    for (auto it = std::filesystem::recursive_directory_iterator(dir, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        std::error_code fe;
        if (!it->is_regular_file(fe)) continue;
        const std::filesystem::path relp = std::filesystem::relative(it->path(), dir, fe);
        const std::wstring rel = lower(relp.wstring());
        if (fe || now.count(rel)) continue;
        bool flat = false;
        for (const wchar_t* o : oldFlat) flat = flat || rel == o;
        const std::wstring ext = lower(it->path().extension().wstring());
        if (!flat && ext != L".c" && ext != L".h" && ext != L".cpp") continue;   // .ino·.txt·그림 원본은 그대로
        if (!flat && !madeByUs(it->path())) continue;
        list += it->path().wstring();
        list.push_back(L'\0');
        if (gone) gone->push_back(relp.u8string());
        n++;
    }
    if (!n) return 0;
    list.push_back(L'\0');
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = list.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    if (SHFileOperationW(&op) != 0 || op.fAnyOperationsAborted) {
        if (gone) gone->clear();
        return 0;
    }
    return n;
}

// 시트 이름 → 겹치지 않는 파일/함수 이름 ("ui"는 ui.h와 부딪히므로 피한다)
static std::vector<std::string> screenIdents(const Document& d) {
    std::vector<std::string> out;
    std::set<std::string> used = {"ui", "ui_font", "lvgl", "lv"};
    for (auto& s : d.screens) {
        std::string base = sanitizeIdent(s.name);
        if (base.empty()) base = "screen_" + std::to_string(out.size() + 1);
        std::string n = base;
        for (int i = 2; used.count(n); i++) n = base + "_" + std::to_string(i);
        used.insert(n);
        out.push_back(n);
    }
    return out;
}

static std::string colorName(const NamedColor& c) { return "UI_COLOR_" + upper(sanitizeIdent(c.name)); }

// ui.h: lv_conf.h 요구 사항과 모든 시트
static GenFile uiHeader(const DocGen& g) {
    const Document& d = g.d;
    const std::string& stamp = g.stamp;
    const std::vector<std::string>& idents = g.idents;
    std::string uh;
    char b[512];
    uh += "/**\n * ui.h — Higenis Studio에서 내보냄 " + stamp + " · 도면 " + cmt(d.project) + " · REV " + g.rev + "\n";
    uh += " *\n * lv_conf.h 요구 사항\n";
    snprintf(b, sizeof b, " *   LV_COLOR_FORMAT_DEFAULT  LV_COLOR_FORMAT_%s  (화면 %dx%d)\n", g.fmt, d.resW, d.resH);
    uh += b;
    for (int f : g.fonts) {
        snprintf(b, sizeof b, " *   LV_FONT_MONTSERRAT_%-2d    1\n", f);
        uh += b;
    }
    {
        bool tabs = false;
        for (auto& s : d.screens) for (auto& w : s.widgets) tabs = tabs || w.type == WType::Tabview;
        if (tabs) uh += " *   LV_USE_TABVIEW            1\n";
        auto uses = [&](WType t) { for (auto& s : d.screens) for (auto& w : s.widgets) if (w.type == t) return true; return false; };
        if (uses(WType::Keyboard)) uh += " *   LV_USE_KEYBOARD           1\n";
        if (uses(WType::Qrcode)) uh += " *   LV_USE_QRCODE             1  (기본은 꺼져 있음)\n";
        if (uses(WType::Scale)) uh += " *   LV_USE_SCALE              1\n";
        if (uses(WType::Chart)) uh += " *   LV_USE_CHART              1\n";
        static const struct { WType t; const char* line; } more[] = {
            {WType::AnimImg, "LV_USE_ANIMIMG            1"}, {WType::ButtonMatrix, "LV_USE_BUTTONMATRIX       1"},
            {WType::Calendar, "LV_USE_CALENDAR           1  (머리를 쓰면 LV_USE_CALENDAR_HEADER_ARROW·DROPDOWN도)"},
            {WType::Canvas, "LV_USE_CANVAS             1"}, {WType::ImageButton, "LV_USE_IMAGEBUTTON        1"},
            {WType::Line, "LV_USE_LINE               1"}, {WType::Msgbox, "LV_USE_MSGBOX             1"},
            {WType::Span, "LV_USE_SPAN               1"}, {WType::Spinbox, "LV_USE_SPINBOX            1"},
            {WType::Table, "LV_USE_TABLE              1"}, {WType::Tileview, "LV_USE_TILEVIEW           1"}};
        for (auto& m : more) if (uses(m.t)) uh += std::string(" *   ") + m.line + "\n";
    }
    if (d.round && d.resW == d.resH) uh += " *\n * 원형 화면\n";
    if (!d.credit.empty()) uh += " *\n * " + cmt(d.credit, 400) + "\n";
    if (usesSd(d)) uh += " *\n * SD 카드: sd 폴더의 내용을 카드 맨 위에 복사한다. LVGL 파일 드라이브 'S'가 필요하다\n";
    uh += " */\n#ifndef UI_H\n#define UI_H\n\n#include \"lvgl.h\"\n";
    if (g.plan.any()) uh += "#include \"ui_font.h\"\n";
    if (!d.vars.empty()) uh += "#include \"ui_vars.h\"\n";
    if (!d.colors.empty()) uh += "#include \"ui_colors.h\"\n";
    if (!d.styles.empty()) uh += "#include \"ui_styles.h\"\n";
    if (g.langs) uh += "#include \"ui_lang.h\"\n";
    if (!d.common.nodes.empty()) uh += "#include \"ui_logic.h\"\n";
    for (auto& n : idents) uh += "#include \"" + n + ".h\"\n";
    uh += "\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\nvoid ui_init(void);\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
    return {"ui.h", uh};
}

// ui.c: 테마와 첫 화면
static GenFile uiSource(const Document& d, const std::vector<std::string>& idents) {
    std::string uc;
    uc += "#include \"ui.h\"\n\nvoid ui_init(void)\n{\n";
    uc += "    lv_display_t * disp = lv_display_get_default();\n";
    uc += "    lv_theme_t * theme = lv_theme_default_init(disp, lv_color_hex(" + col(d.primary) +
          "),\n                                               lv_palette_main(LV_PALETTE_RED), " +
          (d.dark ? "true" : "false") + ", LV_FONT_DEFAULT);\n";
    uc += "    lv_display_set_theme(disp, theme);\n";
    if (!d.vars.empty()) uc += "    ui_vars_init(); /* 화면보다 먼저 */\n";
    if (!d.common.nodes.empty()) uc += "    ui_logic_init(); /* 공통 로직: 화면이 바뀌어도 멈추지 않는다 */\n";
    if (!d.screens.empty()) uc += "    lv_screen_load(" + idents[0] + "_create());\n";
    uc += "}\n";
    return {"ui.c", uc};
}

// ui_lang.c / ui_lang.h: 번역 표와 언어 바꾸기
static void langFiles(const Document& d, const std::string& stamp, const TextTable& texts, std::vector<GenFile>& files) {
    std::string lh = "/**\n * ui_lang.h — Higenis Studio에서 내보냄 " + stamp + " · 도면 " + cmt(d.project) + "\n *\n";
    lh += " * 번역: ui_set_language(UI_LANG_" + upper(sanitizeIdent(d.langs[1])) + ");  지금 화면을 그 언어로 다시 만든다(변수 값은 그대로)\n */\n";
    lh += "#ifndef UI_LANG_H\n#define UI_LANG_H\n\n#include \"lvgl.h\"\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\ntypedef enum {\n";
    for (auto& l : d.langs) lh += "    UI_LANG_" + upper(sanitizeIdent(l)) + ",\n";
    lh += "    UI_LANG_COUNT\n} ui_lang_t;\n\ntypedef enum {\n";
    for (auto& e : texts) lh += "    " + e.first + ",\n";
    lh += "    UI_TXT_COUNT\n} ui_txt_t;\n\n";
    lh += "void ui_set_language(ui_lang_t lang);\nui_lang_t ui_get_language(void);\nconst char * ui_tr(ui_txt_t id);\n";
    lh += "void ui_lang_screen(lv_obj_t * (*create)(void)); /* 화면 만드는 함수가 부른다 */\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
    std::string lc = "/* ui_lang.c — Higenis Studio에서 내보냄 " + stamp + " */\n#include \"ui_lang.h\"\n\n#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 2 /* 9.1의 이름 */\n#define LV_SCREEN_LOAD_ANIM_NONE LV_SCR_LOAD_ANIM_NONE\n#endif\n\n";
    lc += "static ui_lang_t cur = UI_LANG_" + upper(sanitizeIdent(d.langs[0])) + ";\nstatic lv_obj_t * (*cur_create)(void) = NULL;\n\n";
    lc += "static const char * const texts[UI_LANG_COUNT][UI_TXT_COUNT > 0 ? UI_TXT_COUNT : 1] = {\n";
    for (size_t li = 0; li < d.langs.size(); li++) {
        lc += "    { /* " + cmt(d.langs[li]) + " */\n";
        for (auto& e : texts) lc += "        " + cstr(e.second[li]) + ",\n";
        if (texts.empty()) lc += "        \"\",\n";
        lc += "    },\n";
    }
    lc += "};\n\n";
    lc += "const char * ui_tr(ui_txt_t id)\n{\n    return (unsigned)id < UI_TXT_COUNT ? texts[cur][id] : \"\";\n}\n\n";
    lc += "ui_lang_t ui_get_language(void)\n{\n    return cur;\n}\n\n";
    lc += "void ui_lang_screen(lv_obj_t * (*create)(void))\n{\n    cur_create = create;\n}\n\n";
    lc += "void ui_set_language(ui_lang_t lang)\n{\n    if ((unsigned)lang >= UI_LANG_COUNT || lang == cur) return;\n    cur = lang;\n";
    lc += "    if (cur_create) lv_screen_load_anim(cur_create(), LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);\n}\n";
    files.push_back({"ui_lang.c", lc});
    files.push_back({"ui_lang.h", lh});
}

// 색 테마의 C 이름: UI_THEME_이름(이름을 쓸 수 없으면 번호)
static std::vector<std::string> themeIdents(const Document& d) {
    std::vector<std::string> o;
    for (size_t i = 0; i < d.themes.size(); i++) {
        std::string n = upper(sanitizeIdent(d.themes[i]));
        bool ascii = !n.empty();
        for (char ch : n) ascii = ascii && (unsigned char)ch < 128;
        if (!ascii || std::find(o.begin(), o.end(), "UI_THEME_" + n) != o.end()) n = std::to_string(i);
        o.push_back("UI_THEME_" + n);
    }
    return o;
}

// ui_colors.c: 색 테마 표와 바꾸기
static GenFile themesSource(const Document& d, const std::string& stamp) {
    char b[512];
    const std::vector<std::string> ids = themeIdents(d);
    std::string c = "/* ui_colors.c — Higenis Studio에서 내보냄 " + stamp + " */\n#include \"ui_colors.h\"\n#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 2 /* 9.1의 이름 */\n#define LV_SCREEN_LOAD_ANIM_NONE LV_SCR_LOAD_ANIM_NONE\n#endif\n";
    if (!d.styles.empty()) c += "#include \"ui_styles.h\"\n";
    c += "\nui_theme_t ui_color_theme = " + ids[0] + ";\nstatic lv_obj_t * (*cur_create)(void) = NULL;\n\n";
    c += "const uint32_t ui_theme_colors[UI_THEME_COUNT][" + std::to_string(d.colors.size()) + "] = {\n";
    for (size_t t = 0; t < d.themes.size(); t++) {
        c += "    { /* " + cmt(d.themes[t]) + " */";
        for (size_t k = 0; k < d.colors.size(); k++) { snprintf(b, sizeof b, "%s0x%06X", k ? ", " : " ", themeColor(d.colors[k], (int)t) & 0xFFFFFF); c += b; }
        c += " },\n";
    }
    c += "};\n\nvoid ui_theme_screen(lv_obj_t * (*create)(void))\n{\n    cur_create = create;\n}\n\n";
    c += "void ui_set_color_theme(ui_theme_t theme)\n{\n    if ((unsigned)theme >= UI_THEME_COUNT || theme == ui_color_theme) return;\n    ui_color_theme = theme;\n";
    if (!d.styles.empty()) c += "    ui_styles_refresh();\n";
    c += "    if (cur_create) lv_screen_load_anim(cur_create(), LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);\n}\n";
    return {"ui_colors.c", c};
}

// ui_colors.h: 팔레트(색 테마가 있으면 지금 테마의 값)
static GenFile colorsFile(const Document& d, const std::string& stamp) {
    char b[512];
    const bool themes = themesOn(d);
    std::string ch = "/**\n * ui_colors.h — Higenis Studio에서 내보냄 " + stamp + " · 도면 " + cmt(d.project) + "\n *\n * 팔레트: lv_color_hex(UI_COLOR_이름)\n";
    if (themes) ch += " * 색 테마: ui_set_color_theme(" + themeIdents(d)[1] + ");  지금 화면을 그 색으로 다시 만든다(변수 값은 그대로)\n";
    ch += " */\n#ifndef UI_COLORS_H\n#define UI_COLORS_H\n\n";
    if (themes) {
        const std::vector<std::string> ids = themeIdents(d);
        ch += "#include \"lvgl.h\"\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\ntypedef enum {\n";
        for (size_t t = 0; t < ids.size(); t++) ch += "    " + ids[t] + ", /* " + cmt(d.themes[t]) + " */\n";
        ch += "    UI_THEME_COUNT\n} ui_theme_t;\n\n";
        ch += "extern ui_theme_t ui_color_theme;\nextern const uint32_t ui_theme_colors[UI_THEME_COUNT][" + std::to_string(d.colors.size()) + "];\n";
        ch += "void ui_set_color_theme(ui_theme_t theme);\nvoid ui_theme_screen(lv_obj_t * (*create)(void)); /* 화면 만드는 함수가 부른다 */\n\n";
        ch += "#ifdef __cplusplus\n}\n#endif\n\n";
        std::set<std::string> seen;
        for (size_t k = 0; k < d.colors.size(); k++) {
            const std::string n = colorName(d.colors[k]);
            if (!seen.insert(n).second) continue;
            snprintf(b, sizeof b, "#define %-24s (ui_theme_colors[ui_color_theme][%d])\n", n.c_str(), (int)k);
            ch += b;
        }
        ch += "\n#endif\n";
        return {"ui_colors.h", ch};
    }
    std::set<std::string> seen;
    for (auto& pc : d.colors) {
        const std::string n = colorName(pc);
        if (!seen.insert(n).second) continue;
        snprintf(b, sizeof b, "#define %-24s 0x%06X\n", n.c_str(), pc.rgb & 0xFFFFFF);
        ch += b;
    }
    ch += "\n#endif\n";
    return {"ui_colors.h", ch};
}

// ui_vars.c / ui_vars.h: 변수(LVGL subject)
static void varsFiles(const Document& d, const std::string& stamp, std::vector<GenFile>& files) {
    char b[512];
    std::string vh, vc;
    vh += "/**\n * ui_vars.h — Higenis Studio에서 내보냄 " + stamp + " · 도면 " + cmt(d.project) + "\n *\n";
    bool anyFloat = false, anyString = false;
    for (auto& v : d.vars) { anyFloat = anyFloat || v.kind == VK_FLOAT; anyString = anyString || v.kind == VK_STRING; }
    vh += " * 변수(LVGL subject). 펌웨어에서 값을 바꾸면 바인딩한 위젯이 따라 바뀐다\n";
    vh += " *   lv_subject_set_int(&subj_x, 25);          정수·논리변수(0, 1)\n";
    if (anyFloat) vh += " *   lv_subject_set_float(&subj_x, 23.5f);     실수\n";
    if (anyString) vh += " *   UI_SET_STRING(&subj_x, \"글\");            문자열\n";
    vh += " *   int32_t v = lv_subject_get_int(&subj_x);\n";
    vh += std::string(" * LVGL 9.4 이상, lv_conf.h: LV_USE_OBSERVER 1") + (anyFloat ? ", LV_USE_FLOAT 1(실수 변수)" : "") + "\n */\n";
    vh += "#ifndef UI_VARS_H\n#define UI_VARS_H\n\n#include \"lvgl.h\"\n\n";
    vh += "#if LVGL_VERSION_MAJOR < 9 || (LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 4)\n#error \"Higenis Studio: variables (lv_subject) need LVGL 9.4 or later\"\n#endif\n";
    vh += "#if !LV_USE_OBSERVER\n#error \"Higenis Studio: variables need LV_USE_OBSERVER 1 in lv_conf.h\"\n#endif\n";
    if (anyFloat) vh += "#if !LV_USE_FLOAT\n#error \"Higenis Studio: float variables need LV_USE_FLOAT 1 in lv_conf.h\"\n#endif\n";
    if (anyString)   // 9.5에서 이름이 바뀌었다
        vh += "\n/* 문자열 변수에 글을 넣는다 */\n#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 5\n#define UI_SET_STRING lv_subject_copy_string\n#else\n#define UI_SET_STRING lv_subject_set_string\n#endif\n";
    vh += "\n";
    vh += "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
    for (auto& v : d.vars) {
        switch (v.kind) {
        case VK_FLOAT: snprintf(b, sizeof b, " /* 실수 · 처음 %g · %g..%g */\n", v.finit, std::min(v.fmin, v.fmax), std::max(v.fmin, v.fmax)); break;
        case VK_BOOL: snprintf(b, sizeof b, " /* 논리변수 · 처음 %d */\n", v.init ? 1 : 0); break;
        case VK_STRING: snprintf(b, sizeof b, " /* 문자열 · %d바이트 */\n", std::max(2, v.len)); break;
        case VK_COLOR: snprintf(b, sizeof b, " /* 색 · 처음 0x%06X */\n", v.init & 0xFFFFFF); break;
        default: snprintf(b, sizeof b, " /* 처음 %d · %d..%d */\n", v.init, std::min(v.minv, v.maxv), std::max(v.minv, v.maxv)); break;
        }
        vh += "extern lv_subject_t " + varIdent(v.name) + ";" + b;
    }
    vh += "\nvoid ui_vars_init(void);\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
    vc += "/* ui_vars.c — Higenis Studio에서 내보냄 " + stamp + " */\n#include \"ui_vars.h\"\n\n";
    for (auto& v : d.vars) {
        vc += "lv_subject_t " + varIdent(v.name) + ";\n";
        if (v.kind == VK_STRING) {   // 지금 글과 이전 글을 담을 곳
            const std::string n = std::to_string(std::max(2, v.len));
            vc += "static char " + varIdent(v.name) + "_buf[" + n + "], " + varIdent(v.name) + "_prev[" + n + "];\n";
        }
    }
    auto cfloat = [](double x) {
        char t[48];
        snprintf(t, sizeof t, "%.9g", x);
        std::string s = t;
        if (s.find_first_of(".en") == std::string::npos) s += ".0";
        return s + "f";
    };
    vc += "\nvoid ui_vars_init(void)\n{\n";
    for (auto& v : d.vars) {
        const std::string sv = "&" + varIdent(v.name);
        switch (v.kind) {
        case VK_FLOAT: {
            const double lo = std::min(v.fmin, v.fmax), hi = std::max(v.fmin, v.fmax);
            vc += "    lv_subject_init_float(" + sv + ", " + cfloat(std::clamp(v.finit, lo, hi)) + ");\n";
            vc += "    lv_subject_set_min_value_float(" + sv + ", " + cfloat(lo) + ");\n";
            vc += "    lv_subject_set_max_value_float(" + sv + ", " + cfloat(hi) + ");\n";
            break;
        }
        case VK_STRING: {
            const std::string bn = varIdent(v.name);
            std::string init = unescNl(v.sinit);
            if ((int)init.size() > std::max(2, v.len) - 1) init.resize(std::max(2, v.len) - 1);   // 버퍼에 들어가게
            vc += "    lv_subject_init_string(" + sv + ", " + bn + "_buf, " + bn + "_prev, sizeof(" + bn + "_buf), " + cstr(init) + ");\n";
            break;
        }
        case VK_COLOR: snprintf(b, sizeof b, "    lv_subject_init_color(%s, lv_color_hex(0x%06X));\n", sv.c_str(), v.init & 0xFFFFFF); vc += b; break;
        default: {
            const int lo = v.kind == VK_BOOL ? 0 : std::min(v.minv, v.maxv), hi = v.kind == VK_BOOL ? 1 : std::max(v.minv, v.maxv);
            vc += "    lv_subject_init_int(" + sv + ", " + std::to_string(std::clamp(v.init, lo, hi)) + ");\n";
            vc += "    lv_subject_set_min_value_int(" + sv + ", " + std::to_string(lo) + ");\n";
            vc += "    lv_subject_set_max_value_int(" + sv + ", " + std::to_string(hi) + ");\n";
            break;
        }
        }
    }
    vc += "}\n";
    files.push_back({"ui_vars.c", vc});
    files.push_back({"ui_vars.h", vh});
}

// ui_styles.c / ui_styles.h: 공유 스타일. 파트·상태마다 lv_style_t 하나, 물려받는 스타일을 먼저 붙인다
static void stylesFiles(const Document& d, const std::string& stamp, bool& usesWg, std::vector<GenFile>& files) {
    std::string h, c, body, decl;
    h += "/**\n * ui_styles.h — Higenis Studio에서 내보냄 " + stamp + " · 도면 " + cmt(d.project) + "\n *\n";
    h += " * 공유 스타일(lv_style_t). 여러 위젯이 같은 스타일을 함께 쓰고, 실행 중에 붙이거나 뗄 수 있다\n";
    h += " *   ui_style_add_" + d.styles[0].name + "(obj);     ui_style_remove_" + d.styles[0].name + "(obj);\n */\n";
    h += "#ifndef UI_STYLES_H\n#define UI_STYLES_H\n\n#include \"lvgl.h\"\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
    std::vector<std::string> images;
    bool wg = false;
    std::string refresh;
    for (const SharedStyle& s : d.styles) {
        const std::string n = s.name;
        const SharedStyle* par = s.parent.empty() ? nullptr : findStyle(d, s.parent);
        h += "void ui_style_add_" + n + "(lv_obj_t * obj);" + (par ? "   /* " + par->name + "을(를) 물려받는다 */" : std::string()) + "\n";
        h += "void ui_style_remove_" + n + "(lv_obj_t * obj);\n";
        std::vector<std::pair<int, int>> sels;   // 파트·상태
        for (const auto& i : s.v.items) {
            const std::pair<int, int> ps{StyleSet::partOf(i.key), StyleSet::stateOf(i.key)};
            if (std::find(sels.begin(), sels.end(), ps) == sels.end()) sels.push_back(ps);
        }
        const size_t cnt = std::max<size_t>(1, sels.size());
        body += "\n/* " + n + (par ? " · " + par->name + "을(를) 물려받음" : std::string()) + " */\n";
        body += "static lv_style_t " + n + "_st[" + std::to_string(cnt) + "];\nstatic bool " + n + "_ready;\n\n";
        body += "static void " + n + "_init(void)\n{\n    if (" + n + "_ready) return;\n    " + n + "_ready = true;\n";
        body += "    for (int i = 0; i < " + std::to_string(cnt) + "; i++) lv_style_init(&" + n + "_st[i]);\n";
        for (size_t k = 0; k < sels.size(); k++)
            for (const auto& i : s.v.items) {
                if (StyleSet::partOf(i.key) != sels[k].first || StyleSet::stateOf(i.key) != sels[k].second) continue;
                const int p = StyleSet::propOf(i.key);
                if (p == SP_TRANSITION) wg = true;
                for (const auto& [name, val] : styleCalls(d, p, i, images))
                    body += "    lv_style_set_" + name + "(&" + n + "_st[" + std::to_string(k) + "], " + val + ");\n";
            }
        body += "}\n\nvoid ui_style_add_" + n + "(lv_obj_t * obj)\n{\n";
        if (par) body += "    ui_style_add_" + par->name + "(obj);\n";
        body += "    " + n + "_init();\n";
        for (size_t k = 0; k < sels.size(); k++) body += "    lv_obj_add_style(obj, &" + n + "_st[" + std::to_string(k) + "], " + styleSel(sels[k].first, sels[k].second) + ");\n";
        body += "}\n\nvoid ui_style_remove_" + n + "(lv_obj_t * obj)\n{\n";
        for (size_t k = 0; k < sels.size(); k++) body += "    lv_obj_remove_style(obj, &" + n + "_st[" + std::to_string(k) + "], " + styleSel(sels[k].first, sels[k].second) + ");\n";
        if (par) body += "    ui_style_remove_" + par->name + "(obj);\n";
        body += "}\n";
        refresh += "    if (" + n + "_ready) {\n        for (int i = 0; i < " + std::to_string(cnt) + "; i++) lv_style_reset(&" + n + "_st[i]);\n        " + n + "_ready = false;\n        " + n + "_init();\n    }\n";
    }
    h += "void ui_styles_refresh(void);   /* 색 테마를 바꾼 뒤: 값을 다시 넣고 위젯을 다시 그린다 */\n";
    h += "\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
    c += "/* ui_styles.c — Higenis Studio에서 내보냄 " + stamp + " */\n#include \"ui_styles.h\"\n";
    if (!d.colors.empty()) c += "#include \"ui_colors.h\"\n";
    if (wg) { c += "#include \"higenis_widgets.h\"\n"; usesWg = true; }
    for (const std::string& id : images) decl += "LV_IMAGE_DECLARE(" + id + ");\n";
    if (!decl.empty()) c += "\n" + decl;
    c += body;
    c += "\nvoid ui_styles_refresh(void)\n{\n" + refresh + "    lv_obj_report_style_change(NULL);\n}\n";
    files.push_back({"ui_styles.c", c});
    files.push_back({"ui_styles.h", h});
}

// 내보낸 파일을 용도별 폴더로 나눈다. 시트는 screens, 그림은 images, 글꼴은 fonts, 번역은 lang, 변수는 vars, 팔레트는 theme,
// 함께 나가는 도우미(higenis_*)는 runtime. 맨 위에는 ui.c와 ui.h만 둔다(sd는 카드에 그대로 복사하는 폴더라 그대로).
// #include "이름"은 그 파일 자리에서 본 상대 경로로 바꾸므로 따로 포함 경로를 더하지 않아도 컴파일된다
static const char* exportFolder(const std::string& name, const std::set<std::string>& sheets) {
    if (sheets.count(name)) return "screens";
    if (name == "ui.c" || name == "ui.h") return "";
    if (name.compare(0, 4, "img_") == 0) return "images";
    if (name.compare(0, 7, "ui_font") == 0) return "fonts";
    if (name.compare(0, 7, "ui_lang") == 0) return "lang";
    if (name.compare(0, 7, "ui_vars") == 0) return "vars";
    if (name.compare(0, 9, "ui_colors") == 0 || name.compare(0, 9, "ui_styles") == 0) return "theme";
    if (name.compare(0, 8, "higenis_") == 0) return "runtime";
    return "";
}

static void arrangeFolders(std::vector<GenFile>& files, const std::vector<std::string>& idents) {
    std::set<std::string> sheets;
    for (const std::string& n : idents) { sheets.insert(n + ".c"); sheets.insert(n + ".h"); }
    std::map<std::string, std::string> dirOf;   // 파일 이름 → 폴더
    for (const GenFile& f : files)
        if (f.name.find('/') == std::string::npos) dirOf[f.name] = exportFolder(f.name, sheets);
    for (GenFile& f : files) {
        if (f.binary || f.name.find('/') != std::string::npos) continue;
        const std::string from = dirOf[f.name];
        std::string& t = f.text;
        for (size_t p = 0; (p = t.find("#include \"", p)) != std::string::npos;) {
            const size_t a = p + 10, e = t.find('"', a);
            if (e == std::string::npos) break;
            const auto it = dirOf.find(t.substr(a, e - a));
            if (it == dirOf.end()) { p = e; continue; }
            const std::string& to = it->second;
            const std::string rel = to == from ? it->first : (from.empty() ? "" : "../") + (to.empty() ? "" : to + "/") + it->first;
            t.replace(a, e - a, rel);
            p = a + rel.size();
        }
        if (!from.empty()) f.name = from + "/" + f.name;
    }
}

std::vector<GenFile> generateCode(const Document& d, const std::string& rev) {
    struct DocScope { DocScope(const Document* x) { g_cgDoc = x; } ~DocScope() { g_cgDoc = nullptr; } } docScope(&d);
    DocGen g{d, fontgen::plan(d), screenIdents(d), todayStamp(), rev, d.langs.size() > 1, d.depth == 16 ? "RGB565" : "XRGB8888"};
    for (auto& [size, cps] : g.plan.sizes) { g.fonts.insert(size); (void)cps; }
    for (auto& [k, cps] : g.plan.faces) { g.fonts.insert(k.second); (void)cps; }
    std::vector<GenFile> files;
    for (size_t si = 0; si < d.screens.size(); si++) generateSheet(g, si, files);
    generateCommon(g, files);
    if (g.langs) langFiles(d, g.stamp, g.texts, files);
    if (!d.colors.empty()) files.push_back(colorsFile(d, g.stamp));
    if (themesOn(d)) files.push_back(themesSource(d, g.stamp));
    if (!d.vars.empty()) varsFiles(d, g.stamp, files);
    if (!d.styles.empty()) stylesFiles(d, g.stamp, g.usesWg, files);
    if (g.plan.any()) generateFont(d, g.plan, g.stamp, files);
    if (g.usesFx) {
        files.push_back({"higenis_fx.c", kHigenisFxC});
        files.push_back({"higenis_fx.h", kHigenisFxH});
    }
    if (g.usesLogic) {
        files.push_back({"higenis_logic.c", kHigenisLgC});
        files.push_back({"higenis_logic.h", kHigenisLgH});
    }
    if (g.usesWg) {
        files.push_back({"higenis_widgets.c", kHigenisWgC});
        files.push_back({"higenis_widgets.h", kHigenisWgH});
    }
    generateImages(d, g.stamp, files);
    files.insert(files.begin(), uiSource(d, g.idents));
    files.insert(files.begin(), uiHeader(g));
    arrangeFolders(files, g.idents);
    return files;
}
