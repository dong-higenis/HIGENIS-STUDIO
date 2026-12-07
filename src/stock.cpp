// 스톡 에셋 그리기: 픽셀마다 거리 함수로 모양을 계산해 겹친다(안티에일리어싱 포함).
// 생김새의 원칙: 도면과 계측기. 윤·금속 질감·빛 번짐 없이 평평한 면, 가는 선, 촘촘한 눈금, 강조색 하나
#include "stock.h"
#include "fonthint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace stock {
namespace {

const float PI = 3.14159265f;

struct V3 { float r, g, b; };
V3 hex(uint32_t c) { return {((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f}; }
V3 mix(V3 a, V3 b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
float sat(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
float smooth(float t) { t = sat(t); return t * t * (3 - 2 * t); }
float sstep(float a, float b, float x) { return smooth((x - a) / (b - a)); }
float hash(int x, int y) {   // 0..1, 띠가 지지 않게 섞는 잡음(종이결)
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.f;
}

// bg0·bg1 바탕, light 바탕 위의 선, accent 강조, ink 글자·눈금, bezelHi 굵은 테, bezelLo 가는 선, face0·face1 판
struct Theme {
    const char* name; const char* key; bool dark;
    uint32_t bg0, bg1, light, accent, ink, bezelHi, bezelLo, face0, face1;
};
const Theme kThemes[] = {
    {"블루프린트", "blueprint", true, 0x0A2046, 0x153B78, 0xCFE6FF, 0xFFB84D, 0xEAF3FF, 0xB4D4F7, 0x4674B4, 0x163E7C, 0x0E2C5C},
    {"페이퍼", "paper", false, 0xF7F3E9, 0xE8E1D0, 0x2A2926, 0xC8372D, 0x2A2926, 0x2A2926, 0xA39B8A, 0xFCF9F2, 0xEFE9DB},
    {"그래파이트", "graphite", true, 0x151516, 0x2B2A28, 0xF2EEE4, 0x6FE3B1, 0xECE8DE, 0xBDB8AC, 0x57534C, 0x2C2B29, 0x1B1B1B},
    {"미스트", "mist", false, 0xEFF3F0, 0xD6DFDB, 0x22302C, 0x0F8C7B, 0x22302C, 0x22302C, 0x9AABA5, 0xF8FBF9, 0xE3EBE7},
};
const int kThemeCount = (int)(sizeof kThemes / sizeof kThemes[0]);

struct KindInfo { const char* name; const char* key; int group; };
const KindInfo kKinds[KIND_COUNT] = {
    {"모눈", "grid", G_BACKGROUND}, {"등고선", "contour", G_BACKGROUND}, {"빗금", "hatch", G_BACKGROUND},
    {"도트", "dots", G_BACKGROUND}, {"방사 눈금", "radial", G_BACKGROUND}, {"무지", "plain", G_BACKGROUND},
    {"민무늬 판", "dial", G_GAUGE}, {"눈금 판", "dial_ticks", G_GAUGE}, {"호 판", "dial_arc", G_GAUGE},
    {"숫자 시계", "clock", G_CLOCK}, {"눈금 시계", "clock_ticks", G_CLOCK},
};

// 곱한 알파의 실수 캔버스
struct Canvas {
    int W, H;
    std::vector<float> p;
    Canvas(int w, int h) : W(w), H(h), p((size_t)w * h * 4, 0.f) {}
    void over(int x, int y, V3 c, float a) {
        if (a <= 0) return;
        a = sat(a);
        float* q = &p[((size_t)y * W + x) * 4];
        q[0] = c.r * a + q[0] * (1 - a);
        q[1] = c.g * a + q[1] * (1 - a);
        q[2] = c.b * a + q[2] * (1 - a);
        q[3] = a + q[3] * (1 - a);
    }
    std::vector<uint32_t> out(float grain) const {
        std::vector<uint32_t> o((size_t)W * H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const float* q = &p[((size_t)y * W + x) * 4];
                const float a = sat(q[3]);
                const float n = grain > 0 ? (hash(x, y) - 0.5f) * grain / 255.f : 0.f;
                auto ch = [&](float v) { return (uint32_t)std::lround(sat((a > 0 ? v / a : 0.f) + n) * 255.f); };
                o[(size_t)y * W + x] = ((uint32_t)std::lround(a * 255.f) << 24) | (ch(q[0]) << 16) | (ch(q[1]) << 8) | ch(q[2]);
            }
        return o;
    }
};

// ── 글자(시계 숫자) ──
std::vector<unsigned char> g_fontData;
fonthint::Font* g_font = nullptr;

void drawText(Canvas& cv, const char* s, float cx, float cy, float em, V3 col, float alpha) {
    if (!g_font) return;
    const float sc = fonthint::scaleForEm(g_font, em);
    float total = 0;
    for (const char* q = s; *q; q++) total += fonthint::advance(g_font, fonthint::glyphIndex(g_font, (uint32_t)*q)) * sc;
    float pen = cx - total * 0.5f;
    const float base = cy + em * 0.355f;   // 숫자 높이의 가운데가 cy에 오게
    for (const char* q = s; *q; q++) {
        const int gi = fonthint::glyphIndex(g_font, (uint32_t)*q);
        fonthint::Bitmap bm;
        fonthint::raster(g_font, gi, sc, 0, 0.f, pen - std::floor(pen), bm);
        const int x0 = (int)std::floor(pen) + bm.ox, y0 = (int)std::lround(base) + bm.oy;
        for (int j = 0; j < bm.h; j++)
            for (int i = 0; i < bm.w; i++) {
                const int x = x0 + i, y = y0 + j;
                if (x < 0 || y < 0 || x >= cv.W || y >= cv.H) continue;
                cv.over(x, y, col, bm.a[(size_t)j * bm.w + i] / 255.f * alpha);
            }
        pen += fonthint::advance(g_font, gi) * sc;
    }
}

// ── 배경: 바탕 그라데이션 위에 가는 선 무늬 ──
float field(float x, float y) {   // 부드러운 높낮이(등고선용)
    return std::sin(x * 2.1f + 0.7f) * std::cos(y * 1.7f - 0.4f) + 0.55f * std::sin(x * 1.3f - y * 2.6f + 1.9f) + 0.35f * std::cos(x * 3.7f + y * 1.1f + 0.3f);
}

std::vector<uint32_t> background(int kind, const Theme& T, int W, int H) {
    Canvas cv(W, H);
    const V3 b0 = hex(T.bg0), b1 = hex(T.bg1), li = hex(T.light), ac = hex(T.accent);
    const float ar = (float)W / H;
    const float k1 = T.dark ? 1.f : 0.9f;   // 밝은 바탕에서는 선을 조금 옅게
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const float fx = x + 0.5f, fy = y + 0.5f;
            const float u = fx / W, v = fy / H;
            const float ux = (u - 0.5f) * ar, vy = v - 0.5f;   // 높이를 1로 본 자리
            V3 c = mix(b1, b0, smooth(0.15f + 0.85f * std::hypot(ux / (ar * 0.62f), vy / 0.62f)));   // 가운데가 밝은 바탕
            const float edge = sat(1.15f - std::hypot(ux / (ar * 0.5f), vy / 0.5f));                 // 무늬는 가장자리로 갈수록 옅게
            float a = 0;        // 선의 진하기
            bool hot = false;   // 강조색 선
            switch (kind) {
            case BG_GRID: {     // 모눈: 가는 칸과 넷째마다 굵은 칸
                const float p = H / 24.f;
                auto lineD = [&](float t, float pitch) { const float m = std::fmod(t + pitch * 0.5f, pitch) - pitch * 0.5f; return std::fabs(m); };
                const float dm = std::min(lineD(fx - W * 0.5f + p * 400, p), lineD(fy - H * 0.5f + p * 400, p));
                const float dM = std::min(lineD(fx - W * 0.5f + p * 400, p * 4), lineD(fy - H * 0.5f + p * 400, p * 4));
                a = sat(0.75f - dm) * 0.10f + sat(1.0f - dM) * 0.20f;
                a *= 0.35f + 0.65f * edge;
                break;
            }
            case BG_CONTOUR: {  // 등고선: 다섯째마다 굵게
                const float sx = ux * 1.25f, sy = vy * 1.25f, e = 0.004f;
                const float f = field(sx, sy) * 5.5f;
                const float gx = (field(sx + e, sy) - field(sx - e, sy)) * 5.5f / (2 * e), gy = (field(sx, sy + e) - field(sx, sy - e)) * 5.5f / (2 * e);
                const float gr = std::hypot(gx, gy) * 1.25f / H + 1e-6f;   // 한 픽셀에 f가 바뀌는 양
                const float n = std::round(f), d = std::fabs(f - n) / gr;  // 가까운 선까지의 px
                const bool major = ((int)n % 5 + 5) % 5 == 0;
                a = sat((major ? 1.15f : 0.65f) - d) * (major ? 0.30f : 0.16f) * (0.3f + 0.7f * edge);
                break;
            }
            case BG_HATCH: {    // 빗금: 왼쪽 아래에서 오른쪽 위로 옅어지는 45° 선
                const float p = H / 34.f, t = (fx + fy) * 0.70710678f;
                const float d = std::fabs(std::fmod(t + p * 0.5f, p) - p * 0.5f);
                const float fall = smooth(sat(1.25f - (u * 0.9f + (1 - v) * 0.9f)));
                a = sat(0.7f - d) * 0.26f * fall;
                break;
            }
            case BG_DOTS: {     // 점 격자: 가운데로 갈수록 또렷하게
                const float p = H / 20.f;
                const float gx = std::fmod(fx - W * 0.5f + p * 400.5f, p) - p * 0.5f, gy = std::fmod(fy - H * 0.5f + p * 400.5f, p) - p * 0.5f;
                const float r = std::max(0.8f, p * 0.085f);
                a = sat(r - std::hypot(gx, gy) + 0.5f) * (0.10f + 0.34f * edge * edge);
                break;
            }
            case BG_RADIAL: {   // 왼쪽 아래 귀에서 퍼지는 각도기 눈금
                const float ox = -0.5f * ar + 0.06f, oy = 0.5f - 0.08f;
                const float dx = ux - ox, dy = vy - oy, d = std::hypot(dx, dy);
                const float sp = 0.16f, kq = d / sp;
                const float ringD = std::fabs(kq - std::round(kq)) * sp * H;
                const bool ringOk = std::round(kq) >= 1;
                float ang = std::atan2(-dy, dx) * 180.f / PI;                  // 0° 오른쪽, 90° 위
                const float st = 5.f, ka = ang / st, tickD = std::fabs(ka - std::round(ka)) * st * PI / 180.f * d * H;
                const bool mj = ((int)std::round(ka) % 3 + 3) % 3 == 0;
                const float fr = kq - std::floor(kq);                         // 원 사이에서의 자리
                const float tick = sat(0.65f - tickD) * (fr < (mj ? 0.34f : 0.16f) && kq >= 1 ? 1.f : 0.f);
                const float fade = sat(1.5f - d / 1.05f);
                a = ((ringOk ? sat(0.75f - ringD) * 0.22f : 0.f) + tick * (mj ? 0.30f : 0.16f)) * fade;
                hot = ringOk && std::round(kq) == 3 && sat(0.75f - ringD) > 0 && ang > 20 && ang < 62;   // 한 구간만 강조색
                if (hot) a = sat(1.1f - ringD) * 0.9f * fade;
                break;
            }
            default: break;     // BG_PLAIN: 바탕과 종이결만
            }
            c = mix(c, hot ? ac : li, sat(a * k1 * 1.45f));
            cv.over(x, y, c, 1.f);
        }
    return cv.out(T.dark ? 2.2f : 3.0f);
}

// ── 게이지 판·시계 판: 평평한 판, 가는 테 두 줄, 바깥 색인 눈금, 위쪽 기준 표시 ──
std::vector<uint32_t> dial(int kind, const Theme& T, int S) {
    Canvas cv(S, S);
    const V3 ring = hex(T.bezelHi), thin = hex(T.bezelLo), f0 = hex(T.face0), f1 = hex(T.face1), ink = hex(T.ink), ac = hex(T.accent), black{0, 0, 0};
    const float cx = S * 0.5f, cy = S * kDialCy, R = S * kDialR;
    const bool clock = kind == CLOCK_NUM || kind == CLOCK_TICKS;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            const float rp = std::hypot(dx, dy), r = rp / R;
            // 바닥 그림자: 옅고 좁게
            const float rs = std::hypot(dx, dy - R * 0.025f) / R;
            cv.over(x, y, black, sstep(1.055f, 0.97f, rs) * (T.dark ? 0.34f : 0.16f));
            if (r > 1.02f) continue;
            const float ang = std::atan2(dy, dx);   // 오른쪽 0, 시계 방향
            // 색인 고리(바깥 띠)
            cv.over(x, y, f1, sat((1.f - r) * R + 0.5f));
            {   // 3°마다 가는 눈금, 30°마다 긴 눈금
                float a = ang + PI * 0.5f;
                if (a < 0) a += 2 * PI;
                const float step = 2 * PI / 120, k = a / step;
                const int ki = (int)std::lround(k) % 120;
                const bool mj = ki % 10 == 0;
                const float dA = std::fabs(k - std::round(k)) * step * rp;
                const float r0 = mj ? 0.918f : 0.936f, r1 = mj ? 0.984f : 0.966f;
                cv.over(x, y, thin, sat(R * (mj ? 0.006f : 0.0042f) - dA + 0.5f) * sat((r - r0) * R + 0.5f) * sat((r1 - r) * R + 0.5f) * (mj ? 1.f : 0.8f));
            }
            // 위쪽 기준 표시: 안쪽을 향한 강조색 세모
            {
                const float ty = -dy / R, tx = std::fabs(dx) / R;   // 위가 +
                const float h0 = 0.905f, h1 = 0.995f;               // 세모의 꼭짓점(안쪽)과 밑변(바깥)
                if (ty > h0 - 0.01f && ty < h1 + 0.01f) {
                    const float half = (ty - h0) / (h1 - h0) * 0.040f;
                    cv.over(x, y, ac, sat((half - tx) * R + 0.5f) * sat((h1 - ty) * R + 0.5f) * sat((ty - h0) * R + 0.5f));
                }
            }
            // 바깥 가는 테와 안쪽 굵은 테
            cv.over(x, y, thin, sat(R * 0.006f - std::fabs(r - 0.994f) * R + 0.5f));
            cv.over(x, y, ring, sat(R * 0.011f - std::fabs(r - 0.895f) * R + 0.5f));
            // 판: 평평하게, 가장자리만 살짝 어둡게
            const float rF = 0.884f, aF = sat((rF - r) * R + 0.5f);
            if (aF <= 0) continue;
            cv.over(x, y, mix(f0, f1, sstep(0.25f, 1.0f, r / rF) * 0.85f), aF);
            if (kind == DIAL_ARC) {   // (견본용) 135°~405°의 호
                float a = ang < PI * 0.5f ? ang + 2 * PI : ang;
                const float a0 = PI * 0.75f, a1 = PI * 2.25f, av = a0 + (a1 - a0) * 0.68f, rr = kDialArc, wd = 0.036f;
                const float dr = std::fabs(r - rr) * R;
                if (a >= a0 && a <= a1) cv.over(x, y, ink, sat(wd * R - dr + 0.5f) * 0.16f * aF);
                if (a >= a0 && a <= av) cv.over(x, y, ac, sat(wd * R - dr + 0.5f) * aF);
            }
            if (kind == DIAL_TICKS || clock) {
                const bool num = kind == CLOCK_NUM;
                const int n = clock ? 60 : 50, major = 5;
                const float span = clock ? 2 * PI : PI * 1.5f, start = clock ? -PI * 0.5f : PI * 0.75f;
                float a = ang - start;
                while (a < 0) a += 2 * PI;
                while (a >= 2 * PI) a -= 2 * PI;
                const float step = span / n;
                if (a > 2 * PI - step * 0.5f) a -= 2 * PI;   // 첫 눈금의 왼쪽 반
                const float k = a / step;
                const int ki = (int)std::lround(k);
                if (clock || (ki >= 0 && ki <= n)) {
                    const bool mj = ki % major == 0;
                    const float dA = std::fabs(k - ki) * step * rp;
                    const float r1 = 0.835f, r0 = r1 - (mj ? (num ? 0.075f : 0.115f) : 0.045f);
                    const float w = R * (mj ? 0.010f : 0.0058f);
                    const float cov = sat(w - dA + 0.5f) * sat((r - r0) * R + 0.5f) * sat((r1 - r) * R + 0.5f);
                    const bool hot = !clock && ki >= 40;   // 게이지의 끝 구간은 강조색
                    cv.over(x, y, hot ? ac : ink, cov * (mj ? 1.f : 0.6f) * aF);
                }
            } else if (kind == DIAL_PLAIN) {   // 가운데의 가는 동심선
                cv.over(x, y, thin, sat(R * 0.004f - std::fabs(r - 0.60f) * R + 0.5f) * 0.55f * aF);
            }
        }
    if (kind == CLOCK_NUM)
        for (int h = 3; h <= 12; h += 3) {   // 12 · 3 · 6 · 9만
            const float a = -PI * 0.5f + h * PI / 6;
            char b[4];
            snprintf(b, sizeof b, "%d", h);
            drawText(cv, b, cx + std::cos(a) * R * 0.60f, cy + std::sin(a) * R * 0.60f, R * 0.20f, ink, 1.f);
        }
    return cv.out(0.f);
}

// ── 바늘: 오른쪽을 향한 그림(LVGL의 이미지 바늘 규칙). 회전축은 (W·pivot, H/2) ──
std::vector<uint32_t> needleImage(int kind, const Theme& T, int W, int H) {
    Canvas cv(W, H);
    const V3 ink = hex(T.ink), ac = hex(T.accent), face = hex(T.face0);
    const float cy = H * 0.5f, px0 = W * needlePivot(kind);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const float fx = x + 0.5f, fy = std::fabs(y + 0.5f - cy);
            const float t = (fx - px0) / (W - px0);   // 축에서 끝까지 0..1
            float a = 0;
            V3 c = ink;
            if (kind == N_GAUGE) {          // 끝으로 갈수록 가늘어지는 강조색 바늘과 짧은 꼬리
                const float half = t >= 0 ? H * (0.17f - 0.14f * t) : H * 0.17f;
                a = sat(half - fy + 0.5f) * sat(W - 1.f - fx + 0.5f) * sat(fx - 1.f + 0.5f);
                c = ac;
            } else if (kind == N_SECOND) {  // 가는 초침(강조색)
                a = sat(H * 0.10f - fy + 0.5f) * sat(W - 1.f - fx + 0.5f) * sat(fx - 1.f + 0.5f);
                c = ac;
            } else {                        // 시침·분침: 끝이 둥근 막대
                const float half = H * (kind == N_HOUR ? 0.30f : 0.22f);
                const float ex = W - half - 1.f, sx = half + 1.f;
                const float d = fx > ex ? std::hypot(fx - ex, fy) : fx < sx ? std::hypot(sx - fx, fy) : fy;
                a = sat(half - d + 0.5f);
            }
            cv.over(x, y, c, a);
            // 축: 같은 색 원에 판 색 점
            const float dc = std::hypot(fx - px0, y + 0.5f - cy), rc = H * 0.44f;
            cv.over(x, y, c, sat(rc - dc + 0.5f));
            cv.over(x, y, face, sat(rc * 0.42f - dc + 0.5f));
        }
    return cv.out(0.f);
}

// ── 아이콘: 24 격자의 선 그림(굵기 2, 끝이 둥글다) ──
struct Prim { char t; float a, b, c, d, e; };   // L 선 x1 y1 x2 y2 · C 원 테 cx cy r · D 찬 원 · A 호 cx cy r 시작° 끝°(시계 방향) · R 둥근 상자 테 x y w h r · F 찬 상자
struct Icon { const char* name; const char* key; std::vector<Prim> p; };
const std::vector<Icon>& icons() {
    static const std::vector<Icon> v = {
        {"홈", "home", {{'L', 3, 11, 12, 3}, {'L', 12, 3, 21, 11}, {'L', 5, 10, 5, 20}, {'L', 5, 20, 19, 20}, {'L', 19, 20, 19, 10}, {'L', 10, 20, 10, 14}, {'L', 10, 14, 14, 14}, {'L', 14, 14, 14, 20}}},
        {"전원", "power", {{'A', 12, 13, 8, 300, 600}, {'L', 12, 3, 12, 12}}},
        {"설정", "tune", {{'L', 4, 7, 6.5f, 7}, {'L', 11.5f, 7, 20, 7}, {'C', 9, 7, 2.5f}, {'L', 4, 17, 12.5f, 17}, {'L', 17.5f, 17, 20, 17}, {'C', 15, 17, 2.5f}}},
        {"와이파이", "wifi", {{'A', 12, 19, 5, 225, 315}, {'A', 12, 19, 9.5f, 225, 315}, {'A', 12, 19, 14, 225, 315}, {'D', 12, 19, 1.5f}}},
        {"블루투스", "bluetooth", {{'L', 7, 7, 17, 17}, {'L', 17, 17, 12, 22}, {'L', 12, 22, 12, 2}, {'L', 12, 2, 17, 7}, {'L', 17, 7, 7, 17}}},
        {"배터리", "battery", {{'R', 2, 7, 17, 10, 2}, {'F', 20.5f, 10, 1.6f, 4, 0.6f}, {'F', 4.5f, 9.5f, 8, 5, 0.6f}}},
        {"전기", "bolt", {{'L', 13, 2, 5, 13}, {'L', 5, 13, 12, 13}, {'L', 12, 13, 11, 22}, {'L', 11, 22, 19, 10}, {'L', 19, 10, 12, 10}, {'L', 12, 10, 13, 2}}},
        {"온도", "thermometer", {{'R', 9.5f, 2, 5, 14, 2.5f}, {'C', 12, 18, 4}, {'D', 12, 18, 1.8f}, {'L', 12, 9, 12, 17}}},
        {"물방울", "droplet", {{'L', 12, 3, 6.6f, 12}, {'L', 12, 3, 17.4f, 12}, {'A', 12, 14.5f, 6, -25, 205}}},
        {"해", "sun", {{'C', 12, 12, 4}, {'L', 12, 2, 12, 4}, {'L', 12, 20, 12, 22}, {'L', 2, 12, 4, 12}, {'L', 20, 12, 22, 12}, {'L', 4.9f, 4.9f, 6.3f, 6.3f}, {'L', 17.7f, 17.7f, 19.1f, 19.1f}, {'L', 4.9f, 19.1f, 6.3f, 17.7f}, {'L', 17.7f, 6.3f, 19.1f, 4.9f}}},
        {"전구", "bulb", {{'A', 12, 10, 6, 120, 420}, {'L', 9, 15.2f, 9, 18}, {'L', 15, 15.2f, 15, 18}, {'L', 9, 18, 15, 18}, {'L', 10, 21, 14, 21}}},
        {"잠금", "lock", {{'R', 5, 11, 14, 10, 2}, {'A', 12, 8, 4, 180, 360}, {'L', 8, 8, 8, 11}, {'L', 16, 8, 16, 11}, {'D', 12, 16, 1.5f}}},
        {"알림", "bell", {{'A', 12, 10, 6, 180, 360}, {'L', 6, 10, 6, 16}, {'L', 18, 10, 18, 16}, {'L', 6, 16, 4, 19}, {'L', 18, 16, 20, 19}, {'L', 4, 19, 20, 19}, {'A', 12, 19.5f, 2.2f, 20, 160}}},
        {"재생", "play", {{'L', 8, 5, 19, 12}, {'L', 19, 12, 8, 19}, {'L', 8, 19, 8, 5}}},
        {"일시 정지", "pause", {{'R', 6, 5, 4, 14, 1}, {'R', 14, 5, 4, 14, 1}}},
        {"정지", "stop", {{'R', 6, 6, 12, 12, 2}}},
        {"더하기", "plus", {{'L', 12, 5, 12, 19}, {'L', 5, 12, 19, 12}}},
        {"빼기", "minus", {{'L', 5, 12, 19, 12}}},
        {"확인", "check", {{'L', 5, 12.5f, 10, 17.5f}, {'L', 10, 17.5f, 19, 7}}},
        {"닫기", "close", {{'L', 6, 6, 18, 18}, {'L', 18, 6, 6, 18}}},
        {"위", "up", {{'L', 12, 20, 12, 4}, {'L', 5, 11, 12, 4}, {'L', 19, 11, 12, 4}}},
        {"아래", "down", {{'L', 12, 4, 12, 20}, {'L', 5, 13, 12, 20}, {'L', 19, 13, 12, 20}}},
        {"왼쪽", "left", {{'L', 20, 12, 4, 12}, {'L', 11, 5, 4, 12}, {'L', 11, 19, 4, 12}}},
        {"오른쪽", "right", {{'L', 4, 12, 20, 12}, {'L', 13, 5, 20, 12}, {'L', 13, 19, 20, 12}}},
        {"사용자", "user", {{'C', 12, 8, 4}, {'A', 12, 21, 8, 180, 360}}},
        {"하트", "heart", {{'A', 8, 9, 4.3f, 135, 360}, {'A', 16, 9, 4.3f, 180, 405}, {'L', 4.96f, 12.04f, 12, 20}, {'L', 19.04f, 12.04f, 12, 20}}},
        {"시계", "clock", {{'C', 12, 12, 9}, {'L', 12, 7, 12, 12}, {'L', 12, 12, 15.5f, 14}}},
        {"달력", "calendar", {{'R', 4, 5, 16, 15, 2}, {'L', 4, 10, 20, 10}, {'L', 8, 3, 8, 7}, {'L', 16, 3, 16, 7}}},
        {"검색", "search", {{'C', 10.5f, 10.5f, 6}, {'L', 15, 15, 20, 20}}},
        {"메뉴", "menu", {{'L', 4, 7, 20, 7}, {'L', 4, 12, 20, 12}, {'L', 4, 17, 20, 17}}},
        {"주의", "warning", {{'L', 12, 3, 22, 20}, {'L', 22, 20, 2, 20}, {'L', 2, 20, 12, 3}, {'L', 12, 9, 12, 14}, {'D', 12, 17, 1.3f}}},
        {"정보", "info", {{'C', 12, 12, 9}, {'L', 12, 11, 12, 17}, {'D', 12, 7.5f, 1.3f}}},
        {"음량", "volume", {{'L', 4, 9, 8, 9}, {'L', 8, 9, 13, 5}, {'L', 13, 5, 13, 19}, {'L', 13, 19, 8, 15}, {'L', 8, 15, 4, 15}, {'L', 4, 15, 4, 9}, {'A', 14, 12, 3.5f, -55, 55}, {'A', 14, 12, 7, -50, 50}}},
        {"눈꽃", "snow", {{'L', 12, 3, 12, 21}, {'L', 4.2f, 7.5f, 19.8f, 16.5f}, {'L', 4.2f, 16.5f, 19.8f, 7.5f}, {'L', 9.5f, 4.5f, 12, 7}, {'L', 14.5f, 4.5f, 12, 7}, {'L', 9.5f, 19.5f, 12, 17}, {'L', 14.5f, 19.5f, 12, 17}}},
        {"신호", "signal", {{'L', 5, 19, 5, 16}, {'L', 10, 19, 10, 12}, {'L', 15, 19, 15, 8}, {'L', 20, 19, 20, 4}}},
        {"휴지통", "trash", {{'L', 4, 7, 20, 7}, {'L', 9, 7, 9, 4}, {'L', 9, 4, 15, 4}, {'L', 15, 4, 15, 7}, {'L', 6, 7, 7, 20}, {'L', 7, 20, 17, 20}, {'L', 17, 20, 18, 7}, {'L', 10, 11, 10, 16}, {'L', 14, 11, 14, 16}}},
        {"편집", "edit", {{'L', 4, 20, 4, 16}, {'L', 4, 16, 15, 5}, {'L', 15, 5, 19, 9}, {'L', 19, 9, 8, 20}, {'L', 8, 20, 4, 20}, {'L', 13, 7, 17, 11}}},
        {"별", "star", {{'L', 12, 3, 14.35f, 9.26f}, {'L', 14.35f, 9.26f, 21.04f, 9.56f}, {'L', 21.04f, 9.56f, 15.8f, 13.74f}, {'L', 15.8f, 13.74f, 17.58f, 20.19f}, {'L', 17.58f, 20.19f, 12, 16.5f},
                        {'L', 12, 16.5f, 6.42f, 20.19f}, {'L', 6.42f, 20.19f, 8.2f, 13.74f}, {'L', 8.2f, 13.74f, 2.96f, 9.56f}, {'L', 2.96f, 9.56f, 9.65f, 9.26f}, {'L', 9.65f, 9.26f, 12, 3}}},
        {"카메라", "camera", {{'R', 3, 7, 18, 13, 2.5f}, {'C', 12, 13.5f, 4}, {'L', 8, 7, 9.5f, 4.5f}, {'L', 9.5f, 4.5f, 14.5f, 4.5f}, {'L', 14.5f, 4.5f, 16, 7}}},
        {"마이크", "mic", {{'R', 9, 3, 6, 11, 3}, {'A', 12, 11, 6.5f, 0, 180}, {'L', 12, 17.5f, 12, 21}, {'L', 8.5f, 21, 15.5f, 21}}},
        {"지구", "globe", {{'C', 12, 12, 9}, {'L', 3, 12, 21, 12}, {'A', 5, 12, 11.4f, -52, 52}, {'A', 19, 12, 11.4f, 128, 232}}},
    };
    return v;
}

float primDist(const Prim& q, float x, float y, bool& filled) {   // 선·테의 중심선(또는 찬 모양의 가장자리)까지의 거리, 24 격자 단위
    filled = false;
    switch (q.t) {
    case 'L': {
        const float vx = q.c - q.a, vy = q.d - q.b, wx = x - q.a, wy = y - q.b;
        const float t = sat((wx * vx + wy * vy) / (vx * vx + vy * vy + 1e-9f));
        return std::hypot(wx - vx * t, wy - vy * t);
    }
    case 'C': return std::fabs(std::hypot(x - q.a, y - q.b) - q.c);
    case 'D': filled = true; return std::hypot(x - q.a, y - q.b) - q.c;
    case 'A': {
        float ang = std::atan2(y - q.b, x - q.a) * 180.f / PI;
        while (ang < q.d) ang += 360.f;
        if (ang <= q.e) return std::fabs(std::hypot(x - q.a, y - q.b) - q.c);
        const float a0 = q.d * PI / 180.f, a1 = q.e * PI / 180.f;
        return std::min(std::hypot(x - (q.a + std::cos(a0) * q.c), y - (q.b + std::sin(a0) * q.c)), std::hypot(x - (q.a + std::cos(a1) * q.c), y - (q.b + std::sin(a1) * q.c)));
    }
    default: {   // R, F: 둥근 상자
        const float hx = q.c * 0.5f, hy = q.d * 0.5f, r = q.e;
        const float dx = std::fabs(x - (q.a + hx)) - (hx - r), dy = std::fabs(y - (q.b + hy)) - (hy - r);
        const float d = std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - r;
        if (q.t == 'F') { filled = true; return d; }
        return std::fabs(d);
    }
    }
}

}  // namespace

int themeCount() { return kThemeCount; }
const char* themeName(int t) { return kThemes[std::clamp(t, 0, kThemeCount - 1)].name; }
const char* themeKey(int t) { return kThemes[std::clamp(t, 0, kThemeCount - 1)].key; }
bool themeDark(int t) { return kThemes[std::clamp(t, 0, kThemeCount - 1)].dark; }
Palette palette(int t) {
    const Theme& T = kThemes[std::clamp(t, 0, kThemeCount - 1)];
    return {T.dark, T.bg0, T.bg1, T.light, T.accent, T.ink, T.bezelHi, T.bezelLo, T.face0, T.face1};
}
const char* groupName(int g) { static const char* n[GROUP_COUNT] = {"배경", "게이지 판", "시계 판"}; return n[std::clamp(g, 0, GROUP_COUNT - 1)]; }
const char* kindName(int k) { return kKinds[std::clamp(k, 0, KIND_COUNT - 1)].name; }
const char* kindKey(int k) { return kKinds[std::clamp(k, 0, KIND_COUNT - 1)].key; }
int kindGroup(int k) { return kKinds[std::clamp(k, 0, KIND_COUNT - 1)].group; }
bool square(int k) { return kindGroup(k) != G_BACKGROUND; }

void setFont(const std::wstring& path) {
    if (g_font) return;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        fseek(f, 0, SEEK_END);
        g_fontData.resize(ftell(f));
        fseek(f, 0, SEEK_SET);
        if (fread(g_fontData.data(), 1, g_fontData.size(), f) == g_fontData.size()) g_font = fonthint::open(g_fontData.data());
        fclose(f);
    }
}

std::vector<uint32_t> render(int kind, int theme, int W, int H) {
    const Theme& T = kThemes[std::clamp(theme, 0, kThemeCount - 1)];
    kind = std::clamp(kind, 0, KIND_COUNT - 1);
    W = std::max(W, 8);
    H = std::max(H, 8);
    if (square(kind)) return dial(kind, T, std::min(W, H));
    return background(kind, T, W, H);
}

float needlePivot(int kind) { return kind == N_GAUGE ? 0.16f : kind == N_SECOND ? 0.20f : 0.10f; }
const char* needleKey(int kind) { static const char* k[NEEDLE_COUNT] = {"needle", "hand_hour", "hand_min", "hand_sec"}; return k[std::clamp(kind, 0, NEEDLE_COUNT - 1)]; }
std::vector<uint32_t> renderNeedle(int kind, int theme, int W, int H) {
    return needleImage(std::clamp(kind, 0, NEEDLE_COUNT - 1), kThemes[std::clamp(theme, 0, kThemeCount - 1)], std::max(W, 8), std::max(H, 4));
}

int iconCount() { return (int)icons().size(); }
const char* iconName(int i) { return icons()[std::clamp(i, 0, iconCount() - 1)].name; }
const char* iconKey(int i) { return icons()[std::clamp(i, 0, iconCount() - 1)].key; }
std::vector<uint32_t> renderIcon(int icon, int S, uint32_t rgb) {
    const Icon& ic = icons()[std::clamp(icon, 0, iconCount() - 1)];
    S = std::max(S, 8);
    Canvas cv(S, S);
    const V3 c = hex(rgb);
    const float k = S / 24.f;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            const float gx = (x + 0.5f) / k, gy = (y + 0.5f) / k;
            float a = 0;
            for (const Prim& q : ic.p) {
                bool filled = false;
                const float d = primDist(q, gx, gy, filled);
                a = std::max(a, sat(((filled ? 0.f : 1.f) - d) * k + 0.5f));   // 선 굵기 2(반 1)
            }
            cv.over(x, y, c, a);
        }
    return cv.out(0.f);
}

}  // namespace stock
