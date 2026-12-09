// Higenis Studio for LVGL — 내보내기: C 코드, 아두이노 스케치, 보드 설정
#pragma once
#include "model.h"

struct GenFile { std::string name, text; bool binary = false, keep = false; };   // keep: 이미 있으면 덮어쓰지 않는다
std::string fontLicenseText(const char* oflFile);   // assets/fonts의 OFL 전문(글꼴과 함께 내보낸다)
std::vector<GenFile> generateCode(const Document& d, const std::string& rev);
std::vector<GenFile> generateArduino(const Document& d, const std::string& rev);
std::string sketchName(const Document& d);
// 아두이노 펌웨어 크기 어림과 도구 > Partition Scheme 추천(ESP32). files는 generateArduino의 결과
struct FlashPlan {
    int total = 0, base = 0, images = 0, fonts = 0, builtin = 0;   // 바이트(어림)
    bool p4 = false;                  // ESP32-P4 보드(플래시 16MB)
    std::string scheme;               // 고를 Partition Scheme(비면 맞는 것이 없음)
    int appMax = 0;                   // 그 칸에 들어가는 앱 최대 바이트
    std::string note;                 // 덧붙일 말
};
FlashPlan flashPlan(const Document& d, const std::vector<GenFile>& files);
// 플래시가 넘칠 때: 큰 이미지부터 저장 위치를 SD 카드로 바꾸면 얼마나 줄어드는가
struct SdMove {
    std::vector<std::pair<int, int>> widgets;   // 바꿀 이미지 위젯(시트 번호, id)
    int images = 0, bytes = 0;                  // 이미지 수(같은 이미지를 쓰는 위젯은 하나로 센다), 줄어드는 바이트
    bool fits = false;                          // 그러면 앱 칸에 들어가는가
};
SdMove sdMove(const Document& d, const FlashPlan& fp);
void applySdMove(Document& d, const SdMove& m);   // 그 위젯들의 저장 위치를 SD 카드로
bool usesSd(const Document& d);
const char* boardDriverKo(int d);
const char* boardTouchKo(int t);
void boardPresetJC1060(Board& b);
const char* boardBufKo(int b);
int boardBufLines(const Document& d);
int writeFiles(const std::vector<GenFile>& files, const std::wstring& dir, int& kept);   // 쓴 파일 수
// 이번에 내보내지 않은 옛 파일(.c .h .cpp)을 휴지통으로. 시트·그림 이름이 바뀌면 남아서 컴파일을 깨뜨린다
int removeStale(const std::vector<GenFile>& files, const std::wstring& dir, std::vector<std::string>* gone = nullptr);
