/* new Function(...) for Formula: the page builds two kinds of maths expression at run time,
     boutique voices:   new Function('x','z', 'const {sin,..}=Math;const pi=PI,fract=a=>a-floor(a);return (EXPR);')
     temporal formulas: new Function('t','u','rev','rev_t','flip','grain','cycle_s','grain_hz', '...;return (EXPR);')
   EXPR is compiled here into a small tree evaluated with the language's rules (numbers and booleans kept apart, && || ?? return
   operands, comparisons give booleans, Math as in the page). */
#include "FormulaRuntime.h"
#include <cstring>
#include <map>
#include <random>

namespace flab
{
double flab_sampleRate = 48000, flab_currentTime = 0;
}

double jsrt_hypot (std::initializer_list<double> a)
{
    // as the browser: Infinity wins over NaN, then a scaled sum with compensation
    bool nan = false; double mx = 0;
    for (double x : a) { if (std::isinf (x)) return INFINITY; if (x != x) nan = true; else mx = std::max (mx, std::fabs (x)); }
    if (nan) return NAN; if (mx == 0) return 0;
    double sum = 0, comp = 0;
    for (double x : a) { const double n = std::fabs (x) / mx, s = n * n - comp, p = sum + s; comp = (p - sum) - s; sum = p; }
    return std::sqrt (sum) * mx;
}
double jsrt_random() { static std::mt19937_64 g (12345); return std::uniform_real_distribution<double> (0, 1) (g); }
jsrt::V jsrt_typeof (const jsrt::V& v)
{
    using jsrt::V;
    switch (v.t) { case V::Undef: return V::str ("undefined"); case V::Null: return V::str ("object"); case V::Num: return V::str ("number"); case V::Bool: return V::str ("boolean"); case V::Str: return V::str ("string"); default: break; }
    return V::str (jsrt::asFn (v) ? "function" : "object");
}

namespace
{
using jsrt::V;
// a value inside an expression: a number or a boolean (the only kinds these expressions make)
struct X { double n = 0; bool b = false; };
inline double xn (const X& x) { return x.n; }   // booleans already hold 0 / 1
inline bool xt (const X& x) { return x.b ? x.n != 0 : (x.n != 0 && x.n == x.n); }

struct Node
{
    enum K { Num, Var, Neg, Pos, Not, Bin, Cond, And, Or, Nullish, Call, Lambda, Invoke } k = Num;
    std::vector<int> slots;   // Lambda: the slots its parameters bind
    double v = 0; int var = 0, code = 0; std::string op, fn; std::vector<Node> a;
};

struct Parser
{
    const std::string& s; size_t i = 0; std::vector<std::string> params;
    std::vector<std::pair<std::string, int>> scope;   // arrow parameters in scope (innermost last) -> slot
    int nslots = 0;
    void ws() { while (i < s.size() && std::isspace ((unsigned char) s[i])) ++i; }
    bool peek (const char* t) { ws(); return s.compare (i, std::strlen (t), t) == 0; }
    bool eat (const char* t) { if (peek (t)) { i += std::strlen (t); return true; } return false; }
    [[noreturn]] void fail (const char* m) { throw std::runtime_error (std::string ("SyntaxError: ") + m + " at " + std::to_string (i)); }

    Node expr() { return cond(); }
    Node cond()
    {
        Node c = nullish();
        if (eat ("?")) { Node a = cond(); if (! eat (":")) fail ("expected :"); Node b = cond(); Node n; n.k = Node::Cond; n.a = { c, a, b }; return n; }
        return c;
    }
    Node nullish() { Node l = orr(); while (peek ("??")) { i += 2; Node r = orr(); Node n; n.k = Node::Nullish; n.a = { l, r }; l = n; } return l; }
    Node orr() { Node l = andd(); while (peek ("||")) { i += 2; Node r = andd(); Node n; n.k = Node::Or; n.a = { l, r }; l = n; } return l; }
    Node andd() { Node l = eq(); while (peek ("&&")) { i += 2; Node r = eq(); Node n; n.k = Node::And; n.a = { l, r }; l = n; } return l; }
    static int opCode (const std::string& o)
    {
        static const char* ops[] = { "+", "-", "*", "/", "%", "**", "<", ">", "<=", ">=", "===", "!==", "==", "!=" };
        for (int k = 0; k < 14; ++k) if (o == ops[k]) return k; return -1;
    }
    Node bin (Node l, const std::string& op, Node r) { Node n; n.k = Node::Bin; n.op = op; n.code = opCode (op); n.a = { l, r }; return n; }
    Node eq()
    {
        Node l = rel();
        for (;;)
        {
            if (eat ("===")) l = bin (l, "===", rel()); else if (eat ("!==")) l = bin (l, "!==", rel());
            else if (eat ("==")) l = bin (l, "==", rel()); else if (eat ("!=")) l = bin (l, "!=", rel()); else return l;
        }
    }
    Node rel()
    {
        Node l = add();
        for (;;)
        {
            if (eat ("<=")) l = bin (l, "<=", add()); else if (eat (">=")) l = bin (l, ">=", add());
            else if (peek ("<") && ! peek ("<<")) { ++i; l = bin (l, "<", add()); } else if (peek (">") && ! peek (">>")) { ++i; l = bin (l, ">", add()); } else return l;
        }
    }
    Node add()
    {
        Node l = mul();
        for (;;) { if (eat ("+")) l = bin (l, "+", mul()); else if (peek ("-")) { ++i; l = bin (l, "-", mul()); } else return l; }
    }
    Node mul()
    {
        Node l = unary();
        for (;;)
        {
            if (peek ("**")) return l;   // handled in unary/pow
            if (eat ("*")) l = bin (l, "*", unary()); else if (eat ("/")) l = bin (l, "/", unary()); else if (eat ("%")) l = bin (l, "%", unary()); else return l;
        }
    }
    Node unary()
    {
        if (eat ("-")) { Node n; n.k = Node::Neg; n.a = { unary() }; return n; }
        if (eat ("+")) { Node n; n.k = Node::Pos; n.a = { unary() }; return n; }
        if (eat ("!")) { Node n; n.k = Node::Not; n.a = { unary() }; return n; }
        Node b = postfix();
        if (eat ("**")) return bin (b, "**", unary());   // right-associative
        return b;
    }
    static int fnCode (const std::string& f)
    {
        static const char* fs[] = { "sin", "cos", "tan", "tanh", "exp", "abs", "floor", "round", "sqrt", "asin", "acos", "atan", "sign", "log", "ceil", "fract", "pow", "max", "min" };
        for (int k = 0; k < 19; ++k) if (f == fs[k]) return k; return -1;
    }
    // (a, b) => body   or   a => body
    bool arrowAhead (size_t& end, std::vector<std::string>& names)
    {
        size_t j = i; auto sp = [&] { while (j < s.size() && std::isspace ((unsigned char) s[j])) ++j; };
        auto ident = [&] (std::string& o) { sp(); size_t k = j; while (k < s.size() && (std::isalnum ((unsigned char) s[k]) || s[k] == '_' || s[k] == '$')) ++k; if (k == j || std::isdigit ((unsigned char) s[j])) return false; o = s.substr (j, k - j); j = k; return true; };
        names.clear(); sp();
        if (j < s.size() && s[j] == '(')
        {
            ++j; sp();
            if (j < s.size() && s[j] == ')') ++j;
            else for (;;) { std::string n; if (! ident (n)) return false; names.push_back (n); sp(); if (j < s.size() && s[j] == ',') { ++j; continue; } if (j < s.size() && s[j] == ')') { ++j; break; } return false; }
        }
        else { std::string n; if (! ident (n)) return false; names.push_back (n); }
        sp(); if (s.compare (j, 2, "=>") != 0) return false; end = j + 2; return true;
    }
    Node primary()
    {
        ws();
        { size_t end; std::vector<std::string> names;
          if (arrowAhead (end, names))
          {
              i = end; Node n; n.k = Node::Lambda; const size_t before = scope.size();
              for (auto& nm : names) { const int slot = (int) params.size() + nslots++; scope.push_back ({ nm, slot }); n.slots.push_back (slot); }
              n.a = { cond() }; scope.resize (before); return n;
          } }
        if (eat ("(")) { Node e = expr(); if (! eat (")")) fail ("expected )"); return e; }
        if (i < s.size() && (std::isdigit ((unsigned char) s[i]) || s[i] == '.'))
        {
            char* e = nullptr; const double v = std::strtod (s.c_str() + i, &e); i = (size_t) (e - s.c_str()); Node n; n.k = Node::Num; n.v = v; return n;
        }
        if (i < s.size() && (std::isalpha ((unsigned char) s[i]) || s[i] == '_' || s[i] == '$'))
        {
            size_t j = i; while (j < s.size() && (std::isalnum ((unsigned char) s[j]) || s[j] == '_' || s[j] == '$')) ++j;
            std::string id = s.substr (i, j - i); i = j;
            if (id == "Math" && eat (".")) { size_t k = i; while (k < s.size() && std::isalnum ((unsigned char) s[k])) ++k; id = s.substr (i, k - i); i = k; }
            if (eat ("("))
            {
                Node n; n.k = Node::Call; n.fn = id; n.code = fnCode (id);
                if (! eat (")")) for (;;) { n.a.push_back (expr()); if (eat (")")) break; if (! eat (",")) fail ("expected , or )"); }
                return n;
            }
            for (size_t q = scope.size(); q-- > 0;) if (scope[q].first == id) { Node n; n.k = Node::Var; n.var = scope[q].second; return n; }
            for (size_t p = 0; p < params.size(); ++p) if (params[p] == id) { Node n; n.k = Node::Var; n.var = (int) p; return n; }
            Node n; n.k = Node::Num;
            if (id == "pi" || id == "PI") n.v = M_PI; else if (id == "E") n.v = M_E; else if (id == "Infinity") n.v = INFINITY; else if (id == "NaN") n.v = NAN;
            else if (id == "SQRT2") n.v = M_SQRT2; else if (id == "LN2") n.v = M_LN2;
            else throw std::runtime_error ("ReferenceError: " + id + " is not defined");
            return n;
        }
        fail ("unexpected character");
    }
    Node postfix()
    {
        Node b = primary();
        while (b.k == Node::Lambda && peek ("("))
        {
            ++i; Node n; n.k = Node::Invoke; n.a = { b };
            if (! eat (")")) for (;;) { n.a.push_back (expr()); if (eat (")")) break; if (! eat (",")) fail ("expected , or )"); }
            b = n;
        }
        return b;
    }
};

X ev (const Node& n, X* a)
{
    switch (n.k)
    {
        case Node::Num: return { n.v, false };
        case Node::Var: return a[n.var];
        case Node::Lambda: return { NAN, false };   // a function value used as a number
        case Node::Invoke:
        {
            const Node& L = n.a[0];
            for (size_t k = 0; k < L.slots.size(); ++k) a[L.slots[k]] = k + 1 < n.a.size() ? ev (n.a[k + 1], a) : X { NAN, false };
            return ev (L.a[0], a);
        }
        case Node::Neg: return { -xn (ev (n.a[0], a)), false };
        case Node::Pos: return { xn (ev (n.a[0], a)), false };
        case Node::Not: return { xt (ev (n.a[0], a)) ? 0.0 : 1.0, true };
        case Node::Cond: return xt (ev (n.a[0], a)) ? ev (n.a[1], a) : ev (n.a[2], a);
        case Node::And: { X l = ev (n.a[0], a); return xt (l) ? ev (n.a[1], a) : l; }
        case Node::Or: { X l = ev (n.a[0], a); return xt (l) ? l : ev (n.a[1], a); }
        case Node::Nullish: return ev (n.a[0], a);   // numbers and booleans are never nullish
        case Node::Bin:
        {
            const X l = ev (n.a[0], a), r = ev (n.a[1], a); const double x = xn (l), y = xn (r);
            switch (n.code)
            {
                case 0: return { x + y, false }; case 1: return { x - y, false }; case 2: return { x * y, false }; case 3: return { x / y, false };
                case 4: return { std::fmod (x, y), false }; case 5: return { jsrt::jspow (x, y), false };
                case 6: return { (double) (x < y), true }; case 7: return { (double) (x > y), true }; case 8: return { (double) (x <= y), true }; case 9: return { (double) (x >= y), true };
                case 10: return { (double) (l.b == r.b && x == y), true }; case 11: return { (double) ! (l.b == r.b && x == y), true };
                case 12: return { (double) (x == y), true }; case 13: return { (double) (x != y), true };
            }
            return { NAN, false };
        }
        case Node::Call:
        {
            const size_t na = n.a.size();
            auto A = [&] (size_t k) { return k < na ? xn (ev (n.a[k], a)) : NAN; };
            switch (n.code)
            {
                case 0: return { std::sin (A (0)), false }; case 1: return { std::cos (A (0)), false }; case 2: return { std::tan (A (0)), false };
                case 3: return { std::tanh (A (0)), false }; case 4: return { std::exp (A (0)), false }; case 5: return { std::fabs (A (0)), false };
                case 6: return { std::floor (A (0)), false }; case 7: return { jsrt::mathRound (A (0)), false }; case 8: return { std::sqrt (A (0)), false };
                case 9: return { std::asin (A (0)), false }; case 10: return { std::acos (A (0)), false }; case 11: return { std::atan (A (0)), false };
                case 12: return { jsrt::sign (A (0)), false }; case 13: return { std::log (A (0)), false }; case 14: return { std::ceil (A (0)), false };
                case 15: { const double x = A (0); return { x - std::floor (x), false }; }
                case 16: return { jsrt::jspow (A (0), A (1)), false };
                case 17: case 18:
                {
                    const bool mx = n.code == 17; double r = mx ? -INFINITY : INFINITY; bool nan = false;
                    for (size_t k = 0; k < na; ++k) { const double x = xn (ev (n.a[k], a)); if (x != x) nan = true; else if (mx ? (x > r || (x == 0 && r == 0 && ! std::signbit (x))) : (x < r || (x == 0 && r == 0 && std::signbit (x)))) r = x; }
                    return { nan ? NAN : r, false };
                }
            }
            throw std::runtime_error ("TypeError: " + n.fn + " is not a function");
        }
    }
    return { NAN, false };
}
}

namespace flab
{
jsrt::V flab_newFunction (std::initializer_list<jsrt::V> args)
{
    std::vector<std::string> params; std::string body;
    { std::vector<jsrt::V> v (args); for (size_t k = 0; k + 1 < v.size(); ++k) params.push_back (jsrt::toStr (v[k])); body = v.empty() ? "" : jsrt::toStr (v.back()); }
    static std::map<std::string, std::shared_ptr<Node>> cache;   // the same expression string compiles once
    const size_t r = body.find ("return (");
    const size_t e = body.rfind (");");
    if (r == std::string::npos || e == std::string::npos || e < r + 8) throw std::runtime_error ("SyntaxError: unexpected function body");
    const std::string code = body.substr (r + 8, e - (r + 8));
    std::string key; for (auto& p : params) key += p + ","; key += "|" + code;
    std::shared_ptr<Node> root;
    auto it = cache.find (key);
    if (it != cache.end()) root = it->second;
    else
    {
        Parser p { code }; p.params = params; Node n = p.expr(); p.ws(); if (p.i != code.size()) throw std::runtime_error ("SyntaxError: trailing input");
        if ((int) params.size() + p.nslots > 48) throw std::runtime_error ("expression too large");
        root = std::make_shared<Node> (std::move (n)); cache[key] = root;
    }
    const size_t np = params.size();
    return jsrt::fn ([root, np] (const jsrt::V&, const jsrt::V* A, int NA) -> jsrt::V {
        X a[48] = {}; for (size_t k = 0; k < np && k < 16; ++k) a[k] = { jsrt::num (jsrt::arg (A, NA, (int) k)), false };
        const X x = ev (*root, a); return x.b ? jsrt::V (x.n != 0) : jsrt::V (x.n);
    });
}
}

jsrt::V jsrt_mathFn (const char* name)
{
    const std::string n (name);
    return jsrt::fn ([n] (const jsrt::V&, const jsrt::V* A, int NA) -> jsrt::V {
        const double x = jsrt::num (jsrt::arg (A, NA, 0));
        if (n == "sin") return jsrt::V (std::sin (x)); if (n == "cos") return jsrt::V (std::cos (x)); if (n == "abs") return jsrt::V (std::fabs (x));
        if (n == "floor") return jsrt::V (std::floor (x)); if (n == "sqrt") return jsrt::V (std::sqrt (x)); if (n == "exp") return jsrt::V (std::exp (x)); if (n == "tanh") return jsrt::V (std::tanh (x));
        throw std::runtime_error ("Math." + n + " as a value");
    });
}
