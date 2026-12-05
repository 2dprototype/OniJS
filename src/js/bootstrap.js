/* OniJS bootstrap: browser-compatible globals on top of the native canvas engine. */
(function (G) {
'use strict';
const N = G.__oni;
const def = (o, k, v) => Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false });

/* ---------------------------------------------------------------- DOMException */
class DOMException extends Error {
  constructor(message = '', name = 'Error') { super(message); def(this, 'name', name); }
  get code() { return ({ IndexSizeError: 1, InvalidStateError: 11, SyntaxError: 12, NotSupportedError: 9, SecurityError: 18, AbortError: 20, NotFoundError: 8 })[this.name] || 0; }
}
def(G, 'DOMException', DOMException);

/* ---------------------------------------------------------------- inspect / console */
function quote(s) {
  const q = s.includes("'") ? (s.includes('"') ? (s.includes('`') ? "'" : '`') : '"') : "'";
  return q + s.replace(/\\/g, '\\\\').replace(/\n/g, '\\n').replace(/\t/g, '\\t').replace(q === "'" ? /'/g : /\u0000/g, q === "'" ? "\\'" : '') + q;
}
function inspect(v, depth = 2, seen = [], top = true, indent = 0) {
  switch (typeof v) {
    case 'string': return top ? v : quote(v);
    case 'number': return Object.is(v, -0) ? '-0' : String(v);
    case 'bigint': return v + 'n';
    case 'boolean': case 'undefined': return String(v);
    case 'symbol': return v.toString();
    case 'function': {
      const src = Function.prototype.toString.call(v);
      if (/^class[\s{]/.test(src)) return `[class ${v.name || '(anonymous)'}${Object.getPrototypeOf(v) !== Function.prototype && Object.getPrototypeOf(v).name ? ' extends ' + Object.getPrototypeOf(v).name : ''}]`;
      return `[Function${v.name ? ': ' + v.name : ' (anonymous)'}]`;
    }
  }
  if (v === null) return 'null';
  if (seen.includes(v)) return '[Circular]';
  if (v instanceof Error) return v.stack || String(v);
  if (v instanceof Date) return isNaN(v) ? 'Invalid Date' : v.toISOString();
  if (v instanceof RegExp) return String(v);
  if (v instanceof Promise) return 'Promise { <pending> }';
  const ctorName = (() => { try { const c = v.constructor; return c && c.name; } catch { return ''; } })();
  const tag = v[Symbol.toStringTag];
  let items = [], open = '{', close = '}', prefix = '';
  const nested = (x) => inspect(x, depth - 1, seen.concat([v]), false, indent + 2);
  if (depth < 0) return Array.isArray(v) ? '[Array]' : `[${ctorName || 'Object'}]`;
  if (Array.isArray(v)) {
    open = '['; close = ']';
    let holes = 0;
    for (let i = 0; i < v.length && items.length < 100; i++) {
      if (!(i in v)) { holes++; continue; }
      if (holes) { items.push(`<${holes} empty item${holes > 1 ? 's' : ''}>`); holes = 0; }
      items.push(nested(v[i]));
    }
    if (v.length > 100) items.push(`... ${v.length - 100} more item${v.length - 100 > 1 ? 's' : ''}`);
    if (ctorName && ctorName !== 'Array') prefix = `${ctorName}(${v.length}) `;
  } else if (ArrayBuffer.isView(v) && !(v instanceof DataView)) {
    open = '['; close = ']'; prefix = `${ctorName}(${v.length}) `;
    for (let i = 0; i < v.length && i < 100; i++) items.push(String(v[i]));
    if (v.length > 100) items.push(`... ${v.length - 100} more items`);
  } else if (v instanceof ArrayBuffer) {
    return `ArrayBuffer { byteLength: ${v.byteLength} }`;
  } else if (v instanceof Map) {
    prefix = `Map(${v.size}) `;
    for (const [k, x] of v) items.push(`${nested(k)} => ${nested(x)}`);
  } else if (v instanceof Set) {
    prefix = `Set(${v.size}) `;
    for (const x of v) items.push(nested(x));
  } else {
    if (ctorName && ctorName !== 'Object') prefix = ctorName + ' ';
    else if (!ctorName && Object.getPrototypeOf(v) === null) prefix = '[Object: null prototype] ';
    if (tag && tag !== ctorName) prefix += `[${tag}] `;
  }
  if (!(Array.isArray(v) || ArrayBuffer.isView(v))) {
    for (const k of Reflect.ownKeys(v)) {
      const d = Object.getOwnPropertyDescriptor(v, k);
      if (!d || !d.enumerable) continue;
      const key = typeof k === 'symbol' ? `[${k.toString()}]` : (/^[A-Za-z_$][\w$]*$/.test(k) ? k : quote(k));
      let val;
      if (d.get || d.set) val = d.get && d.set ? '[Getter/Setter]' : d.get ? '[Getter]' : '[Setter]';
      else val = nested(d.value);
      items.push(`${key}: ${val}`);
    }
  } else if (Array.isArray(v)) {
    for (const k of Object.keys(v)) if (!/^\d+$/.test(k)) items.push(`${k}: ${nested(v[k])}`);
  }
  if (!items.length) return prefix + open + close;
  const oneLine = `${prefix}${open} ${items.join(', ')} ${close}`;
  if (oneLine.length + indent <= 72 && !oneLine.includes('\n')) return oneLine;
  const pad = ' '.repeat(indent + 2);
  return `${prefix}${open}\n${pad}${items.join(',\n' + pad)}\n${' '.repeat(indent)}${close}`;
}
function format(...args) {
  if (typeof args[0] === 'string' && args[0].includes('%') && args.length > 1) {
    let i = 1;
    const s = args[0].replace(/%[sdifjoO%]/g, (m) => {
      if (m === '%%') return '%';
      if (i >= args.length) return m;
      const a = args[i++];
      switch (m) {
        case '%s': return typeof a === 'string' ? a : inspect(a, 0, [], false);
        case '%d': case '%i': return typeof a === 'bigint' ? a + 'n' : String(m === '%i' ? parseInt(a) : Number(a));
        case '%f': return String(parseFloat(a));
        case '%j': try { return JSON.stringify(a); } catch { return '[Circular]'; }
        default: return inspect(a, 4, [], false);
      }
    });
    return [s, ...args.slice(i).map((a) => inspect(a))].join(' ');
  }
  return args.map((a) => inspect(a)).join(' ');
}
let groupIndent = '';
const out = (err) => (...a) => { let s = format(...a); if (groupIndent) s = s.split('\n').map((l) => groupIndent + l).join('\n'); N.print(s, err); };
const counts = new Map(), timers = new Map();
def(G, 'console', {
  log: out(false), info: out(false), debug: out(false), warn: out(true), error: out(true),
  trace: (...a) => N.print('Trace: ' + format(...a) + '\n' + (new Error().stack || '').split('\n').slice(1).join('\n'), true),
  assert: (c, ...a) => { if (!c) out(true)('Assertion failed' + (a.length ? ': ' : ''), ...a); },
  dir: (o, opt) => N.print(inspect(o, opt && opt.depth != null ? opt.depth : 2, [], false), false),
  table: (d) => N.print(inspect(d, 3, [], false), false),
  group: (...a) => { if (a.length) out(false)(...a); groupIndent += '  '; }, groupEnd: () => { groupIndent = groupIndent.slice(2); },
  count: (l = 'default') => { counts.set(l, (counts.get(l) || 0) + 1); out(false)(`${l}: ${counts.get(l)}`); },
  countReset: (l = 'default') => counts.delete(l),
  time: (l = 'default') => timers.set(l, N.now()),
  timeLog: (l = 'default', ...a) => { if (timers.has(l)) out(false)(`${l}: ${(N.now() - timers.get(l)).toFixed(3)}ms`, ...a); },
  timeEnd: (l = 'default') => { if (timers.has(l)) { out(false)(`${l}: ${(N.now() - timers.get(l)).toFixed(3)}ms`); timers.delete(l); } },
});
def(G, '__oniInspect', inspect);

/* ---------------------------------------------------------------- events */
class Event {
  constructor(type, init = {}) {
    this.type = String(type); this.bubbles = !!init.bubbles; this.cancelable = !!init.cancelable;
    this.defaultPrevented = false; this.target = null; this.currentTarget = null; this.timeStamp = N.now(); this.isTrusted = false;
    this._stop = false; this._stopProp = false;
  }
  preventDefault() { if (this.cancelable) this.defaultPrevented = true; }
  stopPropagation() { this._stopProp = true; }
  stopImmediatePropagation() { this._stop = true; this._stopProp = true; }
}
const mods = (m) => ({ shiftKey: !!(m & 1), ctrlKey: !!(m & 2), altKey: !!(m & 4), metaKey: !!(m & 8) });
class UIEvent extends Event { constructor(t, i = {}) { super(t, i); this.detail = i.detail || 0; this.view = G; } }
class MouseEvent extends UIEvent {
  constructor(t, i = {}) {
    super(t, i);
    this.clientX = i.clientX || 0; this.clientY = i.clientY || 0; this.pageX = i.pageX ?? this.clientX; this.pageY = i.pageY ?? this.clientY;
    this.screenX = i.screenX ?? this.clientX; this.screenY = i.screenY ?? this.clientY; this.offsetX = i.offsetX ?? this.clientX; this.offsetY = i.offsetY ?? this.clientY;
    this.x = this.clientX; this.y = this.clientY; this.movementX = i.movementX || 0; this.movementY = i.movementY || 0;
    this.button = i.button || 0; this.buttons = i.buttons || 0;
    this.shiftKey = !!i.shiftKey; this.ctrlKey = !!i.ctrlKey; this.altKey = !!i.altKey; this.metaKey = !!i.metaKey; this.relatedTarget = null;
  }
}
class PointerEvent extends MouseEvent {
  constructor(t, i = {}) { super(t, i); this.pointerId = i.pointerId ?? 1; this.pointerType = i.pointerType || 'mouse'; this.isPrimary = i.isPrimary ?? true; this.pressure = i.pressure ?? (this.buttons ? 0.5 : 0); this.width = 1; this.height = 1; }
}
class WheelEvent extends MouseEvent { constructor(t, i = {}) { super(t, i); this.deltaX = i.deltaX || 0; this.deltaY = i.deltaY || 0; this.deltaZ = 0; this.deltaMode = 0; } }
class KeyboardEvent extends UIEvent {
  constructor(t, i = {}) { super(t, i); this.key = i.key || ''; this.code = i.code || ''; this.repeat = !!i.repeat; this.location = 0; this.isComposing = false;
    this.shiftKey = !!i.shiftKey; this.ctrlKey = !!i.ctrlKey; this.altKey = !!i.altKey; this.metaKey = !!i.metaKey; }
  getModifierState(k) { return !!({ Shift: this.shiftKey, Control: this.ctrlKey, Alt: this.altKey, Meta: this.metaKey })[k]; }
  get keyCode() { return KEYCODES[this.key] ?? (this.key.length === 1 ? this.key.toUpperCase().charCodeAt(0) : 0); }
  get which() { return this.keyCode; }
}
const KEYCODES = { Enter: 13, Escape: 27, Backspace: 8, Tab: 9, ' ': 32, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40, Delete: 46, Shift: 16, Control: 17, Alt: 18, Meta: 91, Home: 36, End: 35, PageUp: 33, PageDown: 34 };
class CustomEvent extends Event { constructor(t, i = {}) { super(t, i); this.detail = i.detail ?? null; } }
class EventTarget {
  addEventListener(type, fn, opts) {
    if (!fn) return;
    const L = this._l || def(this, '_l', Object.create(null)) && this._l;
    const once = typeof opts === 'object' && opts && opts.once;
    const arr = L[type] || (L[type] = []);
    if (!arr.some((e) => e.fn === fn)) arr.push({ fn, once });
  }
  removeEventListener(type, fn) { const a = this._l && this._l[type]; if (a) { const i = a.findIndex((e) => e.fn === fn); if (i >= 0) a.splice(i, 1); } }
  dispatchEvent(ev) {
    if (!ev.target) ev.target = this;
    ev.currentTarget = this;
    const h = this['on' + ev.type];
    if (typeof h === 'function') { try { h.call(this, ev); } catch (e) { reportError(e); } }
    const a = this._l && this._l[ev.type];
    if (a) for (const e of a.slice()) {
      if (e.once) this.removeEventListener(ev.type, e.fn);
      try { typeof e.fn === 'function' ? e.fn.call(this, ev) : e.fn.handleEvent(ev); } catch (er) { reportError(er); }
      if (ev._stop) break;
    }
    return !ev.defaultPrevented;
  }
}
function reportError(e) { N.print('Uncaught ' + (e instanceof Error ? `${e.name}: ${e.message}\n${e.stack || ''}`.trimEnd() : inspect(e, 2, [], false)), true); }
def(G, 'reportError', reportError);
for (const [k, v] of Object.entries({ Event, UIEvent, MouseEvent, PointerEvent, WheelEvent, KeyboardEvent, CustomEvent, EventTarget })) def(G, k, v);
const mixin = (target) => { for (const k of ['addEventListener', 'removeEventListener', 'dispatchEvent']) def(target, k, EventTarget.prototype[k]); };
mixin(HTMLCanvasElement.prototype);

/* ---------------------------------------------------------------- DOMMatrix / DOMPoint */
class DOMPoint { constructor(x = 0, y = 0, z = 0, w = 1) { this.x = x; this.y = y; this.z = z; this.w = w; } }
class DOMMatrixReadOnly {
  constructor(init) {
    this.a = 1; this.b = 0; this.c = 0; this.d = 1; this.e = 0; this.f = 0;
    if (Array.isArray(init) || ArrayBuffer.isView(init)) {
      if (init.length === 6) [this.a, this.b, this.c, this.d, this.e, this.f] = init;
      else if (init.length === 16) { this.a = init[0]; this.b = init[1]; this.c = init[4]; this.d = init[5]; this.e = init[12]; this.f = init[13]; }
      else throw new TypeError('matrix init must have 6 or 16 elements');
    } else if (typeof init === 'string' && init.trim()) {
      const m = /^matrix\(([^)]*)\)$/.exec(init.trim());
      if (!m) throw new DOMException('invalid transform', 'SyntaxError');
      [this.a, this.b, this.c, this.d, this.e, this.f] = m[1].split(',').map(Number);
    }
  }
  get m11() { return this.a; } get m12() { return this.b; } get m21() { return this.c; } get m22() { return this.d; } get m41() { return this.e; } get m42() { return this.f; }
  get is2D() { return true; }
  get isIdentity() { return this.a === 1 && this.b === 0 && this.c === 0 && this.d === 1 && this.e === 0 && this.f === 0; }
  _mul(o) { return new this.constructor([this.a * o.a + this.c * o.b, this.b * o.a + this.d * o.b, this.a * o.c + this.c * o.d, this.b * o.c + this.d * o.d, this.a * o.e + this.c * o.f + this.e, this.b * o.e + this.d * o.f + this.f]); }
  multiply(o) { return this._mul(DOMMatrixReadOnly.fromMatrix(o)); }
  translate(x = 0, y = 0) { return this._mul({ a: 1, b: 0, c: 0, d: 1, e: x, f: y }); }
  scale(sx = 1, sy = sx, _z, ox = 0, oy = 0) { return this.translate(ox, oy)._mul({ a: sx, b: 0, c: 0, d: sy, e: 0, f: 0 }).translate(-ox, -oy); }
  rotate(deg = 0) { const r = deg * Math.PI / 180, c = Math.cos(r), s = Math.sin(r); return this._mul({ a: c, b: s, c: -s, d: c, e: 0, f: 0 }); }
  skewX(deg) { return this._mul({ a: 1, b: 0, c: Math.tan(deg * Math.PI / 180), d: 1, e: 0, f: 0 }); }
  skewY(deg) { return this._mul({ a: 1, b: Math.tan(deg * Math.PI / 180), c: 0, d: 1, e: 0, f: 0 }); }
  flipX() { return this._mul({ a: -1, b: 0, c: 0, d: 1, e: 0, f: 0 }); }
  flipY() { return this._mul({ a: 1, b: 0, c: 0, d: -1, e: 0, f: 0 }); }
  inverse() {
    const det = this.a * this.d - this.b * this.c;
    if (!det || !isFinite(det)) return new this.constructor([NaN, NaN, NaN, NaN, NaN, NaN]);
    return new this.constructor([this.d / det, -this.b / det, -this.c / det, this.a / det, (this.c * this.f - this.d * this.e) / det, (this.b * this.e - this.a * this.f) / det]);
  }
  transformPoint(p = {}) { const x = p.x || 0, y = p.y || 0; return new DOMPoint(this.a * x + this.c * y + this.e, this.b * x + this.d * y + this.f, p.z || 0, p.w ?? 1); }
  toFloat64Array() { return new Float64Array([this.a, this.b, 0, 0, this.c, this.d, 0, 0, 0, 0, 1, 0, this.e, this.f, 0, 1]); }
  toJSON() { return { a: this.a, b: this.b, c: this.c, d: this.d, e: this.e, f: this.f, is2D: true, isIdentity: this.isIdentity }; }
  toString() { return `matrix(${this.a}, ${this.b}, ${this.c}, ${this.d}, ${this.e}, ${this.f})`; }
  static fromMatrix(o = {}) { return new DOMMatrixReadOnly([o.a ?? o.m11 ?? 1, o.b ?? o.m12 ?? 0, o.c ?? o.m21 ?? 0, o.d ?? o.m22 ?? 1, o.e ?? o.m41 ?? 0, o.f ?? o.m42 ?? 0]); }
}
class DOMMatrix extends DOMMatrixReadOnly {
  static fromMatrix(o = {}) { return new DOMMatrix([o.a ?? o.m11 ?? 1, o.b ?? o.m12 ?? 0, o.c ?? o.m21 ?? 0, o.d ?? o.m22 ?? 1, o.e ?? o.m41 ?? 0, o.f ?? o.m42 ?? 0]); }
  _set(m) { [this.a, this.b, this.c, this.d, this.e, this.f] = [m.a, m.b, m.c, m.d, m.e, m.f]; return this; }
  multiplySelf(o) { return this._set(this._mul(DOMMatrixReadOnly.fromMatrix(o))); }
  preMultiplySelf(o) { return this._set(DOMMatrixReadOnly.fromMatrix(o)._mul(this)); }
  translateSelf(x, y) { return this._set(this.translate(x, y)); } scaleSelf(...a) { return this._set(this.scale(...a)); }
  rotateSelf(d) { return this._set(this.rotate(d)); } invertSelf() { return this._set(this.inverse()); }
  skewXSelf(d) { return this._set(this.skewX(d)); } skewYSelf(d) { return this._set(this.skewY(d)); }
  set m11(v) { this.a = v; } get m11() { return this.a; } set m12(v) { this.b = v; } get m12() { return this.b; }
  set m21(v) { this.c = v; } get m21() { return this.c; } set m22(v) { this.d = v; } get m22() { return this.d; }
  set m41(v) { this.e = v; } get m41() { return this.e; } set m42(v) { this.f = v; } get m42() { return this.f; }
}
for (const [k, v] of Object.entries({ DOMPoint, DOMPointReadOnly: DOMPoint, DOMMatrix, DOMMatrixReadOnly, WebKitCSSMatrix: DOMMatrix })) def(G, k, v);

/* ---------------------------------------------------------------- ImageData */
class ImageData {
  constructor(a, b, c, d) {
    let data, w, h;
    if (typeof a === 'number') { w = a; h = b; if (!(w > 0 && h > 0)) throw new DOMException('The source width/height is zero or negative.', 'IndexSizeError'); data = new Uint8ClampedArray(w * h * 4); }
    else {
      if (!(a instanceof Uint8ClampedArray)) throw new TypeError('data must be a Uint8ClampedArray');
      data = a; w = b; if (!(w > 0) || data.length % (4 * w)) throw new DOMException('invalid ImageData dimensions', 'InvalidStateError');
      h = data.length / 4 / w; if (c !== undefined && c !== h) throw new DOMException('invalid ImageData height', 'IndexSizeError');
    }
    Object.defineProperties(this, { width: { value: w | 0, enumerable: true }, height: { value: h | 0, enumerable: true }, data: { value: data, enumerable: true }, colorSpace: { value: 'srgb', enumerable: true } });
  }
}
def(G, 'ImageData', ImageData);

/* ---------------------------------------------------------------- encoding, Blob */
class TextEncoder {
  get encoding() { return 'utf-8'; }
  encode(s = '') { return new Uint8Array(N.utf8Encode(String(s))); }
}
class TextDecoder {
  constructor(label = 'utf-8') { this.encoding = String(label).toLowerCase(); }
  decode(b) { if (b === undefined) return ''; return N.utf8Decode(b); }
}
def(G, 'TextEncoder', TextEncoder); def(G, 'TextDecoder', TextDecoder);
def(G, 'btoa', (s) => { s = String(s); const b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) { const c = s.charCodeAt(i); if (c > 255) throw new DOMException('Invalid character', 'InvalidCharacterError'); b[i] = c; } return N.base64Encode(b); });
def(G, 'atob', (s) => { const b = new Uint8Array(N.base64Decode(String(s))); let r = ''; for (let i = 0; i < b.length; i++) r += String.fromCharCode(b[i]); return r; });

class Blob {
  constructor(parts = [], opts = {}) {
    const chunks = [];
    for (const p of parts) {
      if (typeof p === 'string') chunks.push(new TextEncoder().encode(p));
      else if (p instanceof Blob) chunks.push(p._bytes);
      else if (p instanceof ArrayBuffer) chunks.push(new Uint8Array(p));
      else if (ArrayBuffer.isView(p)) chunks.push(new Uint8Array(p.buffer, p.byteOffset, p.byteLength));
      else chunks.push(new TextEncoder().encode(String(p)));
    }
    const total = chunks.reduce((n, c) => n + c.length, 0), all = new Uint8Array(total);
    let o = 0; for (const c of chunks) { all.set(c, o); o += c.length; }
    def(this, '_bytes', all); this.type = String(opts.type || '').toLowerCase();
  }
  get size() { return this._bytes.length; }
  arrayBuffer() { return Promise.resolve(this._bytes.slice().buffer); }
  text() { return Promise.resolve(N.utf8Decode(this._bytes)); }
  bytes() { return Promise.resolve(this._bytes.slice()); }
  slice(s = 0, e = this.size, type = '') { return new Blob([this._bytes.slice(s, e)], { type }); }
}
def(G, 'Blob', Blob);

/* ---------------------------------------------------------------- file / data loading */
function loadBytes(src) {
  src = String(src);
  if (src.startsWith('data:')) {
    const i = src.indexOf(','); if (i < 0) throw new TypeError('invalid data URL');
    const meta = src.slice(5, i), body = src.slice(i + 1);
    return meta.endsWith(';base64') ? new Uint8Array(N.base64Decode(body)) : new TextEncoder().encode(decodeURIComponent(body));
  }
  if (/^https?:\/\//i.test(src)) throw new TypeError('network access is not supported yet: ' + src);
  if (src.startsWith('file://')) src = decodeURIComponent(src.slice(7));
  return new Uint8Array(N.readFile(src));
}
class Headers {
  constructor(init) {
    this._m = new Map();
    if (init && typeof init === 'object') {
      const entries = init instanceof Headers || init instanceof Map ? init.entries() : Object.entries(init);
      for (const [k, v] of entries) this.set(k, v);
    }
  }
  set(k, v) { this._m.set(String(k).toLowerCase(), String(v)); }
  get(k) { return this._m.get(String(k).toLowerCase()) ?? null; }
  has(k) { return this._m.has(String(k).toLowerCase()); }
  delete(k) { this._m.delete(String(k).toLowerCase()); }
  entries() { return this._m.entries(); }
  keys() { return this._m.keys(); }
  values() { return this._m.values(); }
  forEach(cb, thisArg) { for (const [k, v] of this._m) cb.call(thisArg, v, k, this); }
  [Symbol.iterator]() { return this._m.entries(); }
}
def(G, 'Headers', Headers);

class Response {
  constructor(bytes, init = {}) {
    def(this, '_b', bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes || 0));
    this.status = init.status ?? 200;
    this.ok = this.status >= 200 && this.status < 300;
    this.statusText = init.statusText || 'OK';
    this.url = init.url || '';
    this.headers = new Headers(init.headers);
  }
  arrayBuffer() { return Promise.resolve(this._b.slice().buffer); }
  text() { return Promise.resolve(N.utf8Decode(this._b)); }
  json() { return this.text().then(JSON.parse); }
  blob() { return Promise.resolve(new Blob([this._b])); }
  bytes() { return Promise.resolve(this._b.slice()); }
}
def(G, 'Response', Response);
def(G, 'fetch', (input, init = {}) => new Promise((res, rej) => {
  try {
    const url = typeof input === 'string' ? input : input.url || String(input);
    if (/^https?:\/\//i.test(url)) {
      const method = (init.method || 'GET').toUpperCase();
      let hdrs = '';
      if (init.headers) {
        const h = init.headers instanceof Headers || init.headers instanceof Map ? init.headers.entries() : Object.entries(init.headers);
        for (const [k, v] of h) hdrs += `${k}: ${v}\r\n`;
      }
      let body = null;
      if (init.body !== undefined && init.body !== null) {
        body = typeof init.body === 'string' ? N.utf8Encode(init.body) :
               init.body instanceof Uint8Array ? init.body :
               init.body instanceof ArrayBuffer ? new Uint8Array(init.body) :
               N.utf8Encode(String(init.body));
      }
      const rejectUnauth = init.rejectUnauthorized !== false;
      G.__oniNet.httpRequest(url, method, hdrs, body, rejectUnauth, (r) => {
        if (r.error) rej(new TypeError('fetch failed: ' + r.error));
        else res(new Response(new Uint8Array(r.body), { status: r.status, url: r.url, headers: r.headers }));
      });
      return;
    }
    res(new Response(loadBytes(url), { url }));
  } catch (e) { rej(e instanceof TypeError ? e : new TypeError('fetch failed: ' + e.message)); }
}));

/* ---------------------------------------------------------------- networking: WebSocket, http, https, net, dgram, dns, socket */
{
  const Net = G.__oniNet;
  class SimpleEmitter {
    constructor() { this._ev = Object.create(null); }
    on(t, f) { (this._ev[t] ||= []).push(f); return this; }
    once(t, f) { const w = (...a) => { this.off(t, w); f(...a); }; return this.on(t, w); }
    off(t, f) { if (!this._ev[t]) return this; this._ev[t] = f ? this._ev[t].filter((x) => x !== f) : []; return this; }
    emit(t, ...a) { const l = this._ev[t]; if (!l) return false; for (const f of l.slice()) f(...a); return l.length > 0; }
  }

  class WebSocket extends SimpleEmitter {
    constructor(url, opts = {}) {
      super();
      this.url = String(url);
      this.readyState = 0; // CONNECTING
      this.onopen = null; this.onmessage = null; this.onerror = null; this.onclose = null;
      this._id = Net.wsConnect(this.url, opts.rejectUnauthorized !== false, (ev) => {
        if (ev.type === 'open') {
          this.readyState = 1;
          const e = { type: 'open', target: this };
          if (this.onopen) this.onopen(e);
          this.emit('open', e);
        } else if (ev.type === 'message') {
          const e = { type: 'message', data: ev.data, target: this };
          if (this.onmessage) this.onmessage(e);
          this.emit('message', e);
        } else if (ev.type === 'error') {
          const e = { type: 'error', message: ev.message, target: this };
          if (this.onerror) this.onerror(e);
          this.emit('error', e);
        } else if (ev.type === 'close') {
          this.readyState = 3;
          const e = { type: 'close', target: this };
          if (this.onclose) this.onclose(e);
          this.emit('close', e);
        }
      });
      if (!this._id) this.readyState = 3;
    }
    send(data) {
      if (this.readyState !== 1) throw new Error('WebSocket is not open');
      Net.wsSend(this._id, data);
    }
    close() {
      if (this.readyState >= 2) return;
      this.readyState = 2;
      Net.netClose(this._id);
    }
  }
  WebSocket.CONNECTING = 0; WebSocket.OPEN = 1; WebSocket.CLOSING = 2; WebSocket.CLOSED = 3;
  def(G, 'WebSocket', WebSocket);

  function makeHttpServer(handler, tlsOpts) {
    const srv = new SimpleEmitter();
    if (handler) srv.on('request', handler);
    const wsConns = new Map();
    srv._id = 0;
    srv.listen = (port = 0, host = '127.0.0.1', cb) => {
      const scheme = tlsOpts ? 'https' : 'http';
      const url = `${scheme}://${host}:${port}`;
      srv._id = Net.httpListen(url, tlsOpts?.cert || null, tlsOpts?.key || null, (ev) => {
        if (ev.type === 'request') {
          const req = { method: ev.method, url: ev.url + (ev.query ? '?' + ev.query : ''), headers: ev.headers, body: ev.body };
          let status = 200;
          const resHdrs = {};
          const chunks = [];
          const res = {
            statusCode: 200,
            setHeader(k, v) { resHdrs[k] = String(v); },
            writeHead(st, h) { status = st; res.statusCode = st; if (h) Object.assign(resHdrs, h); },
            write(d) { chunks.push(new Uint8Array(typeof d === 'string' ? N.utf8Encode(d) : d)); },
            end(d) {
              if (d !== undefined) res.write(d);
              let total = 0; for (const c of chunks) total += c.length;
              const out = new Uint8Array(total);
              let off = 0; for (const c of chunks) { out.set(c, off); off += c.length; }
              let hstr = '';
              for (const [k, v] of Object.entries(resHdrs)) hstr += `${k}: ${v}\r\n`;
              Net.httpReply(ev.reqId, res.statusCode || status, hstr, out);
            },
          };
          srv.emit('request', req, res);
        } else if (ev.type === 'ws_open') {
          const ws = new SimpleEmitter();
          ws.id = ev.id;
          ws.url = ev.url;
          ws.send = (d) => Net.wsSend(ev.id, d);
          ws.close = () => Net.netClose(ev.id);
          wsConns.set(ev.id, ws);
          srv.emit('connection', ws, { url: ev.url });
        } else if (ev.type === 'ws_message') {
          const ws = wsConns.get(ev.id);
          if (ws) ws.emit('message', ev.data);
        } else if (ev.type === 'ws_close') {
          const ws = wsConns.get(ev.id);
          if (ws) { ws.emit('close'); wsConns.delete(ev.id); }
        }
      });
      srv.port = Net.netPort(srv._id);
      if (cb) queueMicrotask(cb);
      return srv;
    };
    srv.address = () => ({ port: srv.port || Net.netPort(srv._id) });
    srv.close = (cb) => { Net.netClose(srv._id); if (cb) queueMicrotask(cb); };
    return srv;
  }

  const httpMod = {
    createServer: (handler) => makeHttpServer(handler, null),
    request: (url, opts = {}, cb) => {
      if (typeof opts === 'function') { cb = opts; opts = {}; }
      const p = fetch(url, opts).then((r) => { if (cb) cb(r); return r; });
      return p;
    },
    get: (url, opts, cb) => httpMod.request(url, opts, cb),
  };
  const httpsMod = {
    createServer: (tlsOpts, handler) => makeHttpServer(handler, tlsOpts),
    request: httpMod.request,
    get: httpMod.get,
  };
  const M = (G.__oniModules = Object.create(null));
  if ('win32' in G) { M.win32 = G.win32; delete G.win32; }
  if ('sdl' in G) { M.sdl = G.sdl; delete G.sdl; }
  if ('__oniFfi' in G) { M.ffi = G.__oniFfi; }

  M.http = httpMod;
  M.https = httpsMod;
  M.ws = { WebSocket, WebSocketServer: class extends SimpleEmitter {
    constructor(opts = {}) {
      super();
      this._srv = makeHttpServer(null, null);
      this._srv.on('connection', (ws, req) => this.emit('connection', ws, req));
      if (opts.port !== undefined) this._srv.listen(opts.port, opts.host || '127.0.0.1');
    }
    address() { return this._srv.address(); }
    close(cb) { this._srv.close(cb); }
  } };

  const netMod = {
    createServer(onConn) {
      const srv = new SimpleEmitter();
      if (onConn) srv.on('connection', onConn);
      const conns = new Map();
      srv.listen = (port = 0, host = '127.0.0.1', cb) => {
        srv._id = Net.tcpListen(`tcp://${host}:${port}`, (ev) => {
          if (ev.type === 'connection') {
            const sock = new SimpleEmitter();
            sock.id = ev.id;
            sock.remoteAddress = ev.remoteAddress;
            sock.remotePort = ev.remotePort;
            sock.write = (d) => Net.netSend(ev.id, d);
            sock.end = (d) => { if (d !== undefined) sock.write(d); Net.netClose(ev.id); };
            sock.destroy = () => Net.netClose(ev.id);
            conns.set(ev.id, sock);
            srv.emit('connection', sock);
          } else if (ev.type === 'data') {
            const sock = conns.get(ev.id);
            if (sock) sock.emit('data', ev.data);
          } else if (ev.type === 'close') {
            const sock = conns.get(ev.id);
            if (sock) { sock.emit('close'); conns.delete(ev.id); }
          } else if (ev.type === 'error') {
            const sock = conns.get(ev.id);
            if (sock) sock.emit('error', new Error(ev.message));
            else srv.emit('error', new Error(ev.message));
          }
        });
        srv.port = Net.netPort(srv._id);
        if (cb) queueMicrotask(cb);
        return srv;
      };
      srv.address = () => ({ port: srv.port || Net.netPort(srv._id) });
      srv.close = (cb) => { Net.netClose(srv._id); if (cb) queueMicrotask(cb); };
      return srv;
    },
    connect(portOrOpts, hostOrCb, cb) {
      let port = portOrOpts, host = '127.0.0.1';
      if (typeof portOrOpts === 'object') { port = portOrOpts.port; host = portOrOpts.host || '127.0.0.1'; cb = hostOrCb; }
      else if (typeof hostOrCb === 'function') cb = hostOrCb;
      else if (typeof hostOrCb === 'string') host = hostOrCb;
      const sock = new SimpleEmitter();
      if (cb) sock.on('connect', cb);
      sock._id = Net.tcpConnect(`tcp://${host}:${port}`, (ev) => {
        if (ev.type === 'connect') sock.emit('connect');
        else if (ev.type === 'data') sock.emit('data', ev.data);
        else if (ev.type === 'error') sock.emit('error', new Error(ev.message));
        else if (ev.type === 'close') sock.emit('close');
      });
      sock.write = (d) => Net.netSend(sock._id, d);
      sock.end = (d) => { if (d !== undefined) sock.write(d); Net.netClose(sock._id); };
      sock.destroy = () => Net.netClose(sock._id);
      return sock;
    },
    createConnection(...a) { return netMod.connect(...a); },
    isIPv4: (s) => /^(\d{1,3}\.){3}\d{1,3}$/.test(s) && s.split('.').every((n) => +n >= 0 && +n <= 255),
    isIPv6: (s) => typeof s === 'string' && s.includes(':'),
    isIP: (s) => netMod.isIPv4(s) ? 4 : netMod.isIPv6(s) ? 6 : 0,
    interfaces: () => Net.getInterfaces(),
  };
  M.net = netMod;

  M.dgram = {
    createSocket(type = 'udp4') {
      const v6 = type === 'udp6';
      const sock = new SimpleEmitter();
      sock._id = 0;
      sock.bind = (port = 0, host = '', cb) => {
        if (typeof port === 'function') { cb = port; port = 0; host = ''; }
        else if (typeof host === 'function') { cb = host; host = ''; }
        sock._id = Net.udpBind(host, port, v6, (data, address, rport) => {
          sock.emit('message', data, { address, port: rport, size: data.length });
        });
        if (cb) queueMicrotask(cb);
        sock.emit('listening');
        return sock;
      };
      sock.send = (msg, port, host = '127.0.0.1', cb) => {
        if (!sock._id) sock.bind(0);
        const n = Net.udpSend(sock._id, msg, port, host);
        if (cb) queueMicrotask(() => cb(n < 0 ? new Error('udpSend failed') : null, n));
      };
      sock.address = () => ({ port: Net.udpPort(sock._id) });
      sock.setBroadcast = (b) => Net.udpSetBroadcast(sock._id, !!b);
      sock.close = (cb) => { if (sock._id) Net.udpClose(sock._id); sock.emit('close'); if (cb) queueMicrotask(cb); };
      return sock;
    },
  };

  M.dns = {
    lookup: (host, family = 0) => Promise.resolve((Net.dnsLookup(String(host), family) || [])[0] || null),
    resolve: (host, family = 0) => Promise.resolve(Net.dnsLookup(String(host), family) || []),
  };

  M.socket = {
    AF_INET: Net.AF_INET, AF_INET6: Net.AF_INET6, SOCK_STREAM: Net.SOCK_STREAM, SOCK_DGRAM: Net.SOCK_DGRAM,
    create: (af = Net.AF_INET, type = Net.SOCK_STREAM, proto = 0) => Net.sockCreate(af, type, proto),
    bind: (fd, host, port) => Net.sockBind(fd, host, port),
    listen: (fd, backlog = 16) => Net.sockListen(fd, backlog),
    accept: (fd) => Net.sockAccept(fd),
    connect: (fd, host, port) => Net.sockConnect(fd, host, port),
    send: (fd, data) => Net.sockSend(fd, data),
    recv: (fd, max = 4096) => Net.sockRecv(fd, max),
    close: (fd) => Net.sockClose(fd),
    setReuseAddr: (fd, yes = true) => Net.sockSetReuseAddr(fd, yes),
    setNonBlocking: (fd) => Net.sockSetNonBlocking(fd),
    port: (fd) => Net.sockPort(fd),
  };

  /* ---------------------------------------------------------------- fs, fs/promises, os, path */
  const Fs = G.__oniFs;
  const Os = G.__oniOs;
  const _info = N.info();
  const isWin = _info.os === 'win32';
  const sep = isWin ? '\\' : '/';
  const pathMod = {
    sep,
    delimiter: isWin ? ';' : ':',
    isAbsolute(p) {
      p = String(p);
      return p.startsWith('/') || p.startsWith('\\') || (isWin && /^[A-Za-z]:[\\/]/.test(p));
    },
    normalize(p) {
      p = String(p).replace(/\\/g, '/');
      const drive = isWin && /^[A-Za-z]:/.test(p) ? p.slice(0, 2) : '';
      if (drive) p = p.slice(2);
      const abs = p.startsWith('/');
      const segs = [];
      for (const s of p.split('/')) {
        if (!s || s === '.') continue;
        if (s === '..') { if (segs.length && segs[segs.length - 1] !== '..') segs.pop(); else if (!abs) segs.push('..'); }
        else segs.push(s);
      }
      const out = (drive ? drive : '') + (abs ? '/' : '') + segs.join('/');
      return (isWin ? out.replace(/\//g, '\\') : out) || (abs ? sep : '.');
    },
    join(...parts) { return pathMod.normalize(parts.filter((x) => x !== '' && x != null).join('/')); },
    resolve(...parts) {
      let cur = N.cwd();
      for (const p of parts) {
        if (!p) continue;
        cur = pathMod.isAbsolute(p) ? p : cur + '/' + p;
      }
      return pathMod.normalize(cur);
    },
    dirname(p) {
      p = String(p).replace(/[\\/]+$/, '');
      const i = Math.max(p.lastIndexOf('/'), p.lastIndexOf('\\'));
      if (i < 0) return '.';
      if (i === 0) return sep;
      return p.slice(0, i);
    },
    basename(p, ext) {
      p = String(p).replace(/[\\/]+$/, '');
      const i = Math.max(p.lastIndexOf('/'), p.lastIndexOf('\\'));
      let b = i >= 0 ? p.slice(i + 1) : p;
      if (ext && b.endsWith(ext)) b = b.slice(0, b.length - ext.length);
      return b;
    },
    extname(p) {
      const b = pathMod.basename(p);
      const i = b.lastIndexOf('.');
      return i > 0 ? b.slice(i) : '';
    },
    parse(p) {
      const dir = pathMod.dirname(p), base = pathMod.basename(p), ext = pathMod.extname(p);
      return { root: pathMod.isAbsolute(p) ? (isWin && /^[A-Za-z]:/.test(p) ? p.slice(0, 3) : sep) : '', dir, base, ext, name: ext ? base.slice(0, -ext.length) : base };
    },
    format(o) { return (o.dir ? o.dir + sep : '') + (o.base || (o.name || '') + (o.ext || '')); },
    relative(from, to) {
      const a = pathMod.resolve(from).replace(/\\/g, '/').split('/').filter(Boolean);
      const b = pathMod.resolve(to).replace(/\\/g, '/').split('/').filter(Boolean);
      let i = 0; while (i < a.length && i < b.length && a[i] === b[i]) i++;
      return [...Array(a.length - i).fill('..'), ...b.slice(i)].join(sep) || '.';
    },
  };
  M.path = pathMod;

  function wrapStat(s) {
    return {
      ...s,
      isFile: () => s.isFile,
      isDirectory: () => s.isDirectory,
      isSymbolicLink: () => false,
    };
  }
  function rmRec(p, opts = {}) {
    if (!Fs.exists(p)) { if (opts.force) return; throw new Error('ENOENT: ' + p); }
    const st = Fs.stat(p);
    if (st.isDirectory) {
      if (!opts.recursive) throw new Error('EISDIR: ' + p);
      for (const name of Fs.readdir(p, false)) rmRec(pathMod.join(p, name), opts);
      Fs.rmdir(p);
    } else {
      Fs.unlink(p);
    }
  }
  const fsPromises = {
    readFile: async (p, o) => fsMod.readFileSync(p, o),
    writeFile: async (p, d, o) => fsMod.writeFileSync(p, d, o),
    appendFile: async (p, d, o) => fsMod.appendFileSync(p, d, o),
    stat: async (p) => fsMod.statSync(p),
    lstat: async (p) => fsMod.lstatSync(p),
    readdir: async (p, o) => fsMod.readdirSync(p, o),
    mkdir: async (p, o) => fsMod.mkdirSync(p, o),
    rmdir: async (p, o) => fsMod.rmdirSync(p, o),
    rm: async (p, o) => fsMod.rmSync(p, o),
    unlink: async (p) => fsMod.unlinkSync(p),
    rename: async (a, b) => fsMod.renameSync(a, b),
    copyFile: async (a, b) => fsMod.copyFileSync(a, b),
    realpath: async (p) => fsMod.realpathSync(p),
    chmod: async (p, m) => fsMod.chmodSync(p, m),
    access: async (p) => fsMod.accessSync(p),
  };
  const fsMod = {
    constants: { F_OK: 0, R_OK: 4, W_OK: 2, X_OK: 1 },
    promises: fsPromises,
    existsSync: (p) => Fs.exists(String(p)),
    readFileSync(p, opts) {
      const ab = Fs.readFile(String(p));
      const enc = typeof opts === 'string' ? opts : opts?.encoding;
      const u8 = new Uint8Array(ab);
      return enc ? N.utf8Decode(u8) : u8;
    },
    writeFileSync: (p, d) => Fs.writeFile(String(p), d),
    appendFileSync: (p, d) => Fs.appendFile(String(p), d),
    statSync: (p) => wrapStat(Fs.stat(String(p))),
    lstatSync: (p) => wrapStat(Fs.stat(String(p))),
    readdirSync(p, opts) {
      const wt = !!(opts && opts.withFileTypes);
      const list = Fs.readdir(String(p), wt);
      return wt ? list.map((e) => ({ name: e.name, isFile: () => e.isFile, isDirectory: () => e.isDirectory, isSymbolicLink: () => false })) : list;
    },
    mkdirSync: (p, opts) => Fs.mkdir(String(p), !!(opts && opts.recursive)),
    rmdirSync: (p, opts) => opts?.recursive ? rmRec(String(p), opts) : Fs.rmdir(String(p)),
    rmSync: (p, opts) => rmRec(String(p), opts),
    unlinkSync: (p) => Fs.unlink(String(p)),
    renameSync: (a, b) => Fs.rename(String(a), String(b)),
    copyFileSync: (a, b) => Fs.copyFile(String(a), String(b)),
    realpathSync: (p) => Fs.realpath(String(p)),
    chmodSync: (p, m) => Fs.chmod(String(p), m | 0),
    accessSync(p) { if (!Fs.exists(String(p))) throw new Error('ENOENT: ' + p); },
    openSync: (p, flags = 'r') => Fs.open(String(p), String(flags)),
    readSync: (fd, buf, offset = 0, length = buf.byteLength) => {
      const ab = Fs.read(fd, length);
      const src = new Uint8Array(ab);
      buf.set(src, offset);
      return src.length;
    },
    writeSync: (fd, data) => Fs.write(fd, data),
    closeSync: (fd) => Fs.close(fd),
  };
  M.fs = fsMod;
  M['fs/promises'] = fsPromises;

  M.os = {
    EOL: isWin ? '\r\n' : '\n',
    devNull: isWin ? '\\\\.\\nul' : '/dev/null',
    platform: () => _info.os,
    arch: () => _info.arch,
    type: () => isWin ? 'Windows_NT' : _info.os === 'darwin' ? 'Darwin' : 'Linux',
    release: () => Os.release(),
    version: () => Os.release(),
    machine: () => _info.arch === 'x64' ? 'x86_64' : _info.arch,
    hostname: () => Os.hostname(),
    homedir: () => Os.homedir(),
    tmpdir: () => Os.tmpdir(),
    cpus: () => Os.cpus(),
    totalmem: () => Os.mem().total,
    freemem: () => Os.mem().free,
    uptime: () => Os.uptime(),
    loadavg: () => [0, 0, 0],
    userInfo: () => Os.userInfo(),
    networkInterfaces: () => Net.getInterfaces(),
    endianness: () => 'LE',
    constants: { signals: { SIGINT: 2, SIGTERM: 15 } },
  };
}

/* ---------------------------------------------------------------- timing, process */
const t0 = Date.now();
def(G, 'performance', { now: () => N.now(), timeOrigin: t0, mark() {}, measure() {}, getEntriesByName: () => [], toJSON: () => ({}) });
def(G, 'queueMicrotask', (f) => { if (typeof f !== 'function') throw new TypeError('callback must be a function'); Promise.resolve().then(f); });
def(G, 'setImmediate', (f, ...a) => setTimeout(f, 0, ...a)); def(G, 'clearImmediate', (id) => clearTimeout(id));
def(G, 'requestIdleCallback', (f) => setTimeout(() => f({ didTimeout: false, timeRemaining: () => 10 }), 1)); def(G, 'cancelIdleCallback', (id) => clearTimeout(id));
const info = N.info();
const exitHooks = [];
const proc = {
  argv: [], env: {}, platform: info.os, arch: info.arch, version: 'v' + info.version, versions: { oni: info.version, quickjs: info.quickjs },
  pid: 1, title: 'oni', exitCode: 0,
  cwd: () => N.cwd(), exit: (c) => { N.exit(c ?? proc.exitCode); },
  nextTick: (f, ...a) => Promise.resolve().then(() => f(...a)),
  hrtime: Object.assign((p) => { const n = N.now(), s = Math.floor(n / 1000), ns = Math.floor((n % 1000) * 1e6); return p ? [s - p[0] - (ns < p[1] ? 1 : 0), ns - p[1] + (ns < p[1] ? 1e9 : 0)] : [s, ns]; }, { bigint: () => BigInt(Math.floor(N.now() * 1e6)) }),
  uptime: () => N.now() / 1000, memoryUsage: () => ({ rss: 0, heapTotal: 0, heapUsed: 0, external: 0 }),
  stdout: { write: (s) => { N.print(String(s).replace(/\n$/, ''), false); return true; }, isTTY: false, columns: 80 },
  stderr: { write: (s) => { N.print(String(s).replace(/\n$/, ''), true); return true; }, isTTY: false },
  on: (ev, f) => { if (ev === 'exit') exitHooks.push(f); return proc; }, once: (ev, f) => proc.on(ev, f), off: () => proc, emitWarning: (w) => N.print('Warning: ' + w, true),
};
def(G, 'process', proc);
def(G, '__oniExit', (code) => { code = code || proc.exitCode | 0; for (const f of exitHooks) { try { f(code); } catch (e) { reportError(e); } } return code || proc.exitCode | 0; });

/* ---------------------------------------------------------------- Image, ImageBitmap, OffscreenCanvas */
class Image extends EventTarget {
  constructor(w, h) { super(); def(this, '_bitmap', null); this._src = ''; this.complete = false; this.crossOrigin = null; this.onload = null; this.onerror = null; this.alt = ''; this.decoding = 'auto'; this.loading = 'eager'; if (w) this._w = w; if (h) this._h = h; }
  get src() { return this._src; }
  set src(v) {
    this._src = String(v); this.complete = false; def(this, '_bitmap', null);
    const token = (this._tok = (this._tok || 0) + 1);
    const finish = (bytes) => {
      if (token !== this._tok) return;
      def(this, '_bitmap', N.decodeImage(bytes));
      this.complete = true;
      this.dispatchEvent(new Event('load'));
    };
    const fail = (e) => {
      if (token !== this._tok) return;
      this.complete = true;
      const ev = new Event('error'); ev.error = e;
      this.dispatchEvent(ev);
      if (!this.onerror && !(this._l && this._l.error)) reportError(new Error('Image load failed: ' + this._src + ' (' + e.message + ')'));
    };
    if (/^https?:\/\//i.test(this._src)) {
      fetch(this._src).then((r) => {
        if (!r.ok) throw new Error('HTTP ' + r.status);
        return r.bytes();
      }).then(finish).catch(fail);
    } else {
      setTimeout(() => {
        if (token !== this._tok) return;
        try { finish(loadBytes(this._src)); } catch (e) { fail(e); }
      }, 0);
    }
  }
  get width() { return this._bitmap ? this._bitmap.width : this._w || 0; } get height() { return this._bitmap ? this._bitmap.height : this._h || 0; }
  get naturalWidth() { return this._bitmap ? this._bitmap.width : 0; } get naturalHeight() { return this._bitmap ? this._bitmap.height : 0; }
  decode() { return new Promise((res, rej) => { if (this._bitmap) return res(); this.addEventListener('load', () => res(), { once: true }); this.addEventListener('error', () => rej(new DOMException('image decode failed', 'EncodingError')), { once: true }); }); }
}
def(G, 'Image', Image); def(G, 'HTMLImageElement', Image);
def(G, 'createImageBitmap', (src, ...a) => new Promise((res, rej) => {
  try {
    if (src instanceof Blob) return res(N.decodeImage(src._bytes));
    if (src instanceof ImageData) { const c = new HTMLCanvasElement(src.width, src.height); c.getContext('2d').putImageData(src, 0, 0); src = c; }
    const nums = a.filter((x) => typeof x === 'number');
    res(nums.length >= 4 ? N.cropBitmap(src, ...nums.slice(0, 4)) : N.cropBitmap(src));
  } catch (e) { rej(e); }
}));

const mimeOf = (t) => (t === 'image/jpeg' || t === 'image/bmp' ? t : 'image/png');
Object.defineProperties(HTMLCanvasElement.prototype, {
  style: { get() { return this._style || def(this, '_style', { width: '', height: '', cursor: '', display: '', setProperty() {}, getPropertyValue: () => '' }) && this._style; }, configurable: true },
  clientWidth: { get() { return this.width; } }, clientHeight: { get() { return this.height; } },
  offsetWidth: { get() { return this.width; } }, offsetHeight: { get() { return this.height; } },
  parentElement: { get() { return null; } }, parentNode: { get() { return null; } }, isConnected: { get() { return true; } },
});
Object.assign(HTMLCanvasElement.prototype, {
  getBoundingClientRect() { const w = this.width, h = this.height; return { x: 0, y: 0, left: 0, top: 0, right: w, bottom: h, width: w, height: h }; },
  toBlob(cb, type, q) { const t = mimeOf(type); const b = this.toBuffer(t, q); setTimeout(() => cb(new Blob([b], { type: t })), 0); },
  focus() {}, blur() {}, setPointerCapture() {}, releasePointerCapture() {}, requestPointerLock() {}, requestFullscreen() { return Promise.resolve(); },
  setAttribute(k, v) { if (k === 'width' || k === 'height') this[k] = parseInt(v); }, getAttribute(k) { return k === 'width' || k === 'height' ? String(this[k]) : null; },
  save(path, type) { N.writeFile(path, this.toBuffer(type || (/\.jpe?g$/i.test(path) ? 'image/jpeg' : /\.bmp$/i.test(path) ? 'image/bmp' : 'image/png'))); },
  tabIndex: 0, nodeName: 'CANVAS', tagName: 'CANVAS', nodeType: 1,
});
class OffscreenCanvas extends HTMLCanvasElement {
  constructor(w, h) { if (arguments.length < 2) throw new TypeError('2 arguments required'); super(w, h); }
  convertToBlob(o = {}) { const t = mimeOf(o.type); return Promise.resolve(new Blob([this.toBuffer(t, o.quality)], { type: t })); }
  transferToImageBitmap() { const b = N.cropBitmap(this); this.getContext('2d').clearRect(0, 0, this.width, this.height); return b; }
}
def(G, 'OffscreenCanvas', OffscreenCanvas);
def(G, 'OffscreenCanvasRenderingContext2D', CanvasRenderingContext2D);

/* ---------------------------------------------------------------- fonts */
function fontSource(src) {
  if (typeof src === 'string') { const m = /url\(\s*["']?([^"')]+)["']?\s*\)/.exec(src); return loadBytes(m ? m[1] : src); }
  if (src instanceof ArrayBuffer) return new Uint8Array(src);
  if (ArrayBuffer.isView(src)) return new Uint8Array(src.buffer, src.byteOffset, src.byteLength);
  throw new TypeError('unsupported font source');
}
class FontFace {
  constructor(family, source, desc = {}) {
    this.family = String(family).replace(/^["']|["']$/g, ''); this.style = desc.style || 'normal'; this.weight = String(desc.weight || '400'); this.status = 'unloaded';
    def(this, '_src', source); this.loaded = new Promise((r, j) => { def(this, '_res', r); def(this, '_rej', j); }); this.loaded.catch(() => {});
  }
  load() {
    if (this.status === 'loaded') return Promise.resolve(this);
    try {
      const w = this.weight === 'bold' ? 700 : this.weight === 'normal' ? 400 : parseInt(this.weight) || 400;
      if (!N.registerFont(this.family, fontSource(this._src), w, this.style !== 'normal')) throw new Error('could not parse font');
      this.status = 'loaded'; this._res(this); return Promise.resolve(this);
    } catch (e) { this.status = 'error'; this._rej(e); return Promise.reject(e); }
  }
}
def(G, 'FontFace', FontFace);
const fontSet = { add(f) { f.load().catch(() => {}); return fontSet; }, delete() { return true; }, has() { return false; }, check() { return true; }, load: () => Promise.resolve([]), ready: Promise.resolve(), status: 'loaded', forEach() {}, addEventListener() {}, removeEventListener() {} };

/* ---------------------------------------------------------------- document / window / navigator */
const screenCanvas = () => N.screenCanvas();
class FakeElement extends EventTarget {
  constructor(tag) { super(); this.tagName = this.nodeName = tag.toUpperCase(); this.style = { setProperty() {} }; this.children = []; this.nodeType = 1; this.className = ''; this.dataset = {}; this.classList = { add() {}, remove() {}, toggle() {}, contains: () => false }; }
  appendChild(c) { this.children.push(c); return c; } removeChild(c) { return c; } append() {} remove() {} setAttribute() {} getAttribute() { return null; } removeAttribute() {}
  getBoundingClientRect() { return { x: 0, y: 0, left: 0, top: 0, right: 0, bottom: 0, width: 0, height: 0 }; } insertBefore(c) { return c; } contains() { return false; } cloneNode() { return new FakeElement(this.tagName); }
  querySelector() { return null; } querySelectorAll() { return []; } getElementsByTagName() { return []; } focus() {} blur() {} click() {}
}
const document = Object.assign(new EventTarget(), {
  nodeType: 9, readyState: 'complete', hidden: false, visibilityState: 'visible', fonts: fontSet, cookie: '', referrer: '', characterSet: 'UTF-8', currentScript: null,
  createElement(tag) { tag = String(tag).toLowerCase(); return tag === 'canvas' ? new HTMLCanvasElement(300, 150) : tag === 'img' || tag === 'image' ? new Image() : new FakeElement(tag); },
  createElementNS(ns, tag) { return this.createElement(tag); },
  createEvent(t) { return new Event(''); }, createTextNode: (t) => ({ nodeType: 3, textContent: t }),
  getElementById() { return screenCanvas(); },
  querySelector(sel) { return /canvas|^#/i.test(sel) ? screenCanvas() : null; },
  querySelectorAll(sel) { return /canvas/i.test(sel) ? [screenCanvas()] : []; },
  getElementsByTagName(t) { return String(t).toLowerCase() === 'canvas' ? [screenCanvas()] : []; },
  getElementsByClassName() { return []; }, hasFocus: () => true, exitFullscreen: () => Promise.resolve(),
  get title() { return this._title || ''; }, set title(t) { this._title = String(t); N.setTitle(this._title); },
});
document.body = new FakeElement('body'); document.head = new FakeElement('head'); document.documentElement = new FakeElement('html');
document.body.appendChild = function (c) { return c; }; document.documentElement.clientWidth = 800; document.documentElement.clientHeight = 600;
def(G, 'document', document);

class Storage {
  constructor() { def(this, '_m', new Map()); }
  get length() { return this._m.size; } key(i) { return [...this._m.keys()][i] ?? null; }
  getItem(k) { return this._m.has(String(k)) ? this._m.get(String(k)) : null; } setItem(k, v) { this._m.set(String(k), String(v)); }
  removeItem(k) { this._m.delete(String(k)); } clear() { this._m.clear(); }
}
def(G, 'Storage', Storage); def(G, 'localStorage', new Storage()); def(G, 'sessionStorage', new Storage());
def(G, 'navigator', { userAgent: `OniJS/${info.version} (${info.os}; ${info.arch})`, platform: info.os, language: 'en-US', languages: ['en-US', 'en'], hardwareConcurrency: 4, onLine: true, maxTouchPoints: 0, vendor: 'OniJS', clipboard: { writeText: (t) => { N.setClipboard(String(t)); return Promise.resolve(); }, readText: () => Promise.resolve(N.getClipboard()) }, getGamepads: () => [] });
def(G, 'location', { href: 'file://' + N.cwd() + '/', protocol: 'file:', host: '', hostname: '', port: '', pathname: N.cwd() + '/', search: '', hash: '', origin: 'file://', reload() {}, assign() {}, replace() {}, toString() { return this.href; } });
def(G, 'history', { pushState() {}, replaceState() {}, back() {}, forward() {}, length: 1, state: null });
def(G, 'matchMedia', (q) => ({ matches: false, media: q, addEventListener() {}, removeEventListener() {}, addListener() {}, removeListener() {} }));
def(G, 'getComputedStyle', () => ({ getPropertyValue: () => '' }));
Object.defineProperty(G, 'devicePixelRatio', { get() { return N.getDisplayScale(); }, configurable: true });
def(G, 'alert', (m) => N.print(String(m), false)); def(G, 'confirm', () => false); def(G, 'prompt', () => null);
def(G, 'ResizeObserver', class { observe() {} unobserve() {} disconnect() {} });
def(G, 'MutationObserver', class { observe() {} disconnect() {} takeRecords() { return []; } });
def(G, 'IntersectionObserver', class { observe() {} unobserve() {} disconnect() {} });
def(G, 'HTMLElement', FakeElement); def(G, 'Element', FakeElement); def(G, 'Node', FakeElement);
for (const k of ['window', 'self', 'parent', 'top', 'frames']) def(G, k, G);
mixin(G);
for (const k of ['innerWidth', 'outerWidth']) Object.defineProperty(G, k, { get() { return screenCanvas().width; }, configurable: true });
for (const k of ['innerHeight', 'outerHeight']) Object.defineProperty(G, k, { get() { return screenCanvas().height; }, configurable: true });
def(G, 'scrollX', 0); def(G, 'scrollY', 0); def(G, 'pageXOffset', 0); def(G, 'pageYOffset', 0); def(G, 'scrollTo', () => {});
def(G, 'screen', { get width() { return screenCanvas().width; }, get height() { return screenCanvas().height; }, availWidth: 0, availHeight: 0, colorDepth: 24, pixelDepth: 24 });
def(G, 'focus', () => N.focusWindow()); def(G, 'blur', () => {}); def(G, 'close', () => N.exit(0));
def(G, 'moveTo', (x, y) => N.setPosition(x | 0, y | 0));
def(G, 'resizeTo', (w, h) => N.resizeWindow(w | 0, h | 0));

/* the screen canvas: `canvas` is the window-backed HTMLCanvasElement */
Object.defineProperty(G, 'canvas', {
  get() { return screenCanvas(); },
  set(v) { Object.defineProperty(G, 'canvas', { value: v, writable: true, configurable: true, enumerable: true }); },
  configurable: true, enumerable: false,
});

/* ---------------------------------------------------------------- native input -> DOM events */
let downButton = -1;
const mouseInit = (e) => ({ clientX: e.x, clientY: e.y, pageX: e.x, pageY: e.y, screenX: e.x, screenY: e.y, offsetX: e.x, offsetY: e.y, movementX: e.dx, movementY: e.dy, button: e.button, buttons: e.buttons, bubbles: true, cancelable: true, ...mods(e.mods) });
function fire(ev, targets) { for (const t of targets) { ev.currentTarget = t; if (!ev.target) ev.target = targets[0]; t.dispatchEvent(ev); if (ev._stopProp) break; } }
def(G, '__oniDispatch', (e) => {
  const cv = screenCanvas(), path = [cv, document, G];
  switch (e.type) {
    case 'mousedown': case 'mouseup': case 'mousemove': {
      const init = mouseInit(e);
      const ptype = { mousedown: 'pointerdown', mouseup: 'pointerup', mousemove: 'pointermove' }[e.type];
      fire(new PointerEvent(ptype, init), path);
      fire(new MouseEvent(e.type, init), path);
      if (e.type === 'mousedown') { downButton = e.button; if (e.button === 2) fire(new MouseEvent('contextmenu', init), path); }
      if (e.type === 'mouseup' && downButton === e.button) { fire(new MouseEvent(e.button === 0 ? 'click' : 'auxclick', init), path); downButton = -1; }
      break;
    }
    case 'wheel': fire(new WheelEvent('wheel', { ...mouseInit(e), deltaX: e.dx, deltaY: e.dy }), path); break;
    case 'keydown': case 'keyup': { const ev = new KeyboardEvent(e.type, { key: e.key, code: e.code, repeat: e.repeat, bubbles: true, cancelable: true, ...mods(e.mods) }); fire(ev, [document, G]); break; }
    case 'resize': {
      if (cv.width !== e.w || cv.height !== e.h) { cv.width = e.w; cv.height = e.h; }
      fire(new Event('resize'), [G]); break;
    }
    case 'focus': case 'blur': case 'minimize': case 'maximize': case 'restore':
      fire(new Event(e.type), [G]); break;
    case 'move': { const ev = new Event('move'); ev.x = e.w; ev.y = e.h; fire(ev, [G]); break; }
    case 'mouseenter': case 'mouseleave': fire(new MouseEvent(e.type, mouseInit(e)), path); break;
    case 'text': { const ev = new Event('input', { bubbles: true }); ev.data = e.text; fire(ev, [document, G]); break; }
    case 'dropfile': case 'droptext': {
      const ev = new Event(e.type, { bubbles: true, cancelable: true });
      ev.x = e.x; ev.y = e.y; ev.data = e.drop || '';
      if (e.type === 'dropfile') ev.files = [e.drop || ''];
      fire(ev, path); break;
    }
    case 'touchstart': case 'touchmove': case 'touchend': {
      const ev = new Event(e.type, { bubbles: true, cancelable: true });
      const t = { identifier: e.id, clientX: e.x, clientY: e.y, pageX: e.x, pageY: e.y, screenX: e.x, screenY: e.y, target: cv };
      ev.touches = e.type === 'touchend' ? [] : [t]; ev.targetTouches = ev.touches; ev.changedTouches = [t];
      fire(ev, path); break;
    }
  }
});

/* ---------------------------------------------------------------- OniJS namespace */
def(G, 'OniJS', Object.freeze({
  version: info.version, platform: info.os, arch: info.arch, backend: info.platform, headless: info.headless,
  get canvas() { return screenCanvas(); },
  readFile: (p) => new Uint8Array(N.readFile(p)), readTextFile: (p) => N.utf8Decode(N.readFile(p)),
  writeFile: (p, d) => N.writeFile(p, d), exists: (p) => N.exists(p),
  loadFont(family, src, o = {}) { const w = o.weight === 'bold' ? 700 : parseInt(o.weight) || 400; const ok = N.registerFont(family, fontSource(src), w, o.style === 'italic'); if (!ok) throw new Error('could not load font: ' + family); },
  setTitle: (t) => N.setTitle(String(t)), quit: (c = 0) => N.exit(c),
  setFullscreen: (f) => N.setFullscreen(!!f),
  isFullscreen: () => N.isFullscreen(),
  setBordered: (b) => N.setBordered(!!b),
  setResizable: (r) => N.setResizable(!!r),
  setAlwaysOnTop: (o) => N.setAlwaysOnTop(!!o),
  setPosition: (x, y) => N.setPosition(x | 0, y | 0),
  getPosition: () => N.getPosition(),
  setSize: (w, h) => N.resizeWindow(w | 0, h | 0),
  setMinSize: (w, h) => N.setMinSize(w | 0, h | 0),
  setMaxSize: (w, h) => N.setMaxSize(w | 0, h | 0),
  setOpacity: (o) => N.setOpacity(+o),
  minimize: () => N.minimize(),
  maximize: () => N.maximize(),
  restore: () => N.restore(),
  show: () => N.showWindow(),
  hide: () => N.hideWindow(),
  focus: () => N.focusWindow(),
  setVsync: (v = 1) => N.setVsync(v | 0),
  setCursorVisible: (v) => N.setCursorVisible(!!v),
  setCursor: (name) => N.setCursor(String(name)),
  setRelativeMouse: (e) => N.setRelativeMouse(!!e),
  getClipboard: () => N.getClipboard(),
  setClipboard: (t) => N.setClipboard(String(t)),
  getDisplayScale: () => N.getDisplayScale(),
  eval: (code, filename = '<eval>') => N.evalScript(String(code), String(filename)),
}));

G.__oniModules.oni = G.OniJS;
G.__oniModules.canvas = {
  get canvas() { return screenCanvas(); },
  Canvas: HTMLCanvasElement,
  OffscreenCanvas,
  Path2D,
  ImageData,
  Image,
  HTMLImageElement: Image,
  ImageBitmap,
  DOMMatrix,
  FontFace,
  createImageBitmap,
  loadImage: (src) => new Promise((res, rej) => {
    const img = new Image();
    img.onload = () => res(img);
    img.onerror = (e) => rej(e?.error || new Error('Failed to load image: ' + src));
    img.src = src;
  }),
};
})(globalThis);
