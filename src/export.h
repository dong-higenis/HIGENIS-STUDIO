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
bool usesSd(const Document& d);
const char* boardDriverKo(int d);
const char* boardTouchKo(int t);
void boardPresetJC1060(Board& b);
const char* boardBufKo(int b);
int boardBufLines(const Document& d);
int writeFiles(const std::vector<GenFile>& files, const std::wstring& dir, int& kept);   // 쓴 파일 수
// 이번에 내보내지 않은 옛 파일(.c .h .cpp)을 휴지통으로. 시트·그림 이름이 바뀌면 남아서 컴파일을 깨뜨린다
int removeStale(const std::vector<GenFile>& files, const std::wstring& dir, std::vector<std::string>* gone = nullptr);
