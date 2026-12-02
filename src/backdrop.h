// 배경 그림: 색 몇 개를 부드럽게 섞은 그라데이션(메시)을 시트 크기 그대로 만든다.
// 그림 위젯으로 들어가므로 내보내기·SD 보관·RGB565 디더링은 그림과 같다.
#pragma once
#include <cstdint>
#include <vector>

namespace backdrop {

int count();
const char* name(int i);    // 화면에 보이는 이름 ("새벽")
const char* key(int i);     // C 이름에 쓰는 이름 ("dawn")
bool dark(int i);           // 어두운 바탕(위 글자는 밝게)
// 0..1 자리의 색 (0xRRGGBB)
uint32_t sample(int i, float u, float v);
// W×H 그림 (BGRA, 불투명)
std::vector<uint32_t> render(int i, int W, int H);

}  // namespace backdrop
