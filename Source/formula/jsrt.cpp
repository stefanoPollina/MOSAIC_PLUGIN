#include "jsrt.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace jsrt
{
// Number.prototype.toString(): shortest digits that round-trip, decimal between 1e-7 and 1e21, exponent form outside
std::string numToString (double x)
{
    if (x != x) return "NaN";
    if (x == 0) return "0";
    if (std::isinf (x)) return x < 0 ? "-Infinity" : "Infinity";
    const bool neg = x < 0; const double a = neg ? -x : x;
    if (a < 9007199254740992.0 && a == std::floor (a)) return (neg ? "-" : "") + std::to_string ((unsigned long long) a);
    if (a < 1e21 && a == std::floor (a)) { char b[32]; std::snprintf (b, sizeof b, "%.0f", a); return (neg ? "-" : "") + std::string (b); }
    char b[40]; int p = 1;
    for (; p <= 17; ++p) { std::snprintf (b, sizeof b, "%.*e", p - 1, a); if (std::strtod (b, nullptr) == a) break; }
    // b = d.ddddde±XX
    std::string s (b); const size_t e = s.find ('e'); std::string mant = s.substr (0, e); const int ex = std::atoi (s.c_str() + e + 1);
    std::string dig; for (char c : mant) if (c != '.') dig += c;
    while (dig.size() > 1 && dig.back() == '0') dig.pop_back();
    const int k = (int) dig.size(), n = ex + 1;   // value = 0.dig * 10^n
    std::string r;
    if (k <= n && n <= 21) { r = dig + std::string ((size_t) (n - k), '0'); }
    else if (0 < n && n <= 21) { r = dig.substr (0, (size_t) n) + "." + dig.substr ((size_t) n); }
    else if (-6 < n && n <= 0) { r = "0." + std::string ((size_t) -n, '0') + dig; }
    else { const int e2 = n - 1; r = dig.substr (0, 1); if (k > 1) r += "." + dig.substr (1); r += (e2 < 0 ? "e-" : "e+") + std::to_string (std::abs (e2)); }
    return (neg ? "-" : "") + r;
}

int intKey (double x)
{
    static std::vector<int> cache; const size_t i = (size_t) x;
    if (i >= cache.size()) cache.resize (i + 1, -1);
    if (cache[i] < 0) cache[i] = sid (std::to_string (i));
    return cache[i];
}

double strToNum (const std::string& s0)
{
    size_t a = 0, b = s0.size(); while (a < b && std::isspace ((unsigned char) s0[a])) ++a; while (b > a && std::isspace ((unsigned char) s0[b - 1])) --b;
    const std::string s = s0.substr (a, b - a); if (s.empty()) return 0;
    if (s == "Infinity" || s == "+Infinity") return INFINITY; if (s == "-Infinity") return -INFINITY;
    char* e = nullptr; const double v = std::strtod (s.c_str(), &e); if (e != s.c_str() + s.size()) return NAN;
    if (s.find_first_of ("xXnN") != std::string::npos) return NAN;   // strtod accepts hex / nan / inf spellings the page's Number() would not (none are used)
    return v;
}

std::string toStr (const V& v)
{
    switch (v.t)
    {
        case V::Undef: return "undefined"; case V::Null: return "null"; case V::Bool: return v.n ? "true" : "false";
        case V::Num: return numToString (v.n); case V::Str: return sstr (v.s); default: break;
    }
    if (auto* a = asArr (v)) { std::string r; for (size_t i = 0; i < a->a.size(); ++i) { if (i) r += ","; if (! a->a[i].isNullish()) r += toStr (a->a[i]); } return r; }
    if (asFn (v)) return "function";
    return "[object Object]";
}

double jspow (double a, double b)
{
    if (b != b) return NAN;
    if (b == 0) return 1;
    if ((a == 1 || a == -1) && std::isinf (b)) return NAN;
    return std::pow (a, b);
}

double mathRound (double x)
{
    if (! std::isfinite (x) || x == 0) return x;
    const double f = std::floor (x);
    double r = (x - f >= 0.5) ? f + 1 : f;
    if (r == 0 && x < 0) r = -0.0;
    return r;
}
double jsRound (double x) { return mathRound (x); }
double imul (double a, double b) { return (double) (int32_t) ((uint32_t) toInt32 (a) * (uint32_t) toInt32 (b)); }
double sign (double x) { return x != x ? NAN : x > 0 ? 1 : x < 0 ? -1 : x; }

static bool arrIndex (const V& key, size_t& i)
{
    if (key.t == V::Num) { if (key.n >= 0 && key.n == std::floor (key.n) && key.n < 4294967295.0) { i = (size_t) key.n; return true; } return false; }
    if (key.t == V::Str) { const auto& s = sstr (key.s); if (s.empty() || s.size() > 10) return false; for (char c : s) if (c < '0' || c > '9') return false; if (s.size() > 1 && s[0] == '0') return false; i = (size_t) std::stoull (s); return true; }
    return false;
}
static const int K_LENGTH = sid ("length"), K_SIZE = sid ("size");

V get (const V& o, const V& key)
{
    if (o.t == V::Ref)
    {
        switch (o.h->k)
        {
            case Heap::Obj: return static_cast<ObjH*> (o.h.get())->get (keyOf (key));
            case Heap::Arr: { auto* a = static_cast<ArrH*> (o.h.get()); size_t i; if (arrIndex (key, i)) return i < a->a.size() ? a->a[i] : V(); if (key.t == V::Str && key.s == K_LENGTH) return V ((double) a->a.size()); return V(); }
            case Heap::F32: { auto* a = static_cast<F32H*> (o.h.get()); size_t i; if (arrIndex (key, i)) return i < a->a.size() ? V ((double) a->a[i]) : V(); if (key.t == V::Str && key.s == K_LENGTH) return V ((double) a->a.size()); return V(); }
            case Heap::F64: { auto* a = static_cast<F64H*> (o.h.get()); size_t i; if (arrIndex (key, i)) return i < a->a.size() ? V (a->a[i]) : V(); if (key.t == V::Str && key.s == K_LENGTH) return V ((double) a->a.size()); return V(); }
            case Heap::Fn: return static_cast<FnH*> (o.h.get())->props.get (keyOf (key));
            case Heap::Set: if (key.t == V::Str && key.s == K_SIZE) return V ((double) static_cast<SetH*> (o.h.get())->a.size()); return V();
            case Heap::Map: if (key.t == V::Str && key.s == K_SIZE) return V ((double) static_cast<MapH*> (o.h.get())->a.size()); return V();
        }
    }
    if (o.t == V::Str) { const auto& s = sstr (o.s); if (key.t == V::Str && key.s == K_LENGTH) return V ((double) s.size()); size_t i; if (arrIndex (key, i) && i < s.size()) return V::str (std::string (1, s[i])); return V(); }
    if (o.isNullish()) throw std::runtime_error ("TypeError: cannot read properties of " + toStr (o));
    return V();
}
V getS (const V& o, int key)
{
    if (o.t == V::Ref && o.h->k == Heap::Obj) return static_cast<ObjH*> (o.h.get())->get (key);
    return get (o, V::strId (key));
}
void set (const V& o, const V& key, const V& v)
{
    if (o.t != V::Ref) { if (o.isNullish()) throw std::runtime_error ("TypeError: cannot set properties of " + toStr (o)); return; }
    switch (o.h->k)
    {
        case Heap::Obj: static_cast<ObjH*> (o.h.get())->set (keyOf (key), v); return;
        case Heap::Arr: { auto* a = static_cast<ArrH*> (o.h.get()); size_t i;
            if (arrIndex (key, i)) { if (i >= a->a.size()) a->a.resize (i + 1); a->a[i] = v; return; }
            if (key.t == V::Str && key.s == K_LENGTH) { a->a.resize ((size_t) std::max (0.0, num (v))); } return; }
        case Heap::F32: { auto* a = static_cast<F32H*> (o.h.get()); size_t i; if (arrIndex (key, i) && i < a->a.size()) a->a[i] = (float) num (v); return; }
        case Heap::F64: { auto* a = static_cast<F64H*> (o.h.get()); size_t i; if (arrIndex (key, i) && i < a->a.size()) a->a[i] = num (v); return; }
        case Heap::Fn: static_cast<FnH*> (o.h.get())->props.set (keyOf (key), v); return;
        default: return;
    }
}
void setS (const V& o, int key, const V& v)
{
    if (o.t == V::Ref && o.h->k == Heap::Obj) { static_cast<ObjH*> (o.h.get())->set (key, v); return; }
    set (o, V::strId (key), v);
}

std::vector<V> iterate (const V& v)
{
    if (auto* a = asArr (v)) return a->a;
    if (auto* a = asF32 (v)) { std::vector<V> r; for (float x : a->a) r.emplace_back ((double) x); return r; }
    if (auto* a = asF64 (v)) { std::vector<V> r; for (double x : a->a) r.emplace_back (x); return r; }
    if (v.t == V::Ref && v.h->k == Heap::Set) return static_cast<SetH*> (v.h.get())->a;
    if (v.t == V::Ref && v.h->k == Heap::Map) { std::vector<V> r; for (auto& e : static_cast<MapH*> (v.h.get())->a) r.push_back (arr ({ e.first, e.second })); return r; }
    throw std::runtime_error ("TypeError: not iterable");
}
std::vector<V> keys (const V& v)
{
    std::vector<V> r;
    if (auto* o = asObj (v))
    {
        std::vector<std::pair<double, int>> ints; std::vector<int> strs;
        for (auto& e : o->p) { size_t i; if (arrIndex (V::strId (e.first), i)) ints.push_back ({ (double) i, e.first }); else strs.push_back (e.first); }
        std::sort (ints.begin(), ints.end());
        for (auto& e : ints) r.push_back (V::strId (e.second)); for (int s : strs) r.push_back (V::strId (s));
    }
    else if (auto* a = asArr (v)) { for (size_t i = 0; i < a->a.size(); ++i) r.push_back (V::str (std::to_string (i))); }
    return r;
}

V newSet (const V& it) { auto h = std::make_shared<SetH>(); if (! it.isNullish()) for (auto& x : iterate (it)) { bool have = false; for (auto& y : h->a) if (sameValueZero (x, y)) { have = true; break; } if (! have) h->a.push_back (x); } return V::ref (h); }
V newMap() { return V::ref (std::make_shared<MapH>()); }
V objectAssign (const V& target, std::initializer_list<V> sources)
{
    for (auto& s : sources) if (auto* o = asObj (s)) for (auto& e : o->p) setS (target, e.first, e.second);
    return target;
}

static const int K_map = sid ("map"), K_filter = sid ("filter"), K_reduce = sid ("reduce"), K_includes = sid ("includes"), K_fill = sid ("fill"), K_slice = sid ("slice"),
                 K_has = sid ("has"), K_get = sid ("get"), K_set = sid ("set"), K_add = sid ("add"), K_push = sid ("push"), K_indexOf = sid ("indexOf"),
                 K_some = sid ("some"), K_every = sid ("every"), K_forEach = sid ("forEach"), K_join = sid ("join");

V callMethod (const V& o, int name, std::initializer_list<V> args)
{
    const V* a = args.size() ? args.begin() : nullptr; const int n = (int) args.size();
    // own function-valued properties first (objects, class instances, ports)
    if (auto* ob = asObj (o)) { V f = ob->get (name); if (asFn (f)) return asFn (f)->f (o, a, n); throw std::runtime_error ("TypeError: " + sstr (name) + " is not a function"); }
    if (auto* fh = asFn (o)) { V f = fh->props.get (name); if (asFn (f)) return asFn (f)->f (o, a, n); }
    if (auto* ar = asArr (o))
    {
        auto cb = [&] (int i) { return arg (a, n, i); };
        if (name == K_map) { std::vector<V> r; r.reserve (ar->a.size()); const V f = cb (0); for (size_t i = 0; i < ar->a.size(); ++i) r.push_back (call (f, V(), { ar->a[i], V ((double) i), o })); return arr (std::move (r)); }
        if (name == K_filter) { std::vector<V> r; const V f = cb (0); for (size_t i = 0; i < ar->a.size(); ++i) if (truthy (call (f, V(), { ar->a[i], V ((double) i), o }))) r.push_back (ar->a[i]); return arr (std::move (r)); }
        if (name == K_reduce)
        {
            const V f = cb (0); size_t i = 0; V acc;
            if (n >= 2) acc = a[1]; else { if (ar->a.empty()) throw std::runtime_error ("TypeError: reduce of empty array"); acc = ar->a[0]; i = 1; }
            for (; i < ar->a.size(); ++i) acc = call (f, V(), { acc, ar->a[i], V ((double) i), o });
            return acc;
        }
        if (name == K_includes) { const V x = cb (0); for (auto& e : ar->a) if (sameValueZero (e, x)) return V (true); return V (false); }
        if (name == K_indexOf) { const V x = cb (0); for (size_t i = 0; i < ar->a.size(); ++i) if (strictEq (ar->a[i], x)) return V ((double) i); return V (-1.0); }
        if (name == K_some) { const V f = cb (0); for (size_t i = 0; i < ar->a.size(); ++i) if (truthy (call (f, V(), { ar->a[i], V ((double) i), o }))) return V (true); return V (false); }
        if (name == K_every) { const V f = cb (0); for (size_t i = 0; i < ar->a.size(); ++i) if (! truthy (call (f, V(), { ar->a[i], V ((double) i), o }))) return V (false); return V (true); }
        if (name == K_forEach) { const V f = cb (0); for (size_t i = 0; i < ar->a.size(); ++i) call (f, V(), { ar->a[i], V ((double) i), o }); return V(); }
        if (name == K_push) { for (int i = 0; i < n; ++i) ar->a.push_back (a[i]); return V ((double) ar->a.size()); }
        if (name == K_fill) { for (auto& e : ar->a) e = cb (0); return o; }
        if (name == K_join) { const std::string sep = n ? toStr (a[0]) : ","; std::string r; for (size_t i = 0; i < ar->a.size(); ++i) { if (i) r += sep; if (! ar->a[i].isNullish()) r += toStr (ar->a[i]); } return V::str (r); }
        if (name == K_slice)
        {
            const double L = (double) ar->a.size(); double s = n > 0 ? num (a[0]) : 0, e = n > 1 && ! a[1].isUndef() ? num (a[1]) : L;
            s = s != s ? 0 : s < 0 ? std::max (0.0, L + std::trunc (s)) : std::min (L, std::trunc (s)); e = e != e ? 0 : e < 0 ? std::max (0.0, L + std::trunc (e)) : std::min (L, std::trunc (e));
            std::vector<V> r; for (double i = s; i < e; ++i) r.push_back (ar->a[(size_t) i]); return arr (std::move (r));
        }
    }
    if (auto* t = asF32 (o)) { if (name == K_fill) { const float v = (float) num (arg (a, n, 0)); std::fill (t->a.begin(), t->a.end(), v); return o; } }
    if (auto* t = asF64 (o)) { if (name == K_fill) { const double v = num (arg (a, n, 0)); std::fill (t->a.begin(), t->a.end(), v); return o; } }
    if (o.t == V::Ref && o.h->k == Heap::Set)
    {
        auto* s = static_cast<SetH*> (o.h.get());
        if (name == K_has) { const V x = arg (a, n, 0); for (auto& e : s->a) if (sameValueZero (e, x)) return V (true); return V (false); }
        if (name == K_add) { const V x = arg (a, n, 0); for (auto& e : s->a) if (sameValueZero (e, x)) return o; s->a.push_back (x); return o; }
    }
    if (o.t == V::Ref && o.h->k == Heap::Map)
    {
        auto* m = static_cast<MapH*> (o.h.get()); const V k = arg (a, n, 0);
        if (name == K_get) { for (auto& e : m->a) if (sameValueZero (e.first, k)) return e.second; return V(); }
        if (name == K_has) { for (auto& e : m->a) if (sameValueZero (e.first, k)) return V (true); return V (false); }
        if (name == K_set) { for (auto& e : m->a) if (sameValueZero (e.first, k)) { e.second = arg (a, n, 1); return o; } m->a.push_back ({ k, arg (a, n, 1) }); return o; }
    }
    throw std::runtime_error ("TypeError: unsupported method " + sstr (name));
}

// ---------- JSON data literals ----------
namespace
{
struct JP
{
    const std::string& t; size_t i = 0;
    void ws() { while (i < t.size() && std::isspace ((unsigned char) t[i])) ++i; }
    std::string str()
    {
        std::string o; ++i;
        while (i < t.size() && t[i] != '"')
        {
            if (t[i] == '\\')
            {
                ++i; const char c = t[i++];
                switch (c)
                {
                    case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                    case 'u': { unsigned cp = (unsigned) std::stoul (t.substr (i, 4), nullptr, 16); i += 4;
                        if (cp >= 0xD800 && cp < 0xDC00 && i + 6 <= t.size() && t[i] == '\\' && t[i + 1] == 'u') { const unsigned lo = (unsigned) std::stoul (t.substr (i + 2, 4), nullptr, 16); i += 6; cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); }
                        if (cp < 0x80) o += (char) cp; else if (cp < 0x800) { o += (char) (0xC0 | (cp >> 6)); o += (char) (0x80 | (cp & 63)); }
                        else if (cp < 0x10000) { o += (char) (0xE0 | (cp >> 12)); o += (char) (0x80 | ((cp >> 6) & 63)); o += (char) (0x80 | (cp & 63)); }
                        else { o += (char) (0xF0 | (cp >> 18)); o += (char) (0x80 | ((cp >> 12) & 63)); o += (char) (0x80 | ((cp >> 6) & 63)); o += (char) (0x80 | (cp & 63)); }
                        break; }
                    default: o += c;
                }
            }
            else o += t[i++];
        }
        ++i; return o;
    }
    V val()
    {
        ws(); const char c = t[i];
        if (c == '{') { ++i; V o = obj(); ws(); if (t[i] == '}') { ++i; return o; } for (;;) { ws(); const std::string k = str(); ws(); ++i; setS (o, sid (k), val()); ws(); if (t[i] == ',') { ++i; continue; } ++i; break; } return o; }
        if (c == '[') { ++i; std::vector<V> a; ws(); if (t[i] == ']') { ++i; return arr (); } for (;;) { a.push_back (val()); ws(); if (t[i] == ',') { ++i; continue; } ++i; break; } return arr (std::move (a)); }
        if (c == '"') return V::str (str());
        if (! t.compare (i, 4, "true")) { i += 4; return V (true); }
        if (! t.compare (i, 5, "false")) { i += 5; return V (false); }
        if (! t.compare (i, 4, "null")) { i += 4; return V::null(); }
        char* e = nullptr; const double d = std::strtod (t.c_str() + i, &e); i = (size_t) (e - t.c_str()); return V (d);
    }
};
}
V jsonToV (const std::string& json) { JP p { json }; return p.val(); }
} // namespace jsrt
