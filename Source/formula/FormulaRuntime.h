#pragma once
/* Helpers the converted Formula processor (FormulaGen.cpp, from tools/js2cpp.js) calls, beyond jsrt's core. */
#include "jsrt.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace flab
{
extern double flab_sampleRate, flab_currentTime;
// new Function(params..., body): the page compiles two kinds of maths expression this way (boutique voices and temporal
// formulas). FormulaExpr.cpp compiles the returned expression with the same semantics.
jsrt::V flab_newFunction (std::initializer_list<jsrt::V> args);
void initGlobals();
jsrt::V newLab();
jsrt::V getGlobal (const std::string& name);   // the page's top-level functions and data, by name
}

inline bool jsrt_truthyN (double x) { return x != 0 && x == x; }
inline double jsrt_max (std::initializer_list<double> a)
{
    double r = -INFINITY;
    for (double x : a) { if (x != x) return NAN; if (x > r || (x == 0 && r == 0 && ! std::signbit (x))) r = x; }
    return r;
}
inline double jsrt_min (std::initializer_list<double> a)
{
    double r = INFINITY;
    for (double x : a) { if (x != x) return NAN; if (x < r || (x == 0 && r == 0 && std::signbit (x))) r = x; }
    return r;
}
double jsrt_hypot (std::initializer_list<double> a);
inline double jsrt_fround (double x) { return (double) (float) x; }
double jsrt_random();
inline jsrt::V jsrt_mkobj (std::initializer_list<std::pair<int, jsrt::V>> p)
{
    auto h = std::make_shared<jsrt::ObjH>(); h->p.reserve (p.size());
    for (auto& e : p) h->set (e.first, e.second);
    return jsrt::V::ref (h);
}
inline jsrt::V jsrt_setS (const jsrt::V& o, int k, const jsrt::V& v) { jsrt::setS (o, k, v); return v; }
inline jsrt::V jsrt_set (const jsrt::V& o, const jsrt::V& k, const jsrt::V& v) { jsrt::set (o, k, v); return v; }
inline bool jsrt_cmpLT (const jsrt::V& a, const jsrt::V& b) { if (a.t == jsrt::V::Str && b.t == jsrt::V::Str) return jsrt::sstr (a.s) < jsrt::sstr (b.s); return jsrt::num (a) < jsrt::num (b); }
inline bool jsrt_cmpGT (const jsrt::V& a, const jsrt::V& b) { if (a.t == jsrt::V::Str && b.t == jsrt::V::Str) return jsrt::sstr (a.s) > jsrt::sstr (b.s); return jsrt::num (a) > jsrt::num (b); }
inline bool jsrt_cmpLE (const jsrt::V& a, const jsrt::V& b) { if (a.t == jsrt::V::Str && b.t == jsrt::V::Str) return jsrt::sstr (a.s) <= jsrt::sstr (b.s); return jsrt::num (a) <= jsrt::num (b); }
inline bool jsrt_cmpGE (const jsrt::V& a, const jsrt::V& b) { if (a.t == jsrt::V::Str && b.t == jsrt::V::Str) return jsrt::sstr (a.s) >= jsrt::sstr (b.s); return jsrt::num (a) >= jsrt::num (b); }
inline bool jsrt_looseEq (const jsrt::V& a, const jsrt::V& b)
{
    if (a.isNullish() || b.isNullish()) return a.isNullish() && b.isNullish();
    if (a.t == b.t) return jsrt::strictEq (a, b);
    if (a.t == jsrt::V::Ref || b.t == jsrt::V::Ref) return false;
    return jsrt::num (a) == jsrt::num (b);
}
inline bool jsrt_in (const jsrt::V& k, const jsrt::V& o) { if (auto* ob = jsrt::asObj (o)) return ob->find (jsrt::keyOf (k)) != nullptr; return ! jsrt::get (o, k).isUndef(); }
inline bool jsrt_isNaNNoCoerce (const jsrt::V& v) { return v.t == jsrt::V::Num && v.n != v.n; }
inline bool jsrt_isInteger (const jsrt::V& v) { return v.t == jsrt::V::Num && std::isfinite (v.n) && v.n == std::floor (v.n); }
jsrt::V jsrt_typeof (const jsrt::V& v);
jsrt::V jsrt_mathFn (const char* name);   // Math.sin etc. as a value (rare)
