// LVGL 호스트: 도면의 글꼴과 그림을 LVGL 글꼴·그림으로 (내보내는 것과 같은 데이터)
#include "lvhost_in.h"
#include "fontface.h"
#include "image.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace lvhost {

namespace {
// 크기별 한글 글꼴. 주소가 바뀌지 않도록 고정 배열에 두고 내용만 갈아 끼운다
struct KrFont {
    std::vector<uint32_t> cps;
    std::vector<uint8_t> bitmap;
    std::vector<lv_font_fmt_txt_glyph_dsc_t> dsc;
    std::vector<uint16_t> list;
    lv_font_fmt_txt_cmap_t cmap = {};
    lv_font_fmt_txt_dsc_t fdsc = {};
    lv_font_t kr = {}, ui = {};
    bool on = false;
    std::shared_ptr<const FontAsset> face;
} g_kr[12];
std::map<std::pair<int, int>, std::unique_ptr<KrFont>> g_faces;   // (글꼴 번호, 크기)

const lv_font_t* builtinFont(int size) {
    switch (size) {
    case 10: return &lv_font_montserrat_10;
    case 12: return &lv_font_montserrat_12;
    case 16: return &lv_font_montserrat_16;
    case 18: return &lv_font_montserrat_18;
    case 20: return &lv_font_montserrat_20;
    case 22: return &lv_font_montserrat_22;
    case 24: return &lv_font_montserrat_24;
    case 26: return &lv_font_montserrat_26;
    case 28: return &lv_font_montserrat_28;
    case 36: return &lv_font_montserrat_36;
    case 48: return &lv_font_montserrat_48;
    default: return &lv_font_montserrat_14;
    }
}

// 글꼴 계획을 실제 LVGL 글꼴로. 내보내는 ui_font.c와 같은 구조다
template <class GlyphFn> void fillFont(KrFont& k, GlyphFn glyphOf, int lh, int bl) {
    k.bitmap.clear();
    k.dsc.assign(1, {});
    k.list.clear();
    for (uint32_t cp : k.cps) {
        const fontgen::Glyph& g = glyphOf(cp);
        lv_font_fmt_txt_glyph_dsc_t d = {};
        d.bitmap_index = (uint32_t)k.bitmap.size();
        d.adv_w = (uint32_t)g.adv16;
        d.box_w = (uint8_t)g.w;
        d.box_h = (uint8_t)g.h;
        d.ofs_x = (int8_t)g.ox;
        d.ofs_y = (int8_t)g.oy;
        k.dsc.push_back(d);
        k.list.push_back((uint16_t)(cp - k.cps.front()));
        k.bitmap.insert(k.bitmap.end(), g.bits.begin(), g.bits.end());
    }
    if (k.bitmap.empty()) k.bitmap.push_back(0);
    k.cmap = {};
    k.cmap.range_start = k.cps.front();
    k.cmap.range_length = (uint16_t)(k.cps.back() - k.cps.front() + 1);
    k.cmap.glyph_id_start = 1;
    k.cmap.unicode_list = k.list.data();
    k.cmap.list_length = (uint16_t)k.list.size();
    k.cmap.type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY;
    k.fdsc = {};
    k.fdsc.glyph_bitmap = k.bitmap.data();
    k.fdsc.glyph_dsc = k.dsc.data();
    k.fdsc.cmaps = &k.cmap;
    k.fdsc.cmap_num = 1;
    k.fdsc.bpp = 4;
    k.kr = {};
    k.kr.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt;
    k.kr.get_glyph_bitmap = lv_font_get_bitmap_fmt_txt;
    k.kr.line_height = lh;
    k.kr.base_line = bl;
    k.kr.static_bitmap = 1;
    k.kr.dsc = &k.fdsc;
}

// 도면의 그림을 LVGL 그림으로. 내보내는 C 배열과 같은 데이터다
struct HostImage {
    lv_image_dsc_t dsc = {};
    std::shared_ptr<const image::Variant> v;
    std::shared_ptr<const ImageAsset> a;
    int fit = 0, gen = 0;
    ImageFx fx;
    std::vector<uint32_t> big;   // 매끈하게 보기용
    int bw = 0, bh = 0;
};
std::vector<std::unique_ptr<HostImage>> g_images;
int g_gen = 0;
static_assert(LV_COLOR_FORMAT_RGB565 == 0x12 && LV_COLOR_FORMAT_RGB565A8 == 0x14 && LV_COLOR_FORMAT_XRGB8888 == 0x11 && LV_COLOR_FORMAT_ARGB8888 == 0x10, "색 형식 번호");
}  // namespace

const lv_font_t* fontFor(int size) {
    for (int i = 0; i < kFontSizeCount; i++)
        if (kFontSizes[i] == size && g_kr[i].on) return &g_kr[i].ui;
    return builtinFont(size);
}
int sizeOfFont(const lv_font_t* f) {
    for (int i = 0; i < kFontSizeCount; i++)
        if (builtinFont(kFontSizes[i]) == f || &g_kr[i].ui == f || &g_kr[i].kr == f) return kFontSizes[i];
    for (auto& [k, v] : g_faces) if (&v->kr == f) return k.second;
    return 14;
}
bool glyphSource(const lv_font_t* f, smooth::GlyphSource& out) {
    for (int i = 0; i < kFontSizeCount; i++) if (&g_kr[i].kr == f) { out.cps = &g_kr[i].cps; out.size = kFontSizes[i]; return true; }
    for (auto& [k, v] : g_faces) if (&v->kr == f) { out.cps = &v->cps; out.size = k.second; out.face = v->face.get(); return true; }
    return false;
}
const lv_font_t* fontFor(int size, int face) {
    auto it = g_faces.find({face, size});
    return it != g_faces.end() && it->second->on ? &it->second->kr : fontFor(size);
}

void applyFonts(const fontgen::Plan& pl, const Document& doc) {
    int lh, bl;
    for (int i = 0; i < kFontSizeCount; i++) {
        const int size = kFontSizes[i];
        KrFont& k = g_kr[i];
        auto it = pl.sizes.find(size);
        k.on = it != pl.sizes.end();
        if (!k.on || k.cps == it->second) continue;
        k.cps = it->second;
        fontgen::metrics(size, lh, bl);
        fillFont(k, [&](uint32_t cp) -> const fontgen::Glyph& { return fontgen::glyph(size, cp); }, lh, bl);
        k.ui = *builtinFont(size);    // 영문·숫자 배치는 그대로 두고
        k.ui.fallback = &k.kr;        // 없는 글자만 한글 글꼴에서
    }
    // 고른 글꼴. 거기에도 없는 글자는 위의 기본 글꼴로
    for (auto& [k, v] : g_faces) v->on = false;
    for (auto& [key, cps] : pl.faces) {
        const auto* f = fontface::find(doc, key.first);
        if (!f || cps.empty()) continue;
        auto& p = g_faces[key];
        if (!p) p = std::make_unique<KrFont>();
        p->on = true;
        if (p->face != *f || p->cps != cps) {
            p->face = *f;
            p->cps = cps;
            fontface::metrics(**f, key.second, lh, bl);
            fillFont(*p, [&](uint32_t cp) -> const fontgen::Glyph& { return fontface::glyph(**f, key.second, cp); }, lh, bl);
        }
        p->kr.fallback = fontFor(key.second);
    }
}

bool simHas(uint32_t cp) {
    if (fontgen::builtinHas(cp)) return true;
    for (const KrFont& k : g_kr) if (k.on && std::find(k.cps.begin(), k.cps.end(), cp) != k.cps.end()) return true;
    return false;
}

void beginImages() { g_gen++; }
void dropUnusedImages() {
    g_images.erase(std::remove_if(g_images.begin(), g_images.end(), [](const std::unique_ptr<HostImage>& h) { return h->gen < g_gen - 2; }), g_images.end());
}

const lv_image_dsc_t* hostImage(const Document& d, const Widget& w) {
    const auto* a = image::find(d, w.text);
    if (!a) return nullptr;
    int W, H;
    image::size(d, w, W, H);
    auto v = image::variant(*a, W, H, image::fit(w), d.depth, w.x2.img);
    for (auto& h : g_images) if (h->v == v) { h->gen = g_gen; return &h->dsc; }
    auto h = std::make_unique<HostImage>();
    h->v = v;
    h->a = *a;
    h->fit = image::fit(w);
    h->fx = w.x2.img;
    h->gen = g_gen;
    h->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    h->dsc.header.cf = (uint32_t)v->cf;
    h->dsc.header.w = (uint32_t)v->w;
    h->dsc.header.h = (uint32_t)v->h;
    h->dsc.header.stride = (uint32_t)v->stride;
    h->dsc.data_size = (uint32_t)v->data.size();
    h->dsc.data = v->data.data();
    g_images.push_back(std::move(h));
    return &g_images.back()->dsc;
}
// 화면 배율의 그림: 장치용으로 줄인 것이 아니라 원본에서 다시 만든다
const uint32_t* bigImage(const void* src, int W, int H) {
    for (auto& h : g_images) {
        if (&h->dsc != src) continue;
        if (h->bw != W || h->bh != H) {
            h->big = image::fitted(h->a, W, H, h->fit, (double)W / std::max(1, h->v->w), h->fx);
            h->bw = W;
            h->bh = H;
        }
        return h->big.data();
    }
    return nullptr;
}

}  // namespace lvhost
