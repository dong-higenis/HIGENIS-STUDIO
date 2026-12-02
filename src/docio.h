// Higenis Studio for LVGL — 도면 저장·불러오기, 템플릿
#pragma once
#include "model.h"

std::string serializeDocument(const Document& d, bool withData = true);   // withData=false: 그림 내용은 주소로만(빠른 비교)
bool saveDocument(const Document& d, const std::wstring& path, std::string& err);
bool loadDocument(Document& d, const std::wstring& path, std::string& err);

// 표준도: assets/standards 의 도면들
struct Standard { std::wstring path; Document doc; };
std::vector<Standard> loadStandards(const std::wstring& dir);
