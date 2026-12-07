// 식: 이벤트 동작의 값 칸에 적는 짧은 계산(temp + 5, count > 3 ? 1 : 0, max(a, b) / 2)
// 시뮬레이터는 여기서 바로 셈하고, 내보낸 코드에는 같은 뜻의 C 식을 적는다.
// 정수끼리는 C처럼 정수로 셈한다(나눗셈은 버림). 실수가 하나라도 끼면 실수. 0으로 나누면 0
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace expr {

// 변수 하나의 값: 실수 변수면 isFloat
struct Value { double v = 0; bool isFloat = false; };
using Lookup = std::function<bool(const std::string& name, Value& out)>;   // 숫자 변수가 아니면 false

// 읽고 셈한다. 틀리면 false와 err(한 줄)
bool eval(const std::string& src, const Lookup& get, Value& out, std::string& err);
// 읽기만: 이름이 모두 숫자 변수인지까지 본다. isFloat: 결과가 실수인가
bool check(const std::string& src, const Lookup& get, std::string& err, bool* isFloat = nullptr);
// C 식으로. cvar(name)은 그 변수 값을 읽는 C 식(lv_subject_get_int(&subj_x) 등)
std::string toC(const std::string& src, const Lookup& get, const std::function<std::string(const std::string&)>& cvar);

bool plainInt(const std::string& src, int& v);   // 그냥 정수 하나(식이 아님)
std::vector<std::string> names(const std::string& src);   // 쓰인 변수 이름(겹침 없이)
bool mentions(const std::string& src, const std::string& name);
std::string rename(const std::string& src, const std::string& from, const std::string& to);   // 이름만 바꾸고 나머지 글자는 그대로

}  // namespace expr
