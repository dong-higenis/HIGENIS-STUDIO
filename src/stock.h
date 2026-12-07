// 스톡 에셋: 테마별 배경, 게이지 판, 시계 판, 바늘, 아이콘을 원하는 크기로 그려 낸다.
// 그림 파일을 싣지 않고 계산해서 만들므로 프로그램이 커지지 않고, 어떤 해상도에도 또렷하다.
// 만든 그림은 이미지 위젯으로 들어가므로 내보내기·SD 저장·RGB565 디더링은 이미지와 같다.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace stock {

enum Group { G_BACKGROUND, G_GAUGE, G_CLOCK, GROUP_COUNT };
enum Kind {
    BG_GRID, BG_CONTOUR, BG_HATCH, BG_DOTS, BG_RADIAL, BG_PLAIN,
    DIAL_PLAIN, DIAL_TICKS, DIAL_ARC,
    CLOCK_NUM, CLOCK_TICKS,
    KIND_COUNT
};
enum Needle { N_GAUGE, N_HOUR, N_MINUTE, N_SECOND, NEEDLE_COUNT };

// 판 그림의 치수(한 변을 1로): 가운데 높이, 테의 반지름, 호 게이지의 호가 지나는 반지름(테 반지름 기준)
const float kDialCy = 0.495f, kDialR = 0.468f, kDialArc = 0.745f;

int themeCount();
const char* themeName(int t);    // 화면에 보이는 이름 ("블루프린트")
const char* themeKey(int t);     // C 이름에 쓰는 이름 ("blueprint")
bool themeDark(int t);
struct Palette { bool dark; uint32_t bg0, bg1, light, accent, ink, bezelHi, bezelLo, face0, face1; };   // 0xRRGGBB
Palette palette(int t);          // 테마의 색: 스타일을 입힌 위젯(버튼·바 등)을 만들 때 쓴다
const char* groupName(int g);
const char* kindName(int k);     // "모눈"
const char* kindKey(int k);      // "grid"
int kindGroup(int k);
bool square(int k);              // 게이지·시계 판: 정사각형, 바깥은 투명

void setFont(const std::wstring& ttfPath);   // 시계 숫자에 쓸 글꼴(없으면 숫자를 그리지 않는다)
// W×H 그림 (BGRA, 곱하지 않은 알파)
std::vector<uint32_t> render(int kind, int theme, int W, int H);

// 바늘: 오른쪽을 향한 그림. 회전축은 (W·needlePivot, H/2)
float needlePivot(int kind);
const char* needleKey(int kind);
std::vector<uint32_t> renderNeedle(int kind, int theme, int W, int H);

// 아이콘: 선 그림, 한 가지 색, 바깥은 투명
int iconCount();
const char* iconName(int i);     // "와이파이"
const char* iconKey(int i);      // "wifi"
std::vector<uint32_t> renderIcon(int icon, int S, uint32_t rgb);

}  // namespace stock
