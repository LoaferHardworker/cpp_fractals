#include "core/expr/Expr.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <vector>

namespace expr {
namespace {

enum class Op { Num, Var, Neg, Add, Sub, Mul, Div, Pow, Call };

struct Node {
    Op op = Op::Num;
    double num = 0;
    std::string name;
    std::vector<std::unique_ptr<Node>> a;
    int pos = 0;
};
using NP = std::unique_ptr<Node>;

struct FnDef { const char* name; int arity; const char* ad; bool holomorphic; };

static const FnDef kFns[] = {
    {"exp",1,"ad_exp",true},  {"log",1,"ad_log",true},
    {"sin",1,"ad_sin",true},  {"cos",1,"ad_cos",true},
    {"tan",1,"ad_tan",true},  {"sinh",1,"ad_sinh",true},
    {"cosh",1,"ad_cosh",true},{"sqrt",1,"ad_sqrt",true},
    {"pow",2,"ad_pow",true},
    {"conj",1,"ad_conj",false},{"abs",1,"ad_abs",false},
    {"re",1,"ad_re",false},   {"im",1,"ad_im",false},
};
static const FnDef* findFn(const std::string& n) {
    for (const auto& f : kFns) if (n == f.name) return &f;
    return nullptr;
}

// Num или Neg(Num) — чтобы z^-2 шёл в точное целое возведение, а не в cexp/clog
static bool constNum(const Node& n, double& v) {
    if (n.op == Op::Num) { v = n.num; return true; }
    if (n.op == Op::Neg && n.a.size() == 1 && n.a[0]->op == Op::Num) { v = -n.a[0]->num; return true; }
    return false;
}

struct Tok { enum T { Num, Id, Oper, End, Err } t = End; double num = 0; std::string s; int pos = 0; };

struct Lexer {
    const std::string& src; size_t i = 0;
    explicit Lexer(const std::string& s) : src(s) {}
    Tok next() {
        while (i < src.size() && std::isspace((unsigned char)src[i])) ++i;
        int pos = int(i);
        if (i >= src.size()) return {Tok::End,0,"",pos};
        char c = src[i];
        if (std::isdigit((unsigned char)c) ||
            (c=='.' && i+1<src.size() && std::isdigit((unsigned char)src[i+1]))) {
            char* end = nullptr;
            double v = std::strtod(src.c_str()+i, &end);
            size_t used = size_t(end - (src.c_str()+i));
            if (!used) { ++i; return {Tok::Err,0,std::string(1,c),pos}; }
            i += used; return {Tok::Num,v,"",pos};
        }
        if (std::isalpha((unsigned char)c) || c=='_') {
            size_t j=i; while (j<src.size() && (std::isalnum((unsigned char)src[j])||src[j]=='_')) ++j;
            std::string n = src.substr(i,j-i); i=j; return {Tok::Id,0,n,pos};
        }
        if (std::string("+-*/^(),").find(c) != std::string::npos) { ++i; return {Tok::Oper,0,std::string(1,c),pos}; }
        ++i; return {Tok::Err,0,std::string(1,c),pos};
    }
};

struct Parser {
    Lexer lx; Tok a, b;
    std::string err; int errPos = -1; int nodes = 0; int depth = 0;

    explicit Parser(const std::string& s) : lx(s) { a = lx.next(); b = lx.next(); }
    void adv() { a = b; b = lx.next(); }
    void fail(const std::string& m, int p) { if (err.empty()) { err = m; errPos = p; } }
    bool isOper(const char* s) const { return a.t == Tok::Oper && a.s == s; }

    struct Guard {                       // защита от «((((...» и «----...»
        int& d; bool ok;
        explicit Guard(int& dd) : d(dd), ok(++d <= 128) {}
        ~Guard() { --d; }
    };

    NP make(Op op, int pos) {
        if (++nodes > 400) { fail("выражение слишком сложное (>400 узлов)", pos); return nullptr; }
        auto n = std::make_unique<Node>(); n->op = op; n->pos = pos; return n;
    }

    // primary: число | имя | вызов | скобки. Унарных операторов здесь БОЛЬШЕ НЕТ.
    NP primary() {
        Guard g(depth);
        if (!g.ok) { fail("слишком глубокая вложенность", a.pos); return nullptr; }
        int pos = a.pos;
        if (a.t == Tok::Err) { fail("непонятный символ '" + a.s + "'", pos); return nullptr; }

        if (isOper("(")) {
            adv();
            auto x = expr(0); if (!x) return nullptr;
            if (!isOper(")")) { fail("ожидалась ')'", a.pos); return nullptr; }
            adv(); return x;
        }
        if (a.t == Tok::Num) {
            auto n = make(Op::Num,pos); if (!n) return nullptr;
            n->num = a.num; adv(); return n;
        }
        if (a.t == Tok::Id) {
            std::string name = a.s; adv();
            const FnDef* f = findFn(name);
            if (f && isOper("(")) {
                adv();
                auto n = make(Op::Call,pos); if (!n) return nullptr;
                n->name = name;
                for (int k = 0; k < f->arity; ++k) {
                    if (k && !isOper(",")) { fail("ожидалась ','", a.pos); return nullptr; }
                    if (k) adv();
                    auto arg = expr(0); if (!arg) return nullptr;
                    n->a.push_back(std::move(arg));
                }
                if (!isOper(")")) { fail("ожидалась ')'", a.pos); return nullptr; }
                adv(); return n;
            }
            auto n = make(Op::Var,pos); if (!n) return nullptr;
            n->name = name; return n;
        }
        fail("ожидалось число, имя или '('", pos);
        return nullptr;
    }

    // power: primary ['^' unary]  — правоассоциативно, связывает СИЛЬНЕЕ унарного минуса
    NP power() {
        NP base = primary();
        if (!base) return nullptr;
        if (isOper("^")) {
            int pos = a.pos; adv();
            NP e = unary(); if (!e) return nullptr;
            auto n = make(Op::Pow,pos); if (!n) return nullptr;
            n->a.push_back(std::move(base)); n->a.push_back(std::move(e));
            return n;
        }
        return base;
    }

    // unary: ['-'] unary | power     =>  -z^2 == -(z^2)
    NP unary() {
        Guard g(depth);
        if (!g.ok) { fail("слишком глубокая вложенность", a.pos); return nullptr; }
        if (isOper("-")) {
            int pos = a.pos; adv();
            auto x = unary(); if (!x) return nullptr;
            auto n = make(Op::Neg,pos); if (!n) return nullptr;
            n->a.push_back(std::move(x)); return n;
        }
        if (isOper("+")) { adv(); return unary(); }
        return power();
    }

    NP expr(int minPrec) {
        NP left = unary();
        if (!left) return nullptr;
        for (;;) {
            int prec = 0; Op op = Op::Add; bool implicit = false;
            if      (isOper("+")) { prec = 1; op = Op::Add; }
            else if (isOper("-")) { prec = 1; op = Op::Sub; }
            else if (isOper("*")) { prec = 2; op = Op::Mul; }
            else if (isOper("/")) { prec = 2; op = Op::Div; }
            else if (a.t == Tok::Num || a.t == Tok::Id || isOper("(")) { prec = 2; op = Op::Mul; implicit = true; }
            else break;
            if (prec < minPrec) break;
            int pos = a.pos;
            if (!implicit) adv();
            NP rhs = expr(prec + 1);
            if (!rhs) return nullptr;
            auto n = make(op,pos); if (!n) return nullptr;
            n->a.push_back(std::move(left)); n->a.push_back(std::move(rhs));
            left = std::move(n);
        }
        return left;
    }
};

struct Gen {
    std::ostringstream os; int n = 0;
    Symbols* syms = nullptr; int maxSlots = 16;
    std::vector<std::string> newVars, usedVars;
    std::string err; int errPos = -1; bool nonHol = false;

    void fail(const std::string& m, int p) { if (err.empty()) { err = m; errPos = p; } }
    std::string emit(const std::string& e) {
        os << "    vec4 t" << n << " = " << e << ";\n";
        return "t" + std::to_string(n++);
    }
    static std::string lit(double v) { char b[40]; std::snprintf(b,sizeof b,"%.17g",v); return b; }
    std::string konst(double re, double im) {
        return emit("vec4(vec2(" + lit(re) + ", " + lit(im) + "), vec2(0.0))");
    }
    int usedSlots() const {
        int m = 0;
        for (const auto& kv : *syms) m = std::max(m, kv.second.slot + (kv.second.complex ? 2 : 1));
        return m;
    }
    std::string powInt(const std::string& base, int e) {
        std::string acc = konst(1,0), b = base;
        int k = std::abs(e);
        if (k == 0) return acc;
        while (k) {
            if (k & 1) acc = emit("ad_mul(" + acc + "," + b + ")");
            k >>= 1;
            if (k) b = emit("ad_mul(" + b + "," + b + ")");
        }
        if (e < 0) acc = emit("ad_div(" + konst(1,0) + "," + acc + ")");
        return acc;
    }

    std::string gen(const Node& nd) {
        if (!err.empty()) return "t0";
        switch (nd.op) {
        case Op::Num: return konst(nd.num, 0);
        case Op::Var: {
            const std::string& s = nd.name;
            if (s == "z")  return emit("vec4(z, 1.0, 0.0)");
            if (s == "i")  return konst(0, 1);
            if (s == "pi") return konst(3.14159265358979323846, 0);
            if (s == "e")  return konst(2.71828182845904523536, 0);
            usedVars.push_back(s);
            auto it = syms->find(s);
            if (it == syms->end()) {
                int slot = usedSlots();
                if (slot >= maxSlots) {
                    fail("слишком много параметров (лимит " + std::to_string(maxSlots) + ")", nd.pos);
                    return "t0";
                }
                (*syms)[s] = Symbol{slot,false};
                newVars.push_back(s);
                it = syms->find(s);
            }
            int sl = it->second.slot;
            if (it->second.complex)
                return emit("vec4(vec2(u_p[" + std::to_string(sl) + "], u_p[" +
                            std::to_string(sl+1) + "]), vec2(0.0))");
            return emit("vec4(vec2(u_p[" + std::to_string(sl) + "], 0.0), vec2(0.0))");
        }
        case Op::Neg: return emit("ad_neg(" + gen(*nd.a[0]) + ")");
        case Op::Add: case Op::Sub: case Op::Mul: case Op::Div: {
            const char* f = nd.op==Op::Add?"ad_add":nd.op==Op::Sub?"ad_sub":nd.op==Op::Mul?"ad_mul":"ad_div";
            std::string l = gen(*nd.a[0]), r = gen(*nd.a[1]);
            return emit(std::string(f) + "(" + l + "," + r + ")");
        }
        case Op::Pow: {
            std::string l = gen(*nd.a[0]);
            const Node& e = *nd.a[1];
            double ev;
            if (constNum(e, ev)) {
                if (std::floor(ev) == ev && std::abs(ev) <= 16) return powInt(l, int(ev));
                return emit("ad_powr(" + l + ", float(" + lit(ev) + "))");
            }
            return emit("ad_pow(" + l + "," + gen(e) + ")");
        }
        case Op::Call: {
            const FnDef* f = findFn(nd.name);
            if (!f->holomorphic) nonHol = true;
            std::string l = gen(*nd.a[0]);
            if (f->arity == 1) return emit(std::string(f->ad) + "(" + l + ")");
            return emit(std::string(f->ad) + "(" + l + "," + gen(*nd.a[1]) + ")");
        }}
        return "t0";
    }
};
} // namespace

Result compileNewton(const std::string& text, Symbols& syms, int maxSlots) {
    Result r;
    Parser p(text);
    NP root = p.expr(0);
    if (!root) { r.error = p.err.empty() ? "не разобрано" : p.err; r.errorPos = p.errPos; return r; }
    if (p.a.t != Tok::End) { r.error = "лишний текст в конце"; r.errorPos = p.a.pos; return r; }

    Gen g; g.syms = &syms; g.maxSlots = maxSlots;
    std::string last = g.gen(*root);
    if (!g.err.empty()) { r.error = g.err; r.errorPos = g.errPos; return r; }

    std::ostringstream out;
    out << "// f(z) = " << text << "\nvec4 f_df(vec2 z) {\n" << g.os.str()
        << "    return " << last << ";\n}\n";
    r.ok = true; r.glsl = out.str();
    r.newVars = g.newVars; r.usedVars = g.usedVars; r.nonHolomorphic = g.nonHol;
    return r;
}
} // namespace expr