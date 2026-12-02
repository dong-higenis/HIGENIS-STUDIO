#include "backdrop.h"
#include <algorithm>
#include <cmath>

namespace backdrop {
namespace {

struct Blob { float x, y, r; uint32_t c; };
struct Preset {
    const char* ko;
    const char* key;
    bool dark;
    uint32_t base;
    int n;
    Blob b[5];
    bool linear;        // true: b[0]에서 b[1]로 곧게(두 점의 x,y가 시작·끝)
};

// 메시: 바탕색 위에 색 점 몇 개를 넓게 번지게 한다
const Preset kPresets[] = {
    {"새벽", "dawn", false, 0xFDF3FC, 5,
     {{0.10f, 0.12f, 0.45f, 0xF7C3EE}, {0.02f, 0.98f, 0.40f, 0xB08CF2}, {0.98f, 0.10f, 0.42f, 0x7CC6F9},
      {0.85f, 0.95f, 0.40f, 0xDDF6FF}, {0.50f, 0.50f, 0.30f, 0xFFF4FD}}, false},
    {"노을", "sunset", false, 0xFFB38A, 4,
     {{0.05f, 0.05f, 0.55f, 0xFFD36E}, {0.95f, 0.20f, 0.50f, 0xFF5E9C}, {0.80f, 1.00f, 0.55f, 0x6A4CC9}, {0.15f, 0.90f, 0.45f, 0xFF8A5B}}, false},
    {"바다", "ocean", true, 0x1D3D8F, 4,
     {{0.10f, 0.10f, 0.50f, 0x2EC4B6}, {0.90f, 0.15f, 0.45f, 0x8FE3F0}, {0.85f, 0.95f, 0.55f, 0x0B1E4A}, {0.20f, 0.90f, 0.40f, 0x2563C9}}, false},
    {"숲", "forest", false, 0xB8F2C9, 4,
     {{0.08f, 0.10f, 0.50f, 0xE3F59A}, {0.95f, 0.15f, 0.45f, 0x7ED9A6}, {0.85f, 0.95f, 0.55f, 0x2F8F6E}, {0.10f, 0.95f, 0.45f, 0x9BE3B8}}, false},
    {"오로라", "aurora", true, 0x0B1026, 4,
     {{0.20f, 0.30f, 0.40f, 0x22C995}, {0.80f, 0.20f, 0.40f, 0x7B3FE4}, {0.60f, 0.95f, 0.45f, 0x1F4FD1}, {0.05f, 1.00f, 0.35f, 0x0B1026}}, false},
    {"복숭아", "peach", false, 0xFFF4E6, 4,
     {{0.05f, 0.10f, 0.50f, 0xFFC9B0}, {0.95f, 0.10f, 0.45f, 0xFFE3A3}, {0.90f, 0.95f, 0.50f, 0xFF9F9F}, {0.10f, 0.95f, 0.45f, 0xFFD8C2}}, false},
    {"밤하늘", "night", true, 0, 2, {{0.5f, 0.0f, 0, 0x22345C}, {0.5f, 1.0f, 0, 0x05070F}}, true},
    {"안개", "mist", false, 0, 2, {{0.0f, 0.0f, 0, 0xF5F7FA}, {1.0f, 1.0f, 0, 0xC3CFE2}}, true},
};
constexpr int kCount = (int)(sizeof kPresets / sizeof kPresets[0]);

inline float ch(uint32_t c, int s) { return (float)((c >> s) & 255); }

}  // namespace

int count() { return kCount; }
const char* name(int i) { return kPresets[std::clamp(i, 0, kCount - 1)].ko; }
const char* key(int i) { return kPresets[std::clamp(i, 0, kCount - 1)].key; }
bool dark(int i) { return kPresets[std::clamp(i, 0, kCount - 1)].dark; }

uint32_t sample(int i, float u, float v) {
    const Preset& p = kPresets[std::clamp(i, 0, kCount - 1)];
    float r, g, b;
    if (p.linear) {
        const float dx = p.b[1].x - p.b[0].x, dy = p.b[1].y - p.b[0].y;
        float t = ((u - p.b[0].x) * dx + (v - p.b[0].y) * dy) / std::max(1e-6f, dx * dx + dy * dy);
        t = std::clamp(t, 0.f, 1.f);
        t = t * t * (3 - 2 * t);   // 끝을 부드럽게
        const uint32_t a = p.b[0].c, c = p.b[1].c;
        r = ch(a, 16) + (ch(c, 16) - ch(a, 16)) * t;
        g = ch(a, 8) + (ch(c, 8) - ch(a, 8)) * t;
        b = ch(a, 0) + (ch(c, 0) - ch(a, 0)) * t;
    } else {
        float W = 0.12f;
        r = ch(p.base, 16) * W; g = ch(p.base, 8) * W; b = ch(p.base, 0) * W;
        for (int k = 0; k < p.n; k++) {
            const Blob& o = p.b[k];
            const float d2 = ((u - o.x) * (u - o.x) + (v - o.y) * (v - o.y)) / (o.r * o.r);
            const float w = expf(-d2 * 1.6f);
            r += ch(o.c, 16) * w; g += ch(o.c, 8) * w; b += ch(o.c, 0) * w;
            W += w;
        }
        r /= W; g /= W; b /= W;
    }
    auto q = [](float x) { return (uint32_t)std::clamp((int)lroundf(x), 0, 255); };
    return q(r) << 16 | q(g) << 8 | q(b);
}

std::vector<uint32_t> render(int i, int W, int H) {
    std::vector<uint32_t> px((size_t)std::max(1, W) * std::max(1, H));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            px[(size_t)y * W + x] = 0xFF000000u | sample(i, (x + 0.5f) / W, (y + 0.5f) / H);   // 0xRRGGBB = BGRA의 아래 세 바이트
    return px;
}

}  // namespace backdrop
