// node tools/js2cpp.js formula_worklet.js out.cpp
// Converts the page's Formula processor (the module it builds for its AudioWorklet) into C++ on jsrt (Source/formula/jsrt.h).
// Semantics follow the language rules the page relies on; numeric expressions stay as C++ doubles, values that may be anything
// else use jsrt::V. Local helpers that are only ever called become plain C++ lambdas; closures that escape box what they capture.
'use strict';
const acorn = require(process.env.ACORN || '/opt/npm-tools/node_modules/acorn');
const fs = require('fs');
const src = fs.readFileSync(process.argv[2], 'utf8');
const ast = acorn.parse(src, { ecmaVersion: 2022, sourceType: 'script' });

const MATH1 = { sin: 'std::sin', cos: 'std::cos', tan: 'std::tan', tanh: 'std::tanh', exp: 'std::exp', log: 'std::log', abs: 'std::fabs', floor: 'std::floor', ceil: 'std::ceil',
  sqrt: 'std::sqrt', asin: 'std::asin', acos: 'std::acos', atan: 'std::atan', sinh: 'std::sinh', cosh: 'std::cosh', log2: 'std::log2', log10: 'std::log10', trunc: 'std::trunc',
  round: 'jsrt::mathRound', sign: 'jsrt::sign', cbrt: 'std::cbrt', expm1: 'std::expm1', log1p: 'std::log1p', asinh: 'std::asinh', acosh: 'std::acosh', atanh: 'std::atanh', fround: 'jsrt_fround' };
const MATHN = { pow: 'jsrt::jspow', atan2: 'std::atan2', imul: 'jsrt::imul', max: 'jsrt_max', min: 'jsrt_min', hypot: 'jsrt_hypot' };
const MATHC = { PI: 'M_PI', E: 'M_E', SQRT2: 'M_SQRT2', LN2: 'M_LN2', LN10: 'M_LN10', LOG2E: 'M_LOG2E', LOG10E: 'M_LOG10E', SQRT1_2: 'M_SQRT1_2' };
const CPP_RESERVED = new Set(['new', 'delete', 'int', 'double', 'float', 'char', 'long', 'short', 'auto', 'register', 'template', 'typename', 'class', 'struct', 'union', 'namespace', 'operator', 'private', 'public', 'protected', 'friend', 'virtual', 'inline', 'signed', 'unsigned', 'sizeof', 'static', 'extern', 'goto', 'asm', 'bool', 'and', 'or', 'not', 'xor', 'mutable', 'explicit', 'volatile']);

// ---------- pass 1: scopes and bindings ----------
let uid = 0;
class Binding { constructor(name, kind, fnNode) { this.name = name; this.kind = kind; this.fn = fnNode; this.id = ++uid; this.boxed = false; this.refs = []; this.assigned = 0; this.mathAlias = null; this.directFn = null; this.cname = 'v_' + name.replace(/\$/g, '_S_') + '_' + this.id; } }
const globals = new Map();     // top-level names
const scopeOf = new Map();     // node -> Map(name -> Binding)
const refBinding = new Map();  // Identifier node -> Binding
const fnParent = new Map();    // function node -> enclosing function node
const isFn = (n) => n && (n.type === 'FunctionDeclaration' || n.type === 'FunctionExpression' || n.type === 'ArrowFunctionExpression');

function declarePattern(p, scope, kind, fnNode, out) {
  if (!p) return;
  if (p.type === 'Identifier') { const b = new Binding(p.name, kind, fnNode); scope.set(p.name, b); refBinding.set(p, b); out && out.push(b); }
  else if (p.type === 'ObjectPattern') p.properties.forEach((q) => declarePattern(q.value, scope, kind, fnNode, out));
  else if (p.type === 'ArrayPattern') p.elements.forEach((q) => declarePattern(q, scope, kind, fnNode, out));
  else if (p.type === 'AssignmentPattern') declarePattern(p.left, scope, kind, fnNode, out);
}
// top level
for (const s of ast.body) {
  if (s.type === 'VariableDeclaration') s.declarations.forEach((d) => { const b = new Binding(d.id.name, 'global', null); b.cname = 'G_' + d.id.name; globals.set(d.id.name, b); refBinding.set(d.id, b); });
  else if (s.type === 'FunctionDeclaration') { const b = new Binding(s.id.name, 'gfn', null); b.cname = 'G_' + s.id.name; b.node = s; globals.set(s.id.name, b); refBinding.set(s.id, b); }
  else if (s.type === 'ClassDeclaration') { const b = new Binding(s.id.name, 'class', null); b.cname = 'G_' + s.id.name; b.node = s; globals.set(s.id.name, b); }
}
const BUILTIN = new Set(['Math', 'Number', 'Object', 'Float32Array', 'Float64Array', 'Set', 'Map', 'Function', 'Array', 'undefined', 'NaN', 'Infinity', 'sampleRate', 'currentTime', 'isFinite', 'registerProcessor', 'AudioWorkletProcessor', 'JSON', 'Error', 'isNaN', 'parseFloat', 'parseInt', 'String']);

function walkScopes(node, scopes, fnNode) {
  if (!node || typeof node.type !== 'string') return;
  const lookup = (name) => { for (let i = scopes.length - 1; i >= 0; i--) if (scopes[i].has(name)) return scopes[i].get(name); return globals.get(name) || null; };
  const visit = (n, sc, fn) => walkScopes(n, sc, fn);
  switch (node.type) {
    case 'FunctionDeclaration': case 'FunctionExpression': case 'ArrowFunctionExpression': {
      fnParent.set(node, fnNode);
      const sc = new Map(); scopeOf.set(node, sc);
      if (node.type === 'FunctionExpression' && node.id) { const b = new Binding(node.id.name, 'selfname', node); sc.set(node.id.name, b); refBinding.set(node.id, b); }
      node.params.forEach((p) => declarePattern(p, sc, 'param', node));
      const ns = scopes.concat([sc]);
      node.params.forEach((p) => { if (p.type === 'AssignmentPattern') visit(p.right, ns, node); });
      if (node.body.type === 'BlockStatement') { hoistFns(node.body.body, sc, node); node.body.body.forEach((s) => visit(s, ns, node)); }
      else visit(node.body, ns, node);
      return;
    }
    case 'BlockStatement': { const sc = new Map(); scopeOf.set(node, sc); hoistFns(node.body, sc, fnNode); const ns = scopes.concat([sc]); node.body.forEach((s) => visit(s, ns, fnNode)); return; }
    case 'ForStatement': case 'ForOfStatement': case 'ForInStatement': {
      const sc = new Map(); scopeOf.set(node, sc); const ns = scopes.concat([sc]);
      const init = node.init || node.left;
      if (init && init.type === 'VariableDeclaration') init.declarations.forEach((d) => { if (d.init) visit(d.init, ns, fnNode); declarePattern(d.id, sc, init.kind, fnNode); });
      else if (init) visit(init, ns, fnNode);
      if (node.right) visit(node.right, scopes, fnNode);
      if (node.test) visit(node.test, ns, fnNode); if (node.update) visit(node.update, ns, fnNode);
      visit(node.body, ns, fnNode); return;
    }
    case 'SwitchStatement': { visit(node.discriminant, scopes, fnNode); const sc = new Map(); scopeOf.set(node, sc); const ns = scopes.concat([sc]);
      node.cases.forEach((c) => { if (c.test) visit(c.test, ns, fnNode); c.consequent.forEach((s) => visit(s, ns, fnNode)); }); return; }
    case 'CatchClause': { const sc = new Map(); scopeOf.set(node, sc); if (node.param) declarePattern(node.param, sc, 'let', fnNode); visit(node.body, scopes.concat([sc]), fnNode); return; }
    case 'VariableDeclaration': {
      const sc = scopes[scopes.length - 1];
      node.declarations.forEach((d) => { if (d.init) visit(d.init, scopes, fnNode); if (scopes.length) declarePattern(d.id, sc, node.kind, fnNode); else declarePatternDefaults(d.id, scopes, fnNode); });
      return;
    }
    case 'Identifier': {
      if (refBinding.has(node)) return;
      const b = lookup(node.name);
      if (b) { refBinding.set(node, b); b.refs.push({ node, fn: fnNode }); }
      else if (!BUILTIN.has(node.name)) throw new Error('unresolved identifier ' + node.name + ' at ' + node.start);
      return;
    }
    case 'MemberExpression': visit(node.object, scopes, fnNode); if (node.computed) visit(node.property, scopes, fnNode); return;
    case 'Property': if (node.computed) visit(node.key, scopes, fnNode); visit(node.value, scopes, fnNode); return;
    case 'MethodDefinition': visit(node.value, scopes, fnNode); return;
    case 'LabeledStatement': visit(node.body, scopes, fnNode); return;
    case 'BreakStatement': case 'ContinueStatement': return;
  }
  for (const k in node) { if (k === 'start' || k === 'end') continue; const v = node[k]; if (Array.isArray(v)) v.forEach((c) => visit(c, scopes, fnNode)); else if (v && typeof v.type === 'string') visit(v, scopes, fnNode); }
}
function declarePatternDefaults(p, scopes, fn) { if (p && p.type === 'ObjectPattern') p.properties.forEach((q) => { if (q.value.type === 'AssignmentPattern') walkScopes(q.value.right, scopes, fn); }); }
function hoistFns(stmts, sc, fnNode) { for (const s of stmts) if (s.type === 'FunctionDeclaration') { const b = new Binding(s.id.name, 'let', fnNode); b.node = s; sc.set(s.id.name, b); refBinding.set(s.id, b); } }

for (const s of ast.body) walkScopes(s, [], null);

// assignments, math aliases and direct (call-only) local lambdas
(function markAssign(node) {
  if (!node || typeof node.type !== 'string') return;
  if (node.type === 'AssignmentExpression' || node.type === 'UpdateExpression') { const t = node.type === 'AssignmentExpression' ? node.left : node.argument; if (t.type === 'Identifier') { const b = refBinding.get(t); if (b) b.assigned++; } }
  for (const k in node) { if (k === 'start' || k === 'end') continue; const v = node[k]; if (Array.isArray(v)) v.forEach(markAssign); else if (v && typeof v.type === 'string') markAssign(v); }
})(ast);
const parentOf = new Map();
(function link(node, p) { if (!node || typeof node.type !== 'string') return; parentOf.set(node, p); for (const k in node) { if (k === 'start' || k === 'end') continue; const v = node[k]; if (Array.isArray(v)) v.forEach((c) => link(c, node)); else if (v && typeof v.type === 'string') link(v, node); } })(ast, null);
(function aliases(node) {
  if (!node || typeof node.type !== 'string') return;
  if (node.type === 'VariableDeclarator' && node.init) {
    if (node.id.type === 'Identifier') {
      const b = refBinding.get(node.id);
      if (b && b.kind !== 'global' && !b.assigned) {
        const i = node.init;
        if (i.type === 'MemberExpression' && !i.computed && i.object.type === 'Identifier' && i.object.name === 'Math' && (MATH1[i.property.name] || MATHN[i.property.name])) b.mathAlias = i.property.name;
        else if ((i.type === 'ArrowFunctionExpression' || i.type === 'FunctionExpression') && b.refs.every((r) => { const p = parentOf.get(r.node); return p && p.type === 'CallExpression' && p.callee === r.node; })) { b.directFn = i; i.direct = true; }
      }
    } else if (node.id.type === 'ObjectPattern' && node.init.type === 'Identifier' && node.init.name === 'Math') {
      node.id.properties.forEach((q) => { const b = refBinding.get(q.value); if (b) { if (MATH1[q.key.name] || MATHN[q.key.name]) b.mathAlias = q.key.name; else if (MATHC[q.key.name]) b.mathConst = q.key.name; } });
      node.mathPattern = true;
    }
  }
  for (const k in node) { if (k === 'start' || k === 'end') continue; const v = node[k]; if (Array.isArray(v)) v.forEach(aliases); else if (v && typeof v.type === 'string') aliases(v); }
})(ast);
// a binding read from inside an escaping closure (one that is not a direct lambda) lives in a box
for (const b of new Set(refBinding.values())) {
  if (b.kind === 'global' || b.kind === 'gfn' || b.kind === 'class' || b.mathAlias || b.mathConst) continue;
  for (const r of b.refs) { let f = r.fn; while (f && f !== b.fn) { if (!f.direct) { b.boxed = true; break; } f = fnParent.get(f); } if (b.boxed) break; }
  if (b.directFn && b.boxed) { b.directFn.direct = false; b.directFn = null; }
}

// ---------- pass 2: code generation ----------
// expressions return { c: code, k: 'n' (double) | 'b' (bool) | 'v' (jsrt::V) }
const N = (c) => ({ c, k: 'n' }), B = (c) => ({ c, k: 'b' }), Vv = (c) => ({ c, k: 'v' });
const toV = (e) => e.k === 'v' ? e.c : e.k === 'n' ? `jsrt::V(${e.c})` : `jsrt::V((bool)(${e.c}))`;
const toN = (e) => e.k === 'n' ? e.c : e.k === 'b' ? `((double)(${e.c}))` : `jsrt::num(${e.c})`;
const toB = (e) => e.k === 'b' ? e.c : e.k === 'n' ? `jsrt_truthyN(${e.c})` : `jsrt::truthy(${e.c})`;
const keyId = (name) => `JS_KEY(${JSON.stringify(name)})`;
let tmpN = 0; const tmp = () => '_t' + (++tmpN);
let selfName = 'self';

function bindingRef(b) { return b.boxed ? `(*${b.cname})` : b.cname; }

function expr(n) {
  switch (n.type) {
    case 'Literal':
      if (typeof n.value === 'number') return N(Number.isFinite(n.value) ? numLit(n.value) : (n.value > 0 ? 'INFINITY' : '-INFINITY'));
      if (typeof n.value === 'boolean') return B(n.value ? 'true' : 'false');
      if (typeof n.value === 'string') return Vv(`jsrt::V::strId(${keyId(n.value)})`);
      if (n.value === null) return Vv('jsrt::V::null()');
      throw new Error('literal ' + n.raw);
    case 'Identifier': {
      if (n.name === 'undefined') return Vv('jsrt::V()');
      if (n.name === 'NaN') return N('NAN'); if (n.name === 'Infinity') return N('INFINITY');
      if (n.name === 'sampleRate') return N('flab_sampleRate');
      if (n.name === 'currentTime') return N('flab_currentTime');
      const b = refBinding.get(n); if (!b) throw new Error('unbound ' + n.name);
      if (b.mathConst) return N(MATHC[b.mathConst]);
      if (b.mathAlias) return Vv(`jsrt_mathFn(${JSON.stringify(b.mathAlias)})`);
      if (b.directFn) throw new Error('direct lambda used as value: ' + n.name);
      return Vv(bindingRef(b));
    }
    case 'ThisExpression': return Vv(selfName);
    case 'TemplateLiteral': { let parts = []; n.quasis.forEach((q, i) => { parts.push(`jsrt::V::str(${JSON.stringify(q.value.cooked)})`); if (i < n.expressions.length) parts.push(toV(expr(n.expressions[i]))); });
      return Vv(parts.reduce((a, b) => `jsrt::add(${a}, ${b})`)); }
    case 'ArrayExpression': return Vv(`jsrt::arr({${n.elements.map((e) => toV(expr(e))).join(', ')}})`);
    case 'ObjectExpression': {
      if (n.properties.some((p) => p.type === 'SpreadElement')) {
        const t = tmp(); let code = `[&]{ jsrt::V ${t} = jsrt::obj(); `;
        for (const p of n.properties) { if (p.type === 'SpreadElement') code += `jsrt::objectAssign(${t}, {${toV(expr(p.argument))}}); `; else code += `jsrt::setS(${t}, ${keyId(propName(p))}, ${toV(propValue(p))}); `; }
        return Vv(code + `return ${t}; }()`);
      }
      return Vv(`jsrt_mkobj({${n.properties.map((p) => `{${keyId(propName(p))}, ${toV(propValue(p))}}`).join(', ')}})`);
    }
    case 'FunctionExpression': case 'ArrowFunctionExpression': return Vv(closure(n));
    case 'UnaryExpression': {
      const a = expr(n.argument);
      switch (n.operator) {
        case '-': return N(`(-${toN(a)})`); case '+': return N(toN(a)); case '!': return B(`(!${toB(a)})`);
        case '~': return N(`((double)~jsrt::toInt32(${toN(a)}))`); case 'void': return Vv(`((void)(${a.c}), jsrt::V())`);
        case 'typeof': return Vv(`jsrt_typeof(${toV(a)})`);
      }
      throw new Error('unary ' + n.operator);
    }
    case 'UpdateExpression': return update(n);
    case 'BinaryExpression': return binary(n.operator, expr(n.left), expr(n.right));
    case 'LogicalExpression': {
      const a = expr(n.left), b = expr(n.right), t = tmp();
      if (n.operator === '&&' && a.k === 'b' && b.k === 'b') return B(`(${a.c} && ${b.c})`);
      if (n.operator === '||' && a.k === 'b' && b.k === 'b') return B(`(${a.c} || ${b.c})`);
      if (n.operator === '||' && a.k === 'n' && b.k === 'n') return N(`[&]{ const double ${t} = ${a.c}; return jsrt_truthyN(${t}) ? ${t} : (double)(${b.c}); }()`);
      if (n.operator === '??' && a.k === 'n') return a;
      const test = n.operator === '&&' ? `jsrt::truthy(${t})` : n.operator === '||' ? `!jsrt::truthy(${t})` : `${t}.isNullish()`;
      return Vv(`[&]{ jsrt::V ${t} = ${toV(a)}; return ${test} ? jsrt::V(${toV(b)}) : ${t}; }()`);
    }
    case 'ConditionalExpression': {
      const t = expr(n.test), a = expr(n.consequent), b = expr(n.alternate);
      if (a.k === 'n' && b.k === 'n') return N(`(${toB(t)} ? (double)(${a.c}) : (double)(${b.c}))`);
      if (a.k === 'b' && b.k === 'b') return B(`(${toB(t)} ? (bool)(${a.c}) : (bool)(${b.c}))`);
      return Vv(`(${toB(t)} ? jsrt::V(${toV(a)}) : jsrt::V(${toV(b)}))`);
    }
    case 'AssignmentExpression': return assign(n);
    case 'SequenceExpression': { const parts = n.expressions.map(expr); const last = parts.pop(); return { c: `(${parts.map((p) => `(void)(${p.c})`).join(', ')}, ${last.c})`, k: last.k }; }
    case 'MemberExpression': return member(n);
    case 'CallExpression': return callExpr(n);
    case 'NewExpression': return newExpr(n);
    case 'ParenthesizedExpression': return expr(n.expression);
  }
  throw new Error('expression type ' + n.type + ' at ' + n.start + ': ' + src.slice(n.start, n.start + 60));
}
function numLit(v) { if (Number.isInteger(v) && Math.abs(v) < 1e15) return v.toFixed(1); let s = String(v); if (!/[.eE]/.test(s)) s += '.0'; if (s.startsWith('.')) s = '0' + s; return s; }
function propName(p) { if (p.computed) throw new Error('computed key'); return p.key.type === 'Identifier' ? p.key.name : String(p.key.value); }
function propValue(p) { return p.shorthand ? expr(p.value) : expr(p.value); }

function binary(op, a, b) {
  switch (op) {
    case '+': if (a.k !== 'v' && b.k !== 'v') return N(`(${toN(a)} + ${toN(b)})`); return Vv(`jsrt::add(${toV(a)}, ${toV(b)})`);
    case '-': return N(`(${toN(a)} - ${toN(b)})`); case '*': return N(`(${toN(a)} * ${toN(b)})`); case '/': return N(`(${toN(a)} / ${toN(b)})`);
    case '%': return N(`std::fmod(${toN(a)}, ${toN(b)})`); case '**': return N(`jsrt::jspow(${toN(a)}, ${toN(b)})`);
    case '<': case '>': case '<=': case '>=':
      if (a.k === 'v' || b.k === 'v') return B(`jsrt_cmp${{ '<': 'LT', '>': 'GT', '<=': 'LE', '>=': 'GE' }[op]}(${toV(a)}, ${toV(b)})`);
      return B(`(${toN(a)} ${op} ${toN(b)})`);
    case '===': case '!==': {
      const neg = op === '!=='; let c;
      if (a.k === 'n' && b.k === 'n') c = `(${a.c} == ${b.c})`;
      else if (a.k === 'b' && b.k === 'b') c = `((bool)(${a.c}) == (bool)(${b.c}))`;
      else if ((a.k === 'n' && b.k === 'b') || (a.k === 'b' && b.k === 'n')) c = 'false';
      else c = `jsrt::strictEq(${toV(a)}, ${toV(b)})`;
      return B(neg ? `(!${c})` : c);
    }
    case '==': case '!=': { const c = `jsrt_looseEq(${toV(a)}, ${toV(b)})`; return B(op === '!=' ? `(!${c})` : c); }
    case '|': return N(`((double)(jsrt::toInt32(${toN(a)}) | jsrt::toInt32(${toN(b)})))`);
    case '&': return N(`((double)(jsrt::toInt32(${toN(a)}) & jsrt::toInt32(${toN(b)})))`);
    case '^': return N(`((double)(jsrt::toInt32(${toN(a)}) ^ jsrt::toInt32(${toN(b)})))`);
    case '<<': return N(`((double)(int32_t)((uint32_t)jsrt::toInt32(${toN(a)}) << (jsrt::toUint32(${toN(b)}) & 31)))`);
    case '>>': return N(`((double)(jsrt::toInt32(${toN(a)}) >> (jsrt::toUint32(${toN(b)}) & 31)))`);
    case '>>>': return N(`((double)(jsrt::toUint32(${toN(a)}) >> (jsrt::toUint32(${toN(b)}) & 31)))`);
    case 'in': return B(`jsrt_in(${toV(a)}, ${toV(b)})`);
  }
  throw new Error('binary ' + op);
}

function member(n) {
  if (!n.computed && n.object.type === 'Identifier' && !refBinding.get(n.object)) {
    if (n.object.name === 'Math' && MATHC[n.property.name]) return N(MATHC[n.property.name]);
    if (n.object.name === 'Math') return Vv(`jsrt_mathFn(${JSON.stringify(n.property.name)})`);
    if (n.object.name === 'Number' && n.property.name === 'EPSILON') return N('2.220446049250313e-16');
    if (n.object.name === 'Number' && n.property.name === 'MAX_VALUE') return N('1.7976931348623157e308');
    if (n.object.name === 'Number' && n.property.name === 'MIN_VALUE') return N('5e-324');
  }
  const o = toV(expr(n.object));
  if (!n.computed) return Vv(`jsrt::getS(${o}, ${keyId(n.property.name)})`);
  const k = expr(n.property);
  if (k.k === 'n') return Vv(`jsrt::getI(${o}, ${k.c})`);
  return Vv(`jsrt::get(${o}, ${toV(k)})`);
}

function args(list) { return list.map((a) => { if (a.type === 'SpreadElement') throw new Error('spread call'); return toV(expr(a)); }); }
function mathCall(name, list) {
  if (MATH1[name]) return N(`${MATH1[name]}(${list[0] ? toN(expr(list[0])) : 'NAN'})`);
  if (name === 'max' || name === 'min' || name === 'hypot') return N(`jsrt_${name}({${list.map((a) => toN(expr(a))).join(', ')}})`);
  if (MATHN[name]) return N(`${MATHN[name]}(${list[0] ? toN(expr(list[0])) : 'NAN'}, ${list[1] ? toN(expr(list[1])) : 'NAN'})`);
  if (name === 'random') return N('jsrt_random()');
  throw new Error('Math.' + name);
}
function callExpr(n) {
  const c = n.callee;
  if (c.type === 'Super') return Vv('jsrt::V()');
  if (c.type === 'MemberExpression' && !c.computed && c.object.type === 'Identifier' && !refBinding.get(c.object)) {
    const o = c.object.name, p = c.property.name;
    if (o === 'Math') return mathCall(p, n.arguments);
    if (o === 'Number' && p === 'isFinite') return B(`jsrt::isFiniteNum(${toV(expr(n.arguments[0]))})`);
    if (o === 'Number' && p === 'isNaN') { const a = expr(n.arguments[0]); return B(a.k === 'n' ? `std::isnan(${a.c})` : `jsrt_isNaNNoCoerce(${toV(a)})`); }
    if (o === 'Number' && p === 'isInteger') return B(`jsrt_isInteger(${toV(expr(n.arguments[0]))})`);
    if (o === 'Object' && p === 'assign') { const a = args(n.arguments); return Vv(`jsrt::objectAssign(${a[0]}, {${a.slice(1).join(', ')}})`); }
    if (o === 'Object' && p === 'keys') return Vv(`jsrt::arr(jsrt::keys(${toV(expr(n.arguments[0]))}))`);
    if (o === 'JSON') throw new Error('JSON call');
  }
  if (c.type === 'Identifier' && !refBinding.get(c)) {
    if (c.name === 'isFinite') return B(`std::isfinite(${toN(expr(n.arguments[0]))})`);
    if (c.name === 'isNaN') return B(`std::isnan(${toN(expr(n.arguments[0]))})`);
    if (c.name === 'Number') return N(n.arguments.length ? toN(expr(n.arguments[0])) : '0.0');
    if (c.name === 'String') return Vv(`jsrt::V::str(jsrt::toStr(${toV(expr(n.arguments[0]))}))`);
    if (c.name === 'registerProcessor') return Vv('jsrt::V()');
    throw new Error('call to builtin ' + c.name);
  }
  if (c.type === 'Identifier') {
    const b = refBinding.get(c);
    if (b.mathAlias) return mathCall(b.mathAlias, n.arguments);
    if (b.directFn) return directCall(b, n.arguments);
    if (b.kind === 'gfn') { const ps = b.node.params, a = args(n.arguments); while (a.length < ps.length) a.push('jsrt::V()'); return Vv(`F_${c.name}(${a.slice(0, Math.max(ps.length, 0)).join(', ')})`); }
    return Vv(`jsrt::call(${bindingRef(b)}, jsrt::V(), {${args(n.arguments).join(', ')}})`);
  }
  if (c.type === 'MemberExpression') {
    const o = toV(expr(c.object)), a = args(n.arguments);
    if (!c.computed) return Vv(`jsrt::callMethod(${o}, ${keyId(c.property.name)}, {${a.join(', ')}})`);
    const t = tmp(), k = expr(c.property);
    return Vv(`[&]{ jsrt::V ${t} = ${o}; return jsrt::call(${k.k === 'n' ? `jsrt::getI(${t}, ${k.c})` : `jsrt::get(${t}, ${toV(k)})`}, ${t}, {${a.join(', ')}}); }()`);
  }
  return Vv(`jsrt::call(${toV(expr(c))}, jsrt::V(), {${args(n.arguments).join(', ')}})`);
}
function directCall(b, list) {
  const ps = b.directFn.params, a = list.map((x) => toV(expr(x)));
  while (a.length < ps.length) a.push('jsrt::V()');
  return Vv(`${b.cname}(${a.slice(0, ps.length).join(', ')})`);
}
function newExpr(n) {
  const c = n.callee.name, a = n.arguments;
  if (c === 'Float32Array') return Vv(`jsrt::f32(${a.length ? toN(expr(a[0])) : '0.0'})`);
  if (c === 'Float64Array') return Vv(`jsrt::f64(${a.length ? toN(expr(a[0])) : '0.0'})`);
  if (c === 'Set') return Vv(`jsrt::newSet(${a.length ? toV(expr(a[0])) : 'jsrt::V()'})`);
  if (c === 'Map') return Vv('jsrt::newMap()');
  if (c === 'Function') return Vv(`flab_newFunction({${args(a).join(', ')}})`);
  if (c === 'Error') return Vv(`jsrt::V::str(jsrt::toStr(${a.length ? toV(expr(a[0])) : 'jsrt::V()'}))`);
  throw new Error('new ' + c);
}

function lvalue(t) {   // returns { get: code(V), set: (valueCode) => code returning V }
  if (t.type === 'Identifier') { const b = refBinding.get(t); if (!b) throw new Error('assign to unbound ' + t.name); const r = bindingRef(b); return { get: r, set: (v) => `(${r} = ${v})` }; }
  if (t.type === 'MemberExpression') {
    const o = tmp(); const pre = `jsrt::V ${o} = ${toV(expr(t.object))};`;
    if (!t.computed) { const k = keyId(t.property.name); return { pre, get: `jsrt::getS(${o}, ${k})`, set: (v) => `jsrt_setS(${o}, ${k}, ${v})` }; }
    const kk = tmp(); const ke = expr(t.property);
    return { pre: pre + ` jsrt::V ${kk} = ${toV(ke)};`, get: `jsrt::get(${o}, ${kk})`, set: (v) => `jsrt_set(${o}, ${kk}, ${v})` };
  }
  throw new Error('lvalue ' + t.type);
}
function wrapPre(lv, body) { return lv.pre ? `[&]{ ${lv.pre} return ${body}; }()` : body; }
function assign(n) {
  const lv = lvalue(n.left), op = n.operator;
  if (op === '=') return Vv(wrapPre(lv, lv.set(toV(expr(n.right)))));
  if (op === '??=' || op === '||=' || op === '&&=') {
    const t = tmp(), test = op === '??=' ? `${t}.isNullish()` : op === '||=' ? `!jsrt::truthy(${t})` : `jsrt::truthy(${t})`;
    return Vv(wrapPre(lv, `[&]{ jsrt::V ${t} = ${lv.get}; return ${test} ? ${lv.set(toV(expr(n.right)))} : ${t}; }()`));
  }
  const bop = op.slice(0, -1); const r = binary(bop, Vv(lv.get), expr(n.right));
  return Vv(wrapPre(lv, lv.set(toV(r))));
}
function update(n) {
  const lv = lvalue(n.argument), d = n.operator === '++' ? '+ 1.0' : '- 1.0', t = tmp();
  if (n.prefix) return N(`jsrt::num(${wrapPre(lv, lv.set(`jsrt::V(jsrt::num(${lv.get}) ${d})`))})`);
  return N(`[&]{ ${lv.pre || ''} const double ${t} = jsrt::num(${lv.get}); ${lv.set(`jsrt::V(${t} ${d})`)}; return ${t}; }()`);
}

// ---------- functions ----------
function paramPrologue(fn, argName, countName) {
  let code = '';
  fn.params.forEach((p, i) => {
    const src = `jsrt::arg(${argName}, ${countName}, ${i})`;
    code += bindPattern(p, src);
  });
  return code;
}
function declareBinding(b, init) {
  if (b.mathAlias || b.mathConst) return '';
  return b.boxed ? `auto ${b.cname} = std::make_shared<jsrt::V>(${init}); ` : `jsrt::V ${b.cname} = ${init}; `;
}
function bindPattern(p, src) {
  if (p.type === 'Identifier') return declareBinding(refBinding.get(p), src);
  if (p.type === 'AssignmentPattern') { const t = tmp(); return `jsrt::V ${t} = ${src}; if (${t}.isUndef()) ${t} = ${toV(expr(p.right))}; ` + bindPattern(p.left, t); }
  if (p.type === 'ObjectPattern') { const t = tmp(); let c = `jsrt::V ${t} = ${src}; `; p.properties.forEach((q) => { c += bindPattern(q.value, `jsrt::getS(${t}, ${keyId(propName(q))})`); }); return c; }
  if (p.type === 'ArrayPattern') { const t = tmp(); let c = `jsrt::V ${t} = ${src}; `; p.elements.forEach((q, i) => { if (q) c += bindPattern(q, `jsrt::getI(${t}, ${i}.0)`); }); return c; }
  throw new Error('pattern ' + p.type);
}
function fnBody(fn) {
  const saved = selfName;
  if (fn.type !== 'ArrowFunctionExpression') selfName = 'self';
  let body;
  if (fn.body.type === 'BlockStatement') body = block(fn.body.body, scopeOf.get(fn.body)) + ' return jsrt::V();';
  else body = `return ${toV(expr(fn.body))};`;
  selfName = saved;
  return body;
}
function closure(fn) {
  // escaping function value: captures boxes and self by value
  // arrows keep the enclosing this: copy it under a fresh name (a nested arrow must not shadow the name it copies from)
  const capName = fn.type === 'ArrowFunctionExpression' ? 'self_' + (++tmpN) : null;
  const selfCap = capName ? `jsrt::V ${capName} = ${selfName}; ` : '';
  const saved = selfName; if (capName) selfName = capName;
  const named = fn.type === 'FunctionExpression' && fn.id ? refBinding.get(fn.id) : null;
  let code = `jsrt::fn([=](const jsrt::V& self, const jsrt::V* A, int NA) -> jsrt::V { (void)self; (void)A; (void)NA; ${named ? '' : ''}${paramPrologue(fn, 'A', 'NA')}${fnBody(fn)} })`;
  selfName = saved;
  if (selfCap) code = `[&]{ ${selfCap}return ${code}; }()`;
  return code;
}
function directLambda(b) {
  const fn = b.directFn;
  const ps = fn.params.map((p, i) => `jsrt::V a${i}_`).join(', ');
  let pro = ''; fn.params.forEach((p, i) => { pro += bindPattern(p, `a${i}_`); });
  const saved = selfName; if (fn.type !== 'ArrowFunctionExpression') selfName = 'self';
  const body = fn.body.type === 'BlockStatement' ? block(fn.body.body, scopeOf.get(fn.body)) + ' return jsrt::V();' : `return ${toV(expr(fn.body))};`;
  selfName = saved;
  return `auto ${b.cname} = [&](${ps}) -> jsrt::V { ${pro}${body} }; `;
}

// ---------- statements ----------
function block(stmts, sc) {
  let pre = '';
  // hoisted inner function declarations
  for (const s of stmts) if (s.type === 'FunctionDeclaration') { const b = refBinding.get(s.id); pre += declareBinding(b, 'jsrt::V()') + `${bindingRef(b)} = ${closure(s)}; `; }
  return pre + stmts.filter((s) => s.type !== 'FunctionDeclaration').map(stmt).join('\n');
}
function stmt(s) {
  switch (s.type) {
    case 'EmptyStatement': return ';';
    case 'ExpressionStatement': return `(void)(${expr(s.expression).c});`;
    case 'BlockStatement': return `{ ${block(s.body, scopeOf.get(s))} }`;
    case 'VariableDeclaration': return varDecl(s);
    case 'ReturnStatement': return s.argument ? `return ${toV(expr(s.argument))};` : 'return jsrt::V();';
    case 'IfStatement': return `if (${toB(expr(s.test))}) { ${stmt(s.consequent)} }${s.alternate ? ` else { ${stmt(s.alternate)} }` : ''}`;
    case 'ForStatement': {
      const init = s.init ? (s.init.type === 'VariableDeclaration' ? varDecl(s.init) : `(void)(${expr(s.init).c});`) : '';
      return `{ ${init} for (; ${s.test ? toB(expr(s.test)) : 'true'}; ${s.update ? `(void)(${expr(s.update).c})` : ''}) { ${stmt(s.body)} } }`;
    }
    case 'WhileStatement': return `while (${toB(expr(s.test))}) { ${stmt(s.body)} }`;
    case 'DoWhileStatement': return `do { ${stmt(s.body)} } while (${toB(expr(s.test))});`;
    case 'ForOfStatement': case 'ForInStatement': {
      const it = tmp(), x = tmp(); const left = s.left.type === 'VariableDeclaration' ? s.left.declarations[0].id : s.left;
      const bind = s.left.type === 'VariableDeclaration' ? bindPattern(left, x) : `(void)(${lvalue(left).set(x)});`;
      return `{ auto ${it} = ${s.type === 'ForOfStatement' ? 'jsrt::iterate' : 'jsrt::keys'}(${toV(expr(s.right))}); for (const jsrt::V& ${x} : ${it}) { ${bind} ${stmt(s.body)} } }`;
    }
    case 'BreakStatement': if (s.label) throw new Error('labelled break'); return 'break;';
    case 'ContinueStatement': if (s.label) throw new Error('labelled continue'); return 'continue;';
    case 'SwitchStatement': return switchStmt(s);
    case 'TryStatement': {
      const catchVar = s.handler && s.handler.param ? refBinding.get(s.handler.param) : null;
      let c = `try { ${stmt(s.block)} } catch (const std::exception& ex_) { ${catchVar ? declareBinding(catchVar, 'jsrt::V::str(ex_.what())') : '(void)ex_;'} ${s.handler ? stmt(s.handler.body) : ''} }`;
      if (s.finalizer) throw new Error('finally');
      return c;
    }
    case 'ThrowStatement': return `throw std::runtime_error(jsrt::toStr(${toV(expr(s.argument))}));`;
    case 'FunctionDeclaration': return '';
    case 'ClassDeclaration': throw new Error('nested class');
  }
  throw new Error('statement ' + s.type + ' at ' + s.start);
}
function varDecl(s) {
  let c = '';
  for (const d of s.declarations) {
    if (d.id.type === 'ObjectPattern' && d.init && d.init.type === 'Identifier' && d.init.name === 'Math') continue;   // const {sin,..}=Math: aliases
    if (d.id.type === 'Identifier') {
      const b = refBinding.get(d.id);
      if (b.mathAlias) continue;
      if (b.directFn) { c += directLambda(b); continue; }
      c += declareBinding(b, d.init ? toV(expr(d.init)) : 'jsrt::V()');
    } else c += bindPattern(d.id, d.init ? toV(expr(d.init)) : 'jsrt::V()');
  }
  return c;
}
function switchStmt(s) {
  const d = tmp(), sel = tmp();
  const allInt = s.cases.every((c) => !c.test || (c.test.type === 'Literal' && Number.isInteger(c.test.value)));
  const disc = expr(s.discriminant);
  let head;
  if (allInt) {
    head = disc.k === 'n' ? `const double ${d} = ${disc.c}; const long ${sel} = (${d} == std::floor(${d}) && std::fabs(${d}) < 1e9) ? (long)${d} : LONG_MIN;`
      : `const jsrt::V ${d} = ${toV(disc)}; const long ${sel} = (${d}.isNum() && ${d}.n == std::floor(${d}.n) && std::fabs(${d}.n) < 1e9) ? (long)${d}.n : LONG_MIN;`;
    let body = s.cases.map((c) => `${c.test ? `case ${c.test.value}L:` : 'default:'} { ${block(c.consequent, null)} }`).join('\n');
    return `{ ${head} switch (${sel}) { ${body} } }`;
  }
  head = `const jsrt::V ${d} = ${toV(disc)}; int ${sel} = -1;`;
  let chain = '';
  s.cases.forEach((c, i) => { if (c.test) chain += `if (${sel} < 0 && jsrt::strictEq(${d}, ${toV(expr(c.test))})) ${sel} = ${i}; `; });
  const di = s.cases.findIndex((c) => !c.test);
  if (di >= 0) chain += `if (${sel} < 0) ${sel} = ${di}; `;
  const body = s.cases.map((c, i) => `case ${i}: { ${block(c.consequent, null)} }`).join('\n');
  return `{ ${head} ${chain} switch (${sel}) { ${body} default: break; } }`;
}

// ---------- program ----------
let out = [];
out.push('// generated by tools/js2cpp.js from the page\'s Formula processor: do not edit');
out.push('#include "FormulaRuntime.h"');
out.push('#include <climits>');
out.push('namespace flab {');
out.push('using namespace jsrt;');
out.push('static std::string flab_join(const char* const* p, size_t n) { std::string s; for (size_t i = 0; i < n; ++i) s += p[i]; return s; }');
const decls = [], defs = [], inits = [];
function isPureLiteral(n) {
  if (!n) return false;
  if (n.type === 'Literal') return n.value === null || ['number', 'string', 'boolean'].includes(typeof n.value);
  if (n.type === 'UnaryExpression' && n.operator === '-' && n.argument.type === 'Literal' && typeof n.argument.value === 'number') return true;
  if (n.type === 'ArrayExpression') return n.elements.every(isPureLiteral);
  if (n.type === 'ObjectExpression') return n.properties.every((p) => p.type === 'Property' && !p.computed && p.kind === 'init' && !p.method && isPureLiteral(p.value));
  return false;
}
for (const s of ast.body) {
  if (s.type === 'VariableDeclaration') {
    for (const d of s.declarations) {
      decls.push(`static jsrt::V G_${d.id.name};`);
      if (isPureLiteral(d.init)) {
        const val = eval('(' + src.slice(d.init.start, d.init.end) + ')');
        const json = JSON.stringify(val);
        if (json === undefined || /\bNaN\b|Infinity/.test(json) && typeof val !== 'string') throw new Error('non-JSON literal ' + d.id.name);
        const name = `J_${d.id.name}`;
        decls.push(`static const char* const ${name}[] = {${cppPieces(json)}};`);
        inits.push(`G_${d.id.name} = jsrt::jsonToV(flab_join(${name}, sizeof(${name}) / sizeof(*${name})));`);
      } else inits.push(`G_${d.id.name} = ${toV(expr(d.init))};`);
    }
  } else if (s.type === 'FunctionDeclaration') {
    const ps = s.params.map((p, i) => `jsrt::V p${i}_`).join(', ');
    decls.push(`static jsrt::V F_${s.id.name}(${ps});`);
    decls.push(`static jsrt::V G_${s.id.name};`);
    let pro = ''; s.params.forEach((p, i) => { pro += bindPattern(p, `p${i}_`); });
    defs.push(`static jsrt::V F_${s.id.name}(${ps}) { jsrt::V self; (void)self; ${pro}${fnBody(s)} }`);
    const call = s.params.map((p, i) => `jsrt::arg(A, NA, ${i})`).join(', ');
    inits.push(`G_${s.id.name} = jsrt::fn([](const jsrt::V&, const jsrt::V* A, int NA) -> jsrt::V { (void)A; (void)NA; return F_${s.id.name}(${call}); });`);
  } else if (s.type === 'ClassDeclaration') {
    const methods = s.body.body;
    decls.push(`static jsrt::V make_${s.id.name}();`);
    let mdefs = '';
    for (const m of methods) {
      if (m.kind === 'constructor') continue;
      mdefs += `jsrt::setS(self, ${keyId(m.key.name)}, jsrt::fn([](const jsrt::V& self, const jsrt::V* A, int NA) -> jsrt::V { (void)A; (void)NA; ${paramPrologue(m.value, 'A', 'NA')}${fnBody(m.value)} }));\n`;
    }
    const ctor = methods.find((m) => m.kind === 'constructor');
    defs.push(`static jsrt::V make_${s.id.name}() { jsrt::V self = jsrt::obj(); jsrt::setS(self, ${keyId('port')}, jsrt_mkobj({{${keyId('postMessage')}, jsrt::fn([](const jsrt::V&, const jsrt::V*, int) { return jsrt::V(); })}})); \n${mdefs}${ctor ? fnBody(ctor.value).replace(/ return jsrt::V\(\);$/, '') : ''} return self; }`);
  } else if (s.type === 'ExpressionStatement' || s.type === 'EmptyStatement') { /* registerProcessor(...) */ }
  else throw new Error('top-level ' + s.type);
}
// MSVC caps one string literal at ~16 KB and adjacent literals at 64 KB in total: data goes out as separate pieces, joined at start-up
function cppPieces(s) { const parts = []; for (let i = 0; i < s.length; i += 12000) parts.push('R"JSON(' + s.slice(i, i + 12000) + ')JSON"'); return parts.join(',\n'); }
out.push(decls.join('\n'));
out.push(defs.join('\n\n'));
out.push('void initGlobals() {\n jsrt::V self; (void)self;\n' + inits.join('\n') + '\n}');
out.push('jsrt::V newLab() { return make_Lab(); }');
// the page's top-level functions and data, by name (the host calls isTemporal)
const gnames = ast.body.flatMap((s) => s.type === 'VariableDeclaration' ? s.declarations.map((d) => d.id.name) : s.type === 'FunctionDeclaration' ? [s.id.name] : []);
out.push('jsrt::V getGlobal(const std::string& n) {\n' + gnames.map((g) => `  if (n == ${JSON.stringify(g)}) return G_${g};`).join('\n') + '\n  return jsrt::V();\n}');
out.push('} // namespace flab');
fs.writeFileSync(process.argv[3], out.join('\n') + '\n');
console.log('wrote', process.argv[3], out.join('\n').length, 'chars;', [...new Set(refBinding.values())].filter((b) => b.boxed).length, 'boxed bindings,', [...new Set(refBinding.values())].filter((b) => b.directFn).length, 'direct lambdas');
