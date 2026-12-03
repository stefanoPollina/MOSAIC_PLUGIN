#pragma once
/* jsrt: a small runtime with JavaScript's value semantics, for Formula's processor converted from the page by tools/js2cpp.js.
   Numbers are doubles, typed arrays round as the browser's do, objects keep insertion order, and every operator follows the
   language rules the page's code relies on (ToNumber, ToBoolean, ===, ??, ||, &&, +, %, **). Values are reference counted. */
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <stdexcept>

namespace jsrt
{
struct Heap;
using HeapPtr = std::shared_ptr<Heap>;

// interned strings: a value holds an id
struct Strings
{
    std::vector<std::string> s; std::unordered_map<std::string, int> ids;
    int id (const std::string& x) { auto it = ids.find (x); if (it != ids.end()) return it->second; s.push_back (x); return ids[x] = (int) s.size() - 1; }
    static Strings& get() { static Strings S; return S; }
};
inline int sid (const std::string& x) { return Strings::get().id (x); }
inline const std::string& sstr (int i) { return Strings::get().s[(size_t) i]; }

struct V
{
    enum T : uint8_t { Undef, Null, Num, Bool, Str, Ref } t = Undef;
    double n = 0; int s = 0; HeapPtr h;
    V() = default;
    V (double x) : t (Num), n (x) {}
    V (int x) : t (Num), n (x) {}
    V (bool b) : t (Bool), n (b ? 1 : 0) {}
    static V null() { V v; v.t = Null; return v; }
    static V str (const std::string& x) { V v; v.t = Str; v.s = sid (x); return v; }
    static V strId (int i) { V v; v.t = Str; v.s = i; return v; }
    static V ref (HeapPtr p) { V v; v.t = Ref; v.h = std::move (p); return v; }
    bool isUndef() const { return t == Undef; }
    bool isNullish() const { return t == Undef || t == Null; }
    bool isNum() const { return t == Num; }
};

struct Heap
{
    enum K : uint8_t { Obj, Arr, F32, F64, Fn, Set, Map } k;
    explicit Heap (K kk) : k (kk) {}
    virtual ~Heap() = default;
};
struct ObjH : Heap
{
    std::vector<std::pair<int, V>> p;   // insertion order, like the page's objects
    std::unique_ptr<std::unordered_map<int, uint32_t>> idx;   // large objects (a voice's state): key -> place in p
    static constexpr size_t kIndexFrom = 12;
    ObjH() : Heap (Obj) {}
    V* find (int key)
    {
        if (idx) { auto it = idx->find (key); return it == idx->end() ? nullptr : &p[it->second].second; }
        for (auto& e : p) if (e.first == key) return &e.second;
        return nullptr;
    }
    V get (int key) { auto* x = find (key); return x ? *x : V(); }
    void set (int key, const V& v)
    {
        if (auto* x = find (key)) { *x = v; return; }
        p.emplace_back (key, v);
        if (idx) (*idx)[key] = (uint32_t) (p.size() - 1);
        else if (p.size() >= kIndexFrom)
        {
            idx = std::make_unique<std::unordered_map<int, uint32_t>>(); idx->reserve (32);
            for (uint32_t i = 0; i < (uint32_t) p.size(); ++i) (*idx)[p[i].first] = i;
        }
    }
};
struct ArrH : Heap { std::vector<V> a; ArrH() : Heap (Arr) {} };
struct F32H : Heap { std::vector<float> a; F32H() : Heap (F32) {} };
struct F64H : Heap { std::vector<double> a; F64H() : Heap (F64) {} };
using Native = std::function<V (const V& self, const V* args, int n)>;
struct FnH : Heap { Native f; ObjH props; FnH() : Heap (Fn) {} };
struct SetH : Heap { std::vector<V> a; SetH() : Heap (Set) {} };
struct MapH : Heap { std::vector<std::pair<V, V>> a; MapH() : Heap (Map) {} };

inline ObjH* asObj (const V& v) { return v.t == V::Ref && v.h->k == Heap::Obj ? static_cast<ObjH*> (v.h.get()) : nullptr; }
inline ArrH* asArr (const V& v) { return v.t == V::Ref && v.h->k == Heap::Arr ? static_cast<ArrH*> (v.h.get()) : nullptr; }
inline F32H* asF32 (const V& v) { return v.t == V::Ref && v.h->k == Heap::F32 ? static_cast<F32H*> (v.h.get()) : nullptr; }
inline F64H* asF64 (const V& v) { return v.t == V::Ref && v.h->k == Heap::F64 ? static_cast<F64H*> (v.h.get()) : nullptr; }
inline FnH* asFn (const V& v) { return v.t == V::Ref && v.h->k == Heap::Fn ? static_cast<FnH*> (v.h.get()) : nullptr; }

inline V obj() { return V::ref (std::make_shared<ObjH>()); }
inline V arr (std::vector<V> a = {}) { auto h = std::make_shared<ArrH>(); h->a = std::move (a); return V::ref (h); }
inline V fn (Native f) { auto h = std::make_shared<FnH>(); h->f = std::move (f); return V::ref (h); }
inline V f32 (double n) { auto h = std::make_shared<F32H>(); h->a.assign ((size_t) std::max (0.0, n == n ? n : 0), 0.f); return V::ref (h); }
inline V f64 (double n) { auto h = std::make_shared<F64H>(); h->a.assign ((size_t) std::max (0.0, n == n ? n : 0), 0.0); return V::ref (h); }

// ---------- conversions ----------
std::string numToString (double x);
double strToNum (const std::string& s);
inline double num (const V& v)
{
    switch (v.t) { case V::Num: case V::Bool: return v.n; case V::Null: return 0; case V::Undef: return NAN; case V::Str: return strToNum (sstr (v.s)); default: break; }
    if (auto* a = asArr (v)) { if (a->a.empty()) return 0; if (a->a.size() == 1) return num (a->a[0]); }
    return NAN;
}
inline bool truthy (const V& v)
{
    switch (v.t) { case V::Num: return v.n != 0 && v.n == v.n; case V::Bool: return v.n != 0; case V::Str: return ! sstr (v.s).empty(); case V::Ref: return true; default: return false; }
}
std::string toStr (const V& v);
int intKey (double x);   // property key id of a whole number (cached)
inline int keyOf (const V& k)
{
    if (k.t == V::Str) return k.s;
    if (k.t == V::Num && k.n >= 0 && k.n < 65536 && k.n == (double) (int) k.n) return intKey (k.n);
    return sid (toStr (k));
}

// ---------- operators ----------
inline V add (const V& a, const V& b)
{
    if (a.t == V::Num && b.t == V::Num) return V (a.n + b.n);
    if (a.t == V::Str || b.t == V::Str || (a.t == V::Ref && ! asFn (a)) || (b.t == V::Ref && ! asFn (b))) return V::str (toStr (a) + toStr (b));
    return V (num (a) + num (b));
}
inline double jsmod (double a, double b) { return std::fmod (a, b); }
double jspow (double a, double b);
inline bool strictEq (const V& a, const V& b)
{
    if (a.t != b.t) return false;
    switch (a.t) { case V::Undef: case V::Null: return true; case V::Num: case V::Bool: return a.n == b.n; case V::Str: return a.s == b.s; case V::Ref: return a.h == b.h; }
    return false;
}
inline bool lt (const V& a, const V& b)
{
    if (a.t == V::Str && b.t == V::Str) return sstr (a.s) < sstr (b.s);
    const double x = num (a), y = num (b); return x < y;
}
inline int32_t toInt32 (double x) { if (! std::isfinite (x)) return 0; double m = std::fmod (std::trunc (x), 4294967296.0); if (m < 0) m += 4294967296.0; return (int32_t) (uint32_t) m; }
inline uint32_t toUint32 (double x) { return (uint32_t) toInt32 (x); }
double jsRound (double x);
inline bool sameValueZero (const V& a, const V& b) { if (a.t == V::Num && b.t == V::Num && a.n != a.n && b.n != b.n) return true; return strictEq (a, b); }

// ---------- properties ----------
V get (const V& o, const V& key);
V getS (const V& o, int key);               // o.name
void set (const V& o, const V& key, const V& v);
void setS (const V& o, int key, const V& v);
inline V getI (const V& o, double i)        // o[i] with a number
{
    if (auto* a = asArr (o)) { if (i >= 0 && i < (double) a->a.size() && i == std::floor (i)) return a->a[(size_t) i]; return V(); }
    if (auto* a = asF32 (o)) { if (i >= 0 && i < (double) a->a.size() && i == std::floor (i)) return V ((double) a->a[(size_t) i]); return V(); }
    if (auto* a = asF64 (o)) { if (i >= 0 && i < (double) a->a.size() && i == std::floor (i)) return V (a->a[(size_t) i]); return V(); }
    return get (o, V (i));
}

// ---------- calls ----------
inline V call (const V& f, const V& self, std::initializer_list<V> args)
{
    auto* h = asFn (f); if (! h) throw std::runtime_error ("TypeError: not a function");
    return h->f (self, args.size() ? args.begin() : nullptr, (int) args.size());
}
inline V arg (const V* a, int n, int i) { return i < n ? a[i] : V(); }
V callMethod (const V& o, int name, std::initializer_list<V> args);   // builtins: map filter reduce includes fill slice has get set ...

// ---------- builtins ----------
V jsonToV (const std::string& json);   // data literals from the page
V newSet (const V& iterable);
V newMap();
V objectAssign (const V& target, std::initializer_list<V> sources);
inline bool isFiniteNum (const V& v) { return v.t == V::Num && std::isfinite (v.n); }   // Number.isFinite: no coercion
double mathRound (double x);
double imul (double a, double b);
double sign (double x);
std::vector<V> iterate (const V& v);   // for..of
std::vector<V> keys (const V& v);      // for..in

// property-name ids used by the converted code
#define JS_KEY(name) ([]() -> int { static const int id = ::jsrt::sid (name); return id; }())
} // namespace jsrt
