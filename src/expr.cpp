// 식 읽기·셈·C로 옮기기 (expr.h)
#include "expr.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace expr {
namespace {

enum TokKind { T_END, T_NUM, T_NAME, T_OP };
struct Tok { TokKind k = T_END; std::string s; size_t at = 0; };

bool identStart(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool identChar(char c) { return identStart(c) || (c >= '0' && c <= '9'); }

bool lex(const std::string& s, std::vector<Tok>& out, std::string& err) {
    size_t i = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { i++; continue; }
        Tok t;
        t.at = i;
        if ((c >= '0' && c <= '9') || (c == '.' && i + 1 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '9')) {
            size_t j = i;
            bool dot = false;
            while (j < s.size() && ((s[j] >= '0' && s[j] <= '9') || (s[j] == '.' && !dot))) { dot = dot || s[j] == '.'; j++; }
            t.k = T_NUM; t.s = s.substr(i, j - i); i = j;
        } else if (identStart(c)) {
            size_t j = i;
            while (j < s.size() && identChar(s[j])) j++;
            t.k = T_NAME; t.s = s.substr(i, j - i); i = j;
        } else {
            static const char* two[] = {"==", "!=", "<=", ">=", "&&", "||"};
            t.k = T_OP;
            for (const char* o : two)
                if (s.compare(i, 2, o) == 0) { t.s = o; break; }
            if (t.s.empty()) {
                if (std::string("+-*/%()<>!?:,").find(c) == std::string::npos) {
                    err = std::string("알 수 없는 글자 '") + c + "'";
                    return false;
                }
                t.s = std::string(1, c);
            }
            i += t.s.size();
        }
        out.push_back(t);
    }
    out.push_back({T_END, "", s.size()});
    return true;
}

enum NodeKind { N_NUM, N_VAR, N_UN, N_BIN, N_TERN, N_CALL };
struct Node {
    NodeKind k = N_NUM;
    std::string op;                   // 연산자나 함수 이름
    double num = 0;
    bool fl = false;                  // 실수 값인가
    std::string name;
    std::vector<std::unique_ptr<Node>> a;
};
using P = std::unique_ptr<Node>;

struct Parser {
    std::vector<Tok> t;
    size_t i = 0;
    const Lookup* get = nullptr;
    std::string err;

    const Tok& cur() const { return t[i]; }
    bool is(const char* op) const { return t[i].k == T_OP && t[i].s == op; }
    bool fail(const std::string& e) { if (err.empty()) err = e; return false; }

    P parse() {
        P n = tern();
        if (n && cur().k != T_END) { fail("'" + cur().s + "' 앞에서 식이 끝나야 합니다"); return nullptr; }
        return err.empty() ? std::move(n) : nullptr;
    }
    P tern() {
        P c = bin(0);
        if (!c || !is("?")) return c;
        i++;
        P a = tern();
        if (!a) return nullptr;
        if (!is(":")) { fail("? 뒤에 : 가 없습니다"); return nullptr; }
        i++;
        P b = tern();
        if (!b) return nullptr;
        P n = std::make_unique<Node>();
        n->k = N_TERN;
        n->fl = a->fl || b->fl;
        n->a.push_back(std::move(c)); n->a.push_back(std::move(a)); n->a.push_back(std::move(b));
        return n;
    }
    static int prec(const std::string& o) {
        if (o == "||") return 1;
        if (o == "&&") return 2;
        if (o == "==" || o == "!=") return 3;
        if (o == "<" || o == "<=" || o == ">" || o == ">=") return 4;
        if (o == "+" || o == "-") return 5;
        if (o == "*" || o == "/" || o == "%") return 6;
        return 0;
    }
    P bin(int minp) {
        P l = unary();
        while (l && cur().k == T_OP) {
            const int p = prec(cur().s);
            if (!p || p <= minp) break;
            const std::string op = cur().s;
            i++;
            P r = bin(p);
            if (!r) return nullptr;
            P n = std::make_unique<Node>();
            n->k = N_BIN; n->op = op;
            const bool arith = p >= 5;
            n->fl = arith && (l->fl || r->fl);
            if (op == "%" && (l->fl || r->fl)) { fail("% 는 정수끼리만 씁니다"); return nullptr; }
            n->a.push_back(std::move(l)); n->a.push_back(std::move(r));
            l = std::move(n);
        }
        return l;
    }
    P unary() {
        if (is("-") || is("!") || is("+")) {
            const std::string op = cur().s;
            i++;
            P x = unary();
            if (!x) return nullptr;
            if (op == "+") return x;
            P n = std::make_unique<Node>();
            n->k = N_UN; n->op = op; n->fl = op == "-" && x->fl;
            n->a.push_back(std::move(x));
            return n;
        }
        return primary();
    }
    P primary() {
        const Tok tk = cur();
        if (tk.k == T_NUM) {
            i++;
            P n = std::make_unique<Node>();
            n->num = atof(tk.s.c_str());
            n->fl = tk.s.find('.') != std::string::npos;
            return n;
        }
        if (is("(")) {
            i++;
            P n = tern();
            if (!n) return nullptr;
            if (!is(")")) { fail(") 가 없습니다"); return nullptr; }
            i++;
            return n;
        }
        if (tk.k == T_NAME) {
            i++;
            if (is("(")) {   // 함수
                static const char* fns[] = {"min", "max", "abs", "round"};
                static const int argc[] = {2, 2, 1, 1};
                int f = -1;
                for (int k = 0; k < 4; k++) if (tk.s == fns[k]) f = k;
                if (f < 0) { fail("모르는 함수 " + tk.s + " (min, max, abs, round)"); return nullptr; }
                i++;
                P n = std::make_unique<Node>();
                n->k = N_CALL; n->op = tk.s;
                while (!is(")")) {
                    P x = tern();
                    if (!x) return nullptr;
                    n->a.push_back(std::move(x));
                    if (is(",")) i++;
                    else if (!is(")")) { fail(tk.s + "( 안에서 , 나 ) 가 없습니다"); return nullptr; }
                }
                i++;
                if ((int)n->a.size() != argc[f]) { fail(tk.s + "는 값 " + std::to_string(argc[f]) + "개를 받습니다"); return nullptr; }
                n->fl = f == 3 ? false : f == 2 ? n->a[0]->fl : (n->a[0]->fl || n->a[1]->fl);
                return n;
            }
            Value v;
            if (get && *get && !(*get)(tk.s, v)) { fail("숫자 변수가 아닌 이름 " + tk.s); return nullptr; }
            P n = std::make_unique<Node>();
            n->k = N_VAR; n->name = tk.s; n->fl = v.isFloat;
            return n;
        }
        if (tk.k == T_END) fail("식이 덜 끝났습니다");
        else fail("'" + tk.s + "' 자리에 값이 와야 합니다");
        return nullptr;
    }
};

P parseAll(const std::string& src, const Lookup* get, std::string& err) {
    Parser p;
    p.get = get;
    if (!lex(src, p.t, err)) return nullptr;
    if (p.t.size() == 1) { err = "비어 있습니다"; return nullptr; }
    P n = p.parse();
    if (!n) err = p.err;
    return n;
}

int64_t toInt(double v) { return (int64_t)v; }   // C의 (int32_t) 변환처럼 0 쪽으로 버림

double roundAway(double v) { return v < 0 ? (double)(int64_t)(v - 0.5) : (double)(int64_t)(v + 0.5); }

double evalNode(const Node& n, const Lookup& get) {
    switch (n.k) {
    case N_NUM: return n.num;
    case N_VAR: { Value v; get(n.name, v); return v.v; }
    case N_UN: {
        const double x = evalNode(*n.a[0], get);
        return n.op == "!" ? (x == 0 ? 1 : 0) : -x;
    }
    case N_TERN: return evalNode(*n.a[0], get) != 0 ? evalNode(*n.a[1], get) : evalNode(*n.a[2], get);
    case N_CALL: {
        const double x = evalNode(*n.a[0], get);
        if (n.op == "abs") return x < 0 ? -x : x;
        if (n.op == "round") return n.a[0]->fl ? roundAway(x) : x;
        const double y = evalNode(*n.a[1], get);
        return n.op == "min" ? std::min(x, y) : std::max(x, y);
    }
    case N_BIN: {
        if (n.op == "&&") return evalNode(*n.a[0], get) != 0 && evalNode(*n.a[1], get) != 0;
        if (n.op == "||") return evalNode(*n.a[0], get) != 0 || evalNode(*n.a[1], get) != 0;
        const double x = evalNode(*n.a[0], get), y = evalNode(*n.a[1], get);
        if (n.op == "==") return x == y;
        if (n.op == "!=") return x != y;
        if (n.op == "<") return x < y;
        if (n.op == "<=") return x <= y;
        if (n.op == ">") return x > y;
        if (n.op == ">=") return x >= y;
        if (n.fl) {   // 실수(내보낸 C는 float)
            const float a = (float)x, b = (float)y;
            if (n.op == "+") return a + b;
            if (n.op == "-") return a - b;
            if (n.op == "*") return a * b;
            if (n.op == "/") return b != 0 ? a / b : 0;
            return 0;
        }
        const int64_t a = toInt(x), b = toInt(y);
        if (n.op == "+") return (double)(int32_t)(a + b);
        if (n.op == "-") return (double)(int32_t)(a - b);
        if (n.op == "*") return (double)(int32_t)(a * b);
        if (n.op == "/") return b != 0 ? (double)(a / b) : 0;
        if (n.op == "%") return b != 0 ? (double)(a % b) : 0;
        return 0;
    }
    }
    return 0;
}

std::string num(const Node& n) {
    char b[64];
    if (n.fl) {
        snprintf(b, sizeof b, "%g", n.num);
        std::string s = b;
        if (s.find_first_of(".e") == std::string::npos) s += ".0";
        return s + "f";
    }
    snprintf(b, sizeof b, "%lld", (long long)n.num);
    return b;
}

std::string cNode(const Node& n, const std::function<std::string(const std::string&)>& cvar) {
    switch (n.k) {
    case N_NUM: return num(n);
    case N_VAR: return cvar(n.name);
    case N_UN: return "(" + n.op + cNode(*n.a[0], cvar) + ")";
    case N_TERN: return "(" + cNode(*n.a[0], cvar) + " ? " + cNode(*n.a[1], cvar) + " : " + cNode(*n.a[2], cvar) + ")";
    case N_CALL: {
        const std::string x = cNode(*n.a[0], cvar);
        if (n.op == "abs") return "LV_ABS(" + x + ")";
        if (n.op == "round") return n.a[0]->fl ? "((" + x + ") < 0 ? (int32_t)((" + x + ") - 0.5f) : (int32_t)((" + x + ") + 0.5f))" : x;
        return std::string(n.op == "min" ? "LV_MIN(" : "LV_MAX(") + x + ", " + cNode(*n.a[1], cvar) + ")";
    }
    case N_BIN: {
        const std::string x = cNode(*n.a[0], cvar), y = cNode(*n.a[1], cvar);
        if (n.op == "/" || n.op == "%") {   // 0으로 나누면 0 (시뮬레이터와 같게)
            const std::string xx = n.fl && !n.a[0]->fl ? "(float)" + x : x;
            return "((" + y + ") != 0 ? " + xx + " " + n.op + " " + y + " : 0)";
        }
        return "(" + x + " " + n.op + " " + y + ")";
    }
    }
    return "0";
}

}  // namespace

bool eval(const std::string& src, const Lookup& get, Value& out, std::string& err) {
    P n = parseAll(src, &get, err);
    if (!n) return false;
    out.v = evalNode(*n, get);
    out.isFloat = n->fl;
    return true;
}

bool check(const std::string& src, const Lookup& get, std::string& err, bool* isFloat) {
    P n = parseAll(src, &get, err);
    if (n && isFloat) *isFloat = n->fl;
    return n != nullptr;
}

std::string toC(const std::string& src, const Lookup& get, const std::function<std::string(const std::string&)>& cvar) {
    std::string err;
    P n = parseAll(src, &get, err);
    return n ? cNode(*n, cvar) : "0";
}

bool plainInt(const std::string& src, int& v) {
    size_t i = 0, j = src.size();
    while (i < j && src[i] == ' ') i++;
    while (j > i && src[j - 1] == ' ') j--;
    if (i == j) return false;
    size_t k = i;
    if (src[k] == '-' || src[k] == '+') k++;
    if (k == j) return false;
    for (size_t m = k; m < j; m++) if (src[m] < '0' || src[m] > '9') return false;
    if (j - k > 9) return false;
    v = atoi(src.substr(i, j - i).c_str());
    return true;
}

// 이름 토큰을 차례로: 함수 이름(뒤에 '(')은 뺀다
static void eachName(const std::string& s, const std::function<void(size_t at, size_t len)>& f) {
    size_t i = 0;
    while (i < s.size()) {
        if ((s[i] >= '0' && s[i] <= '9') || s[i] == '.') {   // 숫자는 통째로 건너뛴다(1e5의 e 같은 것)
            while (i < s.size() && (identChar(s[i]) || s[i] == '.')) i++;
            continue;
        }
        if (!identStart(s[i])) { i++; continue; }
        size_t j = i;
        while (j < s.size() && identChar(s[j])) j++;
        size_t k = j;
        while (k < s.size() && s[k] == ' ') k++;
        if (k >= s.size() || s[k] != '(') f(i, j - i);
        i = j;
    }
}

std::vector<std::string> names(const std::string& src) {
    std::vector<std::string> o;
    eachName(src, [&](size_t at, size_t len) {
        const std::string n = src.substr(at, len);
        if (std::find(o.begin(), o.end(), n) == o.end()) o.push_back(n);
    });
    return o;
}

bool mentions(const std::string& src, const std::string& name) {
    bool hit = false;
    eachName(src, [&](size_t at, size_t len) { hit = hit || src.compare(at, len, name) == 0 && len == name.size(); });
    return hit;
}

std::string rename(const std::string& src, const std::string& from, const std::string& to) {
    std::string o;
    size_t last = 0;
    eachName(src, [&](size_t at, size_t len) {
        if (len != from.size() || src.compare(at, len, from) != 0) return;
        o += src.substr(last, at - last) + to;
        last = at + len;
    });
    return o + src.substr(last);
}

}  // namespace expr
