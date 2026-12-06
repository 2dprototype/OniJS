(function (exports) {
'use strict';
/* oni_dom facade: standards-shaped DOM objects on top of the native node tree (plugins/oni_dom.c). */
const n = exports.__n; delete exports.__n;
const G = globalThis;
const RealCanvas = G.HTMLCanvasElement, RealImage = G.Image, legacy = G.document;
const HTML_NS = 'http://www.w3.org/1999/xhtml', SVG_NS = 'http://www.w3.org/2000/svg', MATHML_NS = 'http://www.w3.org/1998/Math/MathML', XML_NS = 'http://www.w3.org/XML/1998/namespace', XMLNS_NS = 'http://www.w3.org/2000/xmlns/';
const INTERNAL = Symbol('internal');
const hide = (o, k, v) => Object.defineProperty(o, k, { value: v, writable: true, configurable: true, enumerable: false });
const lc = (s) => String(s).toLowerCase();
const DOMEx = (m, name) => new G.DOMException(m, name);
let version = 0; const touch = () => { version++; };
const wrappers = new Map();

/* ------------------------------------------------------------ events */
const EV = G.EventTarget, EventC = G.Event;
for (const [k, v] of [['NONE', 0], ['CAPTURING_PHASE', 1], ['AT_TARGET', 2], ['BUBBLING_PHASE', 3]]) if (!(k in EventC)) Object.defineProperty(EventC, k, { value: v });
if (!('eventPhase' in EventC.prototype)) {
  Object.defineProperties(EventC.prototype, {
    eventPhase: { get() { return this._phase || 0; }, configurable: true },
    srcElement: { get() { return this.target; }, configurable: true },
    returnValue: { get() { return !this.defaultPrevented; }, set(v) { if (!v) this.preventDefault(); }, configurable: true },
    cancelBubble: { get() { return !!this._stopProp; }, set(v) { if (v) this.stopPropagation(); }, configurable: true },
    composed: { get() { return false; }, configurable: true },
    composedPath: { value() { return this._path ? this._path.slice() : []; }, writable: true, configurable: true },
    initEvent: { value(t, b, c) { this.type = String(t); this.bubbles = !!b; this.cancelable = !!c; }, writable: true, configurable: true },
  });
}
function invoke(t, ev, capture) {
  const L = t._l && t._l[ev.type];
  ev.currentTarget = t;
  if (capture !== true) { const h = t['on' + ev.type]; if (typeof h === 'function') { try { h.call(t, ev); } catch (e) { G.reportError(e); } } }
  if (!L) return;
  for (const e of L.slice()) {
    if (capture !== null && !!e.capture !== capture) continue;
    if (e.removed) continue;
    if (e.once) removeL(t, ev.type, e.fn, e.capture);
    try { typeof e.fn === 'function' ? e.fn.call(t, ev) : e.fn.handleEvent(ev); } catch (er) { G.reportError(er); }
    if (ev._stop) break;
  }
}
function addL(t, type, fn, opts) {
  if (fn == null) return;
  const o = typeof opts === 'boolean' ? { capture: opts } : (opts || {});
  if (o.signal && o.signal.aborted) return;
  const L = t._l || hide(t, '_l', Object.create(null)) && t._l;
  const arr = L[type] || (L[type] = []), capture = !!o.capture;
  if (arr.some((e) => e.fn === fn && !!e.capture === capture)) return;
  const e = { fn, once: !!o.once, capture, passive: !!o.passive };
  arr.push(e);
  if (o.signal) o.signal.addEventListener('abort', () => removeL(t, type, fn, capture), { once: true });
}
function removeL(t, type, fn, opts) {
  const capture = typeof opts === 'boolean' ? opts : !!(opts && opts.capture);
  const a = t._l && t._l[type]; if (!a) return;
  const i = a.findIndex((e) => e.fn === fn && !!e.capture === capture);
  if (i >= 0) { a[i].removed = true; a.splice(i, 1); }
}
function dispatch(target, ev) {
  if (!(ev instanceof EventC)) throw new TypeError('parameter 1 is not of type \'Event\'.');
  if (ev._busy) throw DOMEx('The event is already being dispatched.', 'InvalidStateError');
  ev._busy = true; ev._stop = ev._stopProp = false; ev.target = target;
  const path = [];
  for (let x = target; x; x = x.nodeType === 9 ? (x._defaultView ? G : null) : x.parentNode) path.push(x);
  ev._path = path;
  ev._phase = 1;
  for (let i = path.length - 1; i > 0 && !ev._stopProp; i--) invoke(path[i], ev, true);
  if (!ev._stopProp) { ev._phase = 2; invoke(target, ev, null); }
  if (ev.bubbles) { ev._phase = 3; for (let i = 1; i < path.length && !ev._stopProp; i++) invoke(path[i], ev, false); }
  ev._phase = 0; ev.currentTarget = null; ev._busy = false; ev._path = [];
  return !ev.defaultPrevented;
}

/* ------------------------------------------------------------ base Node */
const wrapOf = (id) => id ? wrap(id) : null;
const init = (o, id) => { hide(o, '_id', id); wrappers.set(id, o); return o; };
const isNode = (x) => x && typeof x === 'object' && x._id !== undefined;
const need = (x, what = 'Node') => { if (!isNode(x)) throw new TypeError(`parameter 1 is not of type '${what}'.`); return x; };

class Node extends EV {
  constructor(t) { super(); if (t !== INTERNAL) throw new TypeError('Illegal constructor'); }
  get nodeType() { return n.type(this._id); }
  get nodeName() { return '#node'; }
  get nodeValue() { return null; } set nodeValue(v) {}
  get parentNode() { return wrapOf(n.parent(this._id)); }
  get parentElement() { const p = this.parentNode; return p && p.nodeType === 1 ? p : null; }
  get firstChild() { return wrapOf(n.first(this._id)); }
  get lastChild() { return wrapOf(n.last(this._id)); }
  get previousSibling() { return wrapOf(n.prev(this._id)); }
  get nextSibling() { return wrapOf(n.next(this._id)); }
  get childNodes() { return this._cn || hide(this, '_cn', live(NodeList.prototype, () => n.children(this._id, 0).map(wrap))) && this._cn; }
  get ownerDocument() { if (this.nodeType === 9) return null; if (this._doc) return this._doc; let id = this._id, p; while ((p = n.parent(id))) id = p; return n.type(id) === 9 ? wrap(id) : defaultDoc; }
  get isConnected() { let id = this._id, p; while ((p = n.parent(id))) id = p; return n.type(id) === 9; }
  get baseURI() { return defaultDoc.URL; }
  get textContent() { return n.text(this._id); }
  set textContent(v) { setText(this, v); }
  get nodeFlag() { return 0; }
  hasChildNodes() { return n.first(this._id) !== 0; }
  getRootNode() { let x = this, p; while ((p = x.parentNode)) x = p; return x; }
  contains(o) { if (o == null) return false; need(o); for (let id = o._id; id; id = n.parent(id)) if (id === this._id) return true; return false; }
  appendChild(c) { need(c); insert(this, c, null); return c; }
  insertBefore(c, ref) { need(c); if (ref != null) need(ref); insert(this, c, ref ?? null); return c; }
  removeChild(c) { need(c); if (n.parent(c._id) !== this._id) throw DOMEx('The node to be removed is not a child of this node.', 'NotFoundError'); n.remove(c._id); touch(); return c; }
  replaceChild(c, old) {
    need(c); need(old);
    if (n.parent(old._id) !== this._id) throw DOMEx('The node to be replaced is not a child of this node.', 'NotFoundError');
    if (c === old) return old;
    const ref = old.nextSibling === c ? c.nextSibling : old.nextSibling;
    n.remove(old._id); insert(this, c, ref); return old;
  }
  cloneNode(deep = false) { return cloneOf(this, !!deep); }
  isSameNode(o) { return o === this; }
  isEqualNode(o) { return !!o && o.nodeType === this.nodeType && n.ser(o._id, 1) === n.ser(this._id, 1); }
  normalize() {
    for (let c = this.firstChild; c;) {
      const nx = c.nextSibling;
      if (c.nodeType === 3) {
        if (c.data === '') n.remove(c._id);
        else { let m; while ((m = c.nextSibling) && m.nodeType === 3) { n.setData(c._id, c.data + m.data); n.remove(m._id); } }
      } else c.normalize();
      c = c.nodeType === 3 && !n.parent(c._id) ? nx : (c.nextSibling === nx ? nx : c.nextSibling);
    }
    touch();
  }
  compareDocumentPosition(o) {
    need(o); if (o === this) return 0;
    const chain = (x) => { const a = []; for (let id = x._id; id; id = n.parent(id)) a.unshift(id); return a; };
    const a = chain(this), b = chain(o);
    if (a[0] !== b[0]) return 1 | 32 | (this._id < o._id ? 4 : 2);
    if (a.length < b.length && a.every((v, i) => v === b[i])) return 16 | 4;
    if (b.length < a.length && b.every((v, i) => v === a[i])) return 8 | 2;
    let i = 0; while (a[i] === b[i]) i++;
    for (let s = n.next(a[i]); s; s = n.next(s)) if (s === b[i]) return 4;
    return 2;
  }
  lookupNamespaceURI() { return null; } isDefaultNamespace() { return false; } lookupPrefix() { return null; }
  addEventListener(t, f, o) { addL(this, String(t), f, o); }
  removeEventListener(t, f, o) { removeL(this, String(t), f, o); }
  dispatchEvent(ev) { return dispatch(this, ev); }
}
Object.assign(Node, { ELEMENT_NODE: 1, ATTRIBUTE_NODE: 2, TEXT_NODE: 3, CDATA_SECTION_NODE: 4, PROCESSING_INSTRUCTION_NODE: 7, COMMENT_NODE: 8, DOCUMENT_NODE: 9, DOCUMENT_TYPE_NODE: 10, DOCUMENT_FRAGMENT_NODE: 11,
  DOCUMENT_POSITION_DISCONNECTED: 1, DOCUMENT_POSITION_PRECEDING: 2, DOCUMENT_POSITION_FOLLOWING: 4, DOCUMENT_POSITION_CONTAINS: 8, DOCUMENT_POSITION_CONTAINED_BY: 16, DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC: 32 });
for (const k of Object.keys(Node)) Object.defineProperty(Node.prototype, k, { value: Node[k] });
Object.defineProperty(Node.prototype, 'nodeFlag', { value: undefined }); delete Node.prototype.nodeFlag;

function setText(node, v) {
  const t = node.nodeType;
  if (t === 3 || t === 8 || t === 4 || t === 7) { n.setData(node._id, v == null ? '' : String(v)); touch(); return; }
  if (t === 9 || t === 10) return;
  clearChildren(node._id);
  v = v == null ? '' : String(v);
  if (v) n.append(node._id, n.create(3, '', v), 0);
  touch();
}
function releaseTree(id) {
  const stack = [id]; while (stack.length) { const x = stack.pop(); if (wrappers.has(x)) return false; for (let c = n.first(x); c; c = n.next(c)) stack.push(c); }
  n.release(id); return true;
}
function clearChildren(id) { for (let c = n.first(id); c; c = n.first(id)) { n.remove(c); releaseTree(c); } }

function insert(parent, node, ref) {
  const pt = parent.nodeType, nt = node.nodeType;
  if (pt !== 1 && pt !== 9 && pt !== 11) throw DOMEx('This node type does not support this method.', 'HierarchyRequestError');
  if (nt === 9 || nt === 2) throw DOMEx('The new child is a document.', 'HierarchyRequestError');
  if (pt === 9 && nt === 3) throw DOMEx('Text nodes cannot be children of a document.', 'HierarchyRequestError');
  if (nt === 11) {
    const kids = n.children(node._id, 0);
    for (const k of kids) { const r = n.append(parent._id, k, ref ? ref._id : 0); if (r !== 1) throw DOMEx('Invalid reference node.', r === -1 ? 'NotFoundError' : 'HierarchyRequestError'); }
    touch(); return;
  }
  const r = n.append(parent._id, node._id, ref ? ref._id : 0);
  if (r === 0) throw DOMEx('The new child element contains the parent.', 'HierarchyRequestError');
  if (r === -1) throw DOMEx('The node before which the new node is to be inserted is not a child of this node.', 'NotFoundError');
  touch();
}
function toNode(x) { return isNode(x) ? x : new Text(String(x)); }
function toFragment(list) { if (list.length === 1) return toNode(list[0]); const f = new DocumentFragment(); for (const x of list) f.appendChild(toNode(x)); return f; }

/* ------------------------------------------------------------ live lists */
class NodeList {
  constructor() { throw new TypeError('Illegal constructor'); }
  item(i) { return this[i] ?? null; }
  forEach(f, t) { for (let i = 0; i < this.length; i++) f.call(t, this[i], i, this); }
  keys() { return Array.from({ length: this.length }, (_, i) => i)[Symbol.iterator](); }
  values() { return Array.from(this)[Symbol.iterator](); }
  entries() { return Array.from(this, (v, i) => [i, v])[Symbol.iterator](); }
}
Object.defineProperty(NodeList.prototype, Symbol.iterator, { value: Array.prototype[Symbol.iterator], writable: true, configurable: true });
Object.defineProperty(NodeList.prototype, Symbol.toStringTag, { value: 'NodeList', configurable: true });
class HTMLCollection {
  constructor() { throw new TypeError('Illegal constructor'); }
  item(i) { return this[i] ?? null; }
  namedItem(k) { for (let i = 0; i < this.length; i++) { const e = this[i]; if (e.id === k || e.getAttribute('name') === k) return e; } return null; }
}
Object.defineProperty(HTMLCollection.prototype, Symbol.iterator, { value: Array.prototype[Symbol.iterator], writable: true, configurable: true });
Object.defineProperty(HTMLCollection.prototype, Symbol.toStringTag, { value: 'HTMLCollection', configurable: true });
const isIdx = (k) => typeof k === 'string' && k !== '' && /^(0|[1-9]\d*)$/.test(k);
function live(proto, compute) {
  let ver = -1, arr = [];
  const get = () => { if (ver !== version) { arr = compute(); ver = version; } return arr; };
  return new Proxy(Object.create(proto), {
    get(t, k, r) {
      if (k === 'length') return get().length;
      if (isIdx(k)) return get()[k];
      if (typeof k === 'string' && !(k in t) && proto === HTMLCollection.prototype) { const e = r.namedItem(k); if (e) return e; }
      return Reflect.get(t, k, r);
    },
    has(t, k) { return isIdx(k) ? +k < get().length : k in t; },
    ownKeys() { return [...get().keys()].map(String); },
    getOwnPropertyDescriptor(t, k) { return isIdx(k) && +k < get().length ? { value: get()[k], enumerable: true, configurable: true, writable: false } : undefined; },
  });
}
const staticList = (a, proto = NodeList.prototype) => Object.setPrototypeOf(a, proto);
const elemsOf = (ids) => ids.map(wrap);

/* ------------------------------------------------------------ CharacterData & friends */
const CDMixin = {
  get data() { return n.getData(this._id) ?? ''; }, set data(v) { n.setData(this._id, v == null ? '' : String(v)); touch(); },
  get nodeValue() { return this.data; }, set nodeValue(v) { this.data = v; },
  get length() { return this.data.length; },
  substringData(o, c) { const d = this.data; if (o > d.length) throw DOMEx('Offset out of range.', 'IndexSizeError'); return d.substr(o, c); },
  appendData(s) { this.data += s; },
  insertData(o, s) { const d = this.data; if (o > d.length) throw DOMEx('Offset out of range.', 'IndexSizeError'); this.data = d.slice(0, o) + s + d.slice(o); },
  deleteData(o, c) { const d = this.data; if (o > d.length) throw DOMEx('Offset out of range.', 'IndexSizeError'); this.data = d.slice(0, o) + d.slice(o + c); },
  replaceData(o, c, s) { const d = this.data; if (o > d.length) throw DOMEx('Offset out of range.', 'IndexSizeError'); this.data = d.slice(0, o) + s + d.slice(o + c); },
};
const ChildMixin = {
  before(...a) { const p = this.parentNode; if (!p) return; const f = toFragment(a); let r = this.previousSibling; while (r && a.includes(r)) r = r.previousSibling; insert(p, f, r ? r.nextSibling : p.firstChild); },
  after(...a) { const p = this.parentNode; if (!p) return; let r = this.nextSibling; while (r && a.includes(r)) r = r.nextSibling; insert(p, toFragment(a), r); },
  replaceWith(...a) { const p = this.parentNode; if (!p) return; let r = this.nextSibling; while (r && a.includes(r)) r = r.nextSibling; n.remove(this._id); insert(p, toFragment(a), r); },
  remove() { if (n.parent(this._id)) { n.remove(this._id); touch(); } },
};
const SiblingMixin = {
  get previousElementSibling() { for (let s = n.prev(this._id); s; s = n.prev(s)) if (n.type(s) === 1) return wrap(s); return null; },
  get nextElementSibling() { for (let s = n.next(this._id); s; s = n.next(s)) if (n.type(s) === 1) return wrap(s); return null; },
};
const mix = (C, ...ms) => { for (const m of ms) Object.defineProperties(C.prototype, Object.getOwnPropertyDescriptors(m)); };

class CharacterData extends Node {}
mix(CharacterData, CDMixin, ChildMixin, SiblingMixin);
class Text extends CharacterData {
  constructor(d = '') { super(INTERNAL); init(this, n.create(3, '', String(d))); }
  get nodeName() { return '#text'; }
  get wholeText() { let s = this; while (s.previousSibling && s.previousSibling.nodeType === 3) s = s.previousSibling; let t = ''; for (; s && s.nodeType === 3; s = s.nextSibling) t += s.data; return t; }
  get assignedSlot() { return null; }
  splitText(o) {
    const d = this.data; if (o > d.length) throw DOMEx('Offset out of range.', 'IndexSizeError');
    const t = new Text(d.slice(o)); this.data = d.slice(0, o);
    const p = this.parentNode; if (p) insert(p, t, this.nextSibling); return t;
  }
}
class CDATASection extends Text { get nodeName() { return '#cdata-section'; } }
class Comment extends CharacterData {
  constructor(d = '') { super(INTERNAL); init(this, n.create(8, '', String(d))); }
  get nodeName() { return '#comment'; }
}
class ProcessingInstruction extends CharacterData { get target() { return n.name(this._id); } get nodeName() { return this.target; } }
class DocumentType extends Node {
  get nodeName() { return this.name; } get name() { return n.name(this._id); } get publicId() { return ''; } get systemId() { return ''; }
}
mix(DocumentType, ChildMixin);

/* ------------------------------------------------------------ ParentNode mixin */
function qsaIds(root, sel, first) {
  const ids = n.qsa(root._id, String(sel), first ? 1 : 0);
  if (ids === null) throw DOMEx(`'${sel}' is not a valid selector.`, 'SyntaxError');
  return ids;
}
const ParentMixin = {
  get children() { return this._ch || hide(this, '_ch', live(HTMLCollection.prototype, () => n.children(this._id, 1).map(wrap))) && this._ch; },
  get firstElementChild() { for (let c = n.first(this._id); c; c = n.next(c)) if (n.type(c) === 1) return wrap(c); return null; },
  get lastElementChild() { for (let c = n.last(this._id); c; c = n.prev(c)) if (n.type(c) === 1) return wrap(c); return null; },
  get childElementCount() { return n.children(this._id, 1).length; },
  append(...a) { insert(this, toFragment(a.length ? a : ['']), null); },
  prepend(...a) { insert(this, toFragment(a.length ? a : ['']), this.firstChild); },
  replaceChildren(...a) { clearChildren(this._id); touch(); if (a.length) insert(this, toFragment(a), null); },
  querySelector(s) { const r = qsaIds(this, s, true); return r.length ? wrap(r[0]) : null; },
  querySelectorAll(s) { return staticList(elemsOf(qsaIds(this, s, false))); },
  getElementById(id) { return wrapOf(n.byId(this._id, String(id))); },
};

/* ------------------------------------------------------------ DocumentFragment */
class DocumentFragment extends Node {
  constructor() { super(INTERNAL); init(this, n.create(11, '', null)); }
  get nodeName() { return '#document-fragment'; }
}
mix(DocumentFragment, ParentMixin);

/* ------------------------------------------------------------ Attr / NamedNodeMap / DOMTokenList / style / dataset */
class Attr {
  constructor(el, name) { hide(this, '_el', el); hide(this, '_n', name); }
  get name() { return this._n; } get localName() { return this._n.replace(/^.*:/, ''); } get prefix() { return this._n.includes(':') ? this._n.split(':')[0] : null; }
  get namespaceURI() { return null; } get specified() { return true; } get ownerElement() { return this._el; } get nodeType() { return 2; } get nodeName() { return this._n; }
  get value() { return this._el ? this._el.getAttribute(this._n) ?? '' : this._v ?? ''; } set value(v) { if (this._el) this._el.setAttribute(this._n, v); else hide(this, '_v', String(v)); }
  get nodeValue() { return this.value; } get textContent() { return this.value; }
}
function namedNodeMap(el) {
  const names = () => el.getAttributeNames();
  const base = {
    get length() { return names().length; },
    item(i) { const a = names()[i]; return a === undefined ? null : new Attr(el, a); },
    getNamedItem(k) { return el.hasAttribute(k) ? new Attr(el, el._key(k)) : null; },
    setNamedItem(a) { el.setAttribute(a.name, a.value); return a; },
    removeNamedItem(k) { const a = this.getNamedItem(k); if (!a) throw DOMEx('Not found', 'NotFoundError'); el.removeAttribute(k); return a; },
    [Symbol.iterator]() { return names().map((k) => new Attr(el, k))[Symbol.iterator](); },
  };
  Object.defineProperty(base, Symbol.toStringTag, { value: 'NamedNodeMap' });
  return new Proxy(base, {
    get(t, k, r) { if (isIdx(k)) return t.item(+k) ?? undefined; if (typeof k === 'string' && !(k in t)) return t.getNamedItem(k) ?? undefined; return Reflect.get(t, k, r); },
    has(t, k) { return isIdx(k) ? +k < names().length : k in t; },
  });
}
class DOMTokenList {
  constructor(el, attr) { hide(this, '_el', el); hide(this, '_a', attr); }
  _t() { const v = this._el.getAttribute(this._a); return v ? [...new Set(v.split(/[ \t\n\f\r]+/).filter(Boolean))] : []; }
  _w(a) { this._el.setAttribute(this._a, a.join(' ')); }
  _chk(t) { t = String(t); if (t === '') throw DOMEx('The token provided must not be empty.', 'SyntaxError'); if (/[ \t\n\f\r]/.test(t)) throw DOMEx(`The token provided ('${t}') contains HTML space characters, which are not valid in tokens.`, 'InvalidCharacterError'); return t; }
  get length() { return this._t().length; }
  get value() { return this._el.getAttribute(this._a) ?? ''; } set value(v) { this._el.setAttribute(this._a, v); }
  item(i) { return this._t()[i] ?? null; }
  contains(t) { return this._t().includes(String(t)); }
  add(...ts) { const a = this._t(); for (const t of ts) { const s = this._chk(t); if (!a.includes(s)) a.push(s); } this._w(a); }
  remove(...ts) { let a = this._t(); for (const t of ts) { const s = this._chk(t); a = a.filter((x) => x !== s); } this._w(a); }
  toggle(t, force) { t = this._chk(t); const has = this.contains(t); if (has && force !== true) { this.remove(t); return false; } if (!has && force !== false) { this.add(t); return true; } return has; }
  replace(o, nw) { o = this._chk(o); nw = this._chk(nw); const a = this._t(); const i = a.indexOf(o); if (i < 0) return false; a[i] = nw; this._w([...new Set(a)]); return true; }
  supports() { return true; }
  forEach(f, t) { this._t().forEach((v, i) => f.call(t, v, i, this)); }
  keys() { return this._t().keys(); } values() { return this._t().values(); } entries() { return this._t().entries(); }
  [Symbol.iterator]() { return this._t().values(); }
  toString() { return this.value; }
}
function tokenList(el, attr) {
  return new Proxy(new DOMTokenList(el, attr), { get(t, k, r) { return isIdx(k) ? t.item(+k) ?? undefined : Reflect.get(t, k, t); }, set(t, k, v) { return Reflect.set(t, k, v, t); } });
}

const kebab = (p) => p === 'cssFloat' ? 'float' : p.replace(/^(webkit|moz|ms|o)(?=[A-Z])/, '-$1').replace(/[A-Z]/g, (m) => '-' + m.toLowerCase());
function parseCss(s) {
  const out = []; let cur = '', q = '', depth = 0;
  const flush = () => { const i = cur.indexOf(':'); if (i > 0) { let v = cur.slice(i + 1).trim(), imp = ''; const m = /\s*!\s*important\s*$/i.exec(v); if (m) { v = v.slice(0, m.index); imp = 'important'; } const k = cur.slice(0, i).trim(); if (k && v) out.push([k.startsWith('--') ? k : lc(k), v, imp]); } cur = ''; };
  for (const c of s || '') { if (q) { cur += c; if (c === q) q = ''; } else if (c === '"' || c === '\'') { q = c; cur += c; } else if (c === '(') { depth++; cur += c; } else if (c === ')') { depth--; cur += c; } else if (c === ';' && !depth) flush(); else cur += c; }
  flush(); return out;
}
class CSSStyleDeclaration {
  constructor(el) { hide(this, '_el', el); }
  _m() { return parseCss(this._el.getAttribute('style')); }
  _w(m) { if (m.length) this._el.setAttribute('style', m.map(([k, v, i]) => `${k}: ${v}${i ? ' !' + i : ''};`).join(' ')); else this._el.removeAttribute('style'); }
  get cssText() { return this._m().map(([k, v, i]) => `${k}: ${v}${i ? ' !' + i : ''};`).join(' '); } set cssText(v) { this._el.setAttribute('style', String(v)); }
  get length() { return this._m().length; }
  get parentRule() { return null; }
  item(i) { return this._m()[i]?.[0] ?? ''; }
  getPropertyValue(p) { p = String(p); const k = p.startsWith('--') ? p : lc(p); return this._m().find((e) => e[0] === k)?.[1] ?? ''; }
  getPropertyPriority(p) { return this._m().find((e) => e[0] === lc(p))?.[2] ?? ''; }
  setProperty(p, v, pr = '') { p = String(p); const k = p.startsWith('--') ? p : lc(p); const m = this._m().filter((e) => e[0] !== k); if (v !== null && v !== undefined && String(v) !== '') m.push([k, String(v), pr ? 'important' : '']); this._w(m); }
  removeProperty(p) { const k = lc(p); const m = this._m(); const old = m.find((e) => e[0] === k)?.[1] ?? ''; this._w(m.filter((e) => e[0] !== k)); return old; }
  [Symbol.iterator]() { return this._m().map((e) => e[0])[Symbol.iterator](); }
}
const styleOf = (el) => new Proxy(new CSSStyleDeclaration(el), {
  get(t, k, r) { if (typeof k === 'symbol' || k in t) return Reflect.get(t, k, t); if (isIdx(k)) return t.item(+k); return t.getPropertyValue(kebab(k)); },
  set(t, k, v) { if (typeof k === 'symbol' || k in t) return Reflect.set(t, k, v, t); t.setProperty(kebab(k), v); return true; },
  has(t, k) { return k in t || typeof k === 'string'; },
});
const datasetOf = (el) => new Proxy({}, {
  get(t, k) { return typeof k === 'string' ? el.getAttribute('data-' + kebab(k)) ?? undefined : undefined; },
  set(t, k, v) { el.setAttribute('data-' + kebab(k), String(v)); return true; },
  has(t, k) { return typeof k === 'string' && el.hasAttribute('data-' + kebab(k)); },
  deleteProperty(t, k) { el.removeAttribute('data-' + kebab(k)); return true; },
  ownKeys() { return el.getAttributeNames().filter((a) => a.startsWith('data-')).map((a) => a.slice(5).replace(/-([a-z])/g, (_, c) => c.toUpperCase())); },
  getOwnPropertyDescriptor(t, k) { const v = typeof k === 'string' ? el.getAttribute('data-' + kebab(k)) : null; return v === null ? undefined : { value: v, enumerable: true, configurable: true, writable: true }; },
});

/* ------------------------------------------------------------ Element */
const VOID = new Set(['area', 'base', 'br', 'col', 'embed', 'hr', 'img', 'input', 'link', 'meta', 'param', 'source', 'track', 'wbr']);
class Element extends Node {
  get nodeName() { return this.tagName; }
  get namespaceURI() { return this._ns || HTML_NS; }
  get localName() { const q = n.name(this._id); return (this._ns || HTML_NS) === HTML_NS ? q : q.replace(/^.*:/, ''); }
  get prefix() { const q = n.name(this._id); return q.includes(':') && this.namespaceURI !== HTML_NS ? q.split(':')[0] : null; }
  get tagName() { const q = n.name(this._id); return (this._ns || HTML_NS) === HTML_NS ? q.toUpperCase() : q; }
  _key(k) { return (this._ns || HTML_NS) === HTML_NS ? lc(k) : String(k); }
  get id() { return n.getAttr(this._id, 'id') ?? ''; } set id(v) { this.setAttribute('id', v); }
  get className() { return n.getAttr(this._id, 'class') ?? ''; } set className(v) { this.setAttribute('class', v); }
  get classList() { return this._cl || hide(this, '_cl', tokenList(this, 'class')) && this._cl; }
  get slot() { return this.getAttribute('slot') ?? ''; } set slot(v) { this.setAttribute('slot', v); }
  get attributes() { return this._at || hide(this, '_at', namedNodeMap(this)) && this._at; }
  getAttribute(k) { return n.getAttr(this._id, this._key(k)); }
  getAttributeNS(ns, k) { return this.getAttribute(String(k).replace(/^.*:/, '')) ?? this.getAttribute(k); }
  getAttributeNames() { const a = n.attrs(this._id), r = []; for (let i = 0; i < a.length; i += 2) r.push(a[i]); return r; }
  getAttributeNode(k) { return this.hasAttribute(k) ? new Attr(this, this._key(k)) : null; }
  setAttribute(k, v) {
    k = String(k);
    if (!k || /[\s"'<>\/=]/.test(k)) throw DOMEx(`'${k}' is not a valid attribute name.`, 'InvalidCharacterError');
    const key = this._key(k); v = String(v);
    n.setAttr(this._id, key, v); touch();
    if (this._real) syncReal(this, key, v);
  }
  setAttributeNS(ns, q, v) { this.setAttribute(q, v); }
  setAttributeNode(a) { this.setAttribute(a.name, a.value); return a; }
  removeAttribute(k) { if (n.delAttr(this._id, this._key(k))) touch(); }
  removeAttributeNS(ns, k) { this.removeAttribute(k); }
  removeAttributeNode(a) { this.removeAttribute(a.name); return a; }
  hasAttribute(k) { return n.getAttr(this._id, this._key(k)) !== null; }
  hasAttributeNS(ns, k) { return this.hasAttribute(k); }
  hasAttributes() { return n.attrs(this._id).length > 0; }
  toggleAttribute(k, force) { const has = this.hasAttribute(k); if (has && force !== true) { this.removeAttribute(k); return false; } if (!has && force !== false) { this.setAttribute(k, ''); return true; } return has; }
  get innerHTML() { return n.ser(this._id, 0); }
  set innerHTML(h) { const t = this._target ? this._target() : this; clearChildren(t._id); n.parse(t._id, h == null ? '' : String(h)); touch(); }
  get outerHTML() { return n.ser(this._id, 1); }
  set outerHTML(h) {
    const p = this.parentNode; if (!p) return;
    if (p.nodeType === 9) throw DOMEx('This element has no parent node.', 'NoModificationAllowedError');
    const f = new DocumentFragment(); n.parse(f._id, String(h)); const ref = this.nextSibling; n.remove(this._id); insert(p, f, ref);
  }
  get innerText() { return this.textContent; } set innerText(v) { this.textContent = v; }
  insertAdjacentHTML(pos, html) {
    const f = new DocumentFragment(); n.parse(f._id, String(html)); this.insertAdjacentElement(pos, f, true);
  }
  insertAdjacentElement(pos, el, quiet) {
    const p = this.parentNode;
    switch (lc(pos)) {
      case 'beforebegin': if (!p) { if (quiet) return; return null; } insert(p, el, this); break;
      case 'afterbegin': insert(this, el, this.firstChild); break;
      case 'beforeend': insert(this, el, null); break;
      case 'afterend': if (!p) { if (quiet) return; return null; } insert(p, el, this.nextSibling); break;
      default: throw DOMEx(`The value provided ('${pos}') is not one of 'beforeBegin', 'afterBegin', 'beforeEnd', or 'afterEnd'.`, 'SyntaxError');
    }
    return quiet ? undefined : el;
  }
  insertAdjacentText(pos, t) { this.insertAdjacentElement(pos, new Text(String(t)), true); }
  matches(s) { const r = n.matches(this._id, String(s)); if (r === null) throw DOMEx(`'${s}' is not a valid selector.`, 'SyntaxError'); return r; }
  webkitMatchesSelector(s) { return this.matches(s); }
  closest(s) { for (let e = this; e && e.nodeType === 1; e = e.parentNode) if (e.matches(s)) return e; return null; }
  getElementsByTagName(t) { t = String(t); const all = t === '*'; const k = lc(t); return live(HTMLCollection.prototype, () => n.qsa(this._id, '*', 0).filter((i) => all || lc(n.name(i)) === k).map(wrap)); }
  getElementsByTagNameNS(ns, t) { return this.getElementsByTagName(t); }
  getElementsByClassName(c) { const want = String(c).split(/\s+/).filter(Boolean); return live(HTMLCollection.prototype, () => want.length ? n.qsa(this._id, '.' + want.map(cssEscape).join('.'), 0).map(wrap) : []); }
  getBoundingClientRect() { return { x: 0, y: 0, left: 0, top: 0, right: 0, bottom: 0, width: 0, height: 0, toJSON() { return this; } }; }
  getClientRects() { return []; }
  get offsetWidth() { return 0; } get offsetHeight() { return 0; } get offsetLeft() { return 0; } get offsetTop() { return 0; } get offsetParent() { return null; }
  get clientWidth() { return 0; } get clientHeight() { return 0; } get clientLeft() { return 0; } get clientTop() { return 0; }
  get scrollWidth() { return 0; } get scrollHeight() { return 0; } get scrollTop() { return 0; } set scrollTop(v) {} get scrollLeft() { return 0; } set scrollLeft(v) {}
  scrollIntoView() {} scrollTo() {} scrollBy() {}
  focus() { if (this.ownerDocument) hide(this.ownerDocument, '_active', this); this.dispatchEvent(new G.Event('focus')); } blur() { const d = this.ownerDocument; if (d && d._active === this) d._active = null; this.dispatchEvent(new G.Event('blur')); }
  click() { if (this.disabled) return; const ev = new G.MouseEvent('click', { bubbles: true, cancelable: true }); ev.isTrusted = false; this.dispatchEvent(ev); }
  attachShadow(init) { if (this._shadow) throw DOMEx('Shadow root already attached.', 'NotSupportedError'); const s = new ShadowRoot(); hide(s, '_host', this); hide(s, '_mode', init && init.mode || 'open'); hide(this, '_shadow', s); return s; }
  get shadowRoot() { return this._shadow && this._shadow._mode === 'open' ? this._shadow : null; }
  animate() { return { finished: Promise.resolve(), cancel() {}, play() {}, pause() {} }; }
  get style() { return this._st || hide(this, '_st', styleOf(this)) && this._st; } set style(v) { this.style.cssText = v; }
  get dataset() { return this._ds || hide(this, '_ds', datasetOf(this)) && this._ds; }
  get ariaLabel() { return this.getAttribute('aria-label'); } set ariaLabel(v) { this.setAttribute('aria-label', v); }
  get role() { return this.getAttribute('role'); } set role(v) { this.setAttribute('role', v); }
  get isContentEditable() { return this.getAttribute('contenteditable') === '' || this.getAttribute('contenteditable') === 'true'; }
}
mix(Element, ParentMixin, ChildMixin, SiblingMixin);
class ShadowRoot extends DocumentFragment { get host() { return this._host; } get mode() { return this._mode; } get innerHTML() { return n.ser(this._id, 0); } set innerHTML(h) { clearChildren(this._id); n.parse(this._id, String(h)); touch(); } }
function cssEscape(v) { return String(v).replace(/[^a-zA-Z0-9_\-\u0080-\uFFFF]/g, (c) => c.charCodeAt(0) === 0 ? '\uFFFD' : '\\' + c.charCodeAt(0).toString(16) + ' ').replace(/^(-?)(\d)/, (m, d, x) => d + '\\3' + x + ' '); }

/* HTML element classes with reflected attributes */
class HTMLElement extends Element {}
const reflect = (C, spec) => {
  for (const [prop, kind, attr = lc(prop), def = ''] of spec) {
    Object.defineProperty(C.prototype, prop, kind === 'b'
      ? { get() { return this.hasAttribute(attr); }, set(v) { v ? this.setAttribute(attr, '') : this.removeAttribute(attr); }, configurable: true, enumerable: true }
      : kind === 'i'
        ? { get() { const v = parseInt(this.getAttribute(attr), 10); return Number.isNaN(v) ? def : v; }, set(v) { this.setAttribute(attr, String(Math.trunc(+v) || 0)); }, configurable: true, enumerable: true }
        : { get() { return this.getAttribute(attr) ?? def; }, set(v) { this.setAttribute(attr, v); }, configurable: true, enumerable: true });
  }
};
reflect(HTMLElement, [['title', 's'], ['lang', 's'], ['dir', 's'], ['hidden', 'b'], ['tabIndex', 'i', 'tabindex', -1], ['accessKey', 's', 'accesskey'], ['draggable', 'b'], ['spellcheck', 'b'], ['contentEditable', 's', 'contenteditable', 'inherit'], ['inputMode', 's', 'inputmode'], ['autofocus', 'b'], ['translate', 'b']]);
const TAGMAP = Object.create(null), CLASSES = { HTMLElement };
function defEl(name, tags, spec = [], extra) {
  const C = ({ [name]: class extends HTMLElement {} })[name];
  reflect(C, spec); if (extra) mix(C, extra);
  CLASSES[name] = C; for (const t of tags) TAGMAP[t] = C; return C;
}
const formOf = (el) => el.closest('form');
const inputSpec = [['type', 's', 'type', 'text'], ['name', 's'], ['disabled', 'b'], ['readOnly', 'b', 'readonly'], ['required', 'b'], ['placeholder', 's'], ['min', 's'], ['max', 's'], ['step', 's'], ['pattern', 's'], ['autocomplete', 's'], ['multiple', 'b'], ['accept', 's'], ['size', 'i', 'size', 20], ['maxLength', 'i', 'maxlength', -1], ['minLength', 'i', 'minlength', -1], ['defaultChecked', 'b', 'checked'], ['defaultValue', 's', 'value'], ['alt', 's'], ['src', 's'], ['formAction', 's', 'formaction'], ['list', 's']];
defEl('HTMLInputElement', ['input'], inputSpec, {
  get value() { return this._v !== undefined ? this._v : this.getAttribute('value') ?? (this.type === 'checkbox' || this.type === 'radio' ? 'on' : ''); }, set value(v) { hide(this, '_v', String(v)); },
  get checked() { return this._c !== undefined ? this._c : this.hasAttribute('checked'); }, set checked(v) { hide(this, '_c', !!v); },
  get valueAsNumber() { return this.value === '' ? NaN : +this.value; }, set valueAsNumber(v) { this.value = String(v); },
  get form() { return formOf(this); }, get labels() { return staticList([]); }, get files() { return null; },
  select() {}, setSelectionRange() {}, setCustomValidity() {}, checkValidity() { return true; }, reportValidity() { return true; }, get validity() { return { valid: true }; }, get willValidate() { return true; },
  stepUp() { this.value = String((+this.value || 0) + (+this.step || 1)); }, stepDown() { this.value = String((+this.value || 0) - (+this.step || 1)); },
  click() { if (this.disabled) return; if (this.type === 'checkbox') this.checked = !this.checked; else if (this.type === 'radio') this.checked = true; Element.prototype.click.call(this); },
});
defEl('HTMLTextAreaElement', ['textarea'], [['name', 's'], ['disabled', 'b'], ['readOnly', 'b', 'readonly'], ['required', 'b'], ['placeholder', 's'], ['rows', 'i', 'rows', 2], ['cols', 'i', 'cols', 20], ['maxLength', 'i', 'maxlength', -1], ['wrap', 's']], {
  get value() { return this._v !== undefined ? this._v : this.textContent; }, set value(v) { hide(this, '_v', String(v)); },
  get defaultValue() { return this.textContent; }, set defaultValue(v) { this.textContent = v; }, get type() { return 'textarea'; }, get form() { return formOf(this); },
  select() {}, setSelectionRange() {}, setCustomValidity() {}, checkValidity() { return true; }, reportValidity() { return true; },
});
defEl('HTMLButtonElement', ['button'], [['type', 's', 'type', 'submit'], ['name', 's'], ['value', 's'], ['disabled', 'b']], { get form() { return formOf(this); } });
defEl('HTMLSelectElement', ['select'], [['name', 's'], ['disabled', 'b'], ['required', 'b'], ['multiple', 'b'], ['size', 'i', 'size', 0]], {
  get options() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'option', 0).map(wrap)); },
  get selectedOptions() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'option', 0).map(wrap).filter((o) => o.selected)); },
  get selectedIndex() { const o = [...this.options]; const i = o.findIndex((x) => x.selected); return i < 0 && !this.multiple && o.length ? 0 : i; }, set selectedIndex(i) { [...this.options].forEach((o, k) => { o.selected = k === i; }); },
  get value() { const o = [...this.options]; const s = o[this.selectedIndex]; return s ? s.value : ''; }, set value(v) { [...this.options].forEach((o) => { o.selected = o.value === String(v); }); },
  get type() { return this.multiple ? 'select-multiple' : 'select-one'; }, get form() { return formOf(this); }, get length() { return this.options.length; },
  add(o, b) { this.insertBefore(o, b ?? null); }, remove(i) { if (i === undefined) return ChildMixin.remove.call(this); const o = this.options[i]; if (o) o.remove(); },
  item(i) { return this.options[i] ?? null; }, checkValidity() { return true; }, setCustomValidity() {},
});
defEl('HTMLOptionElement', ['option'], [['disabled', 'b'], ['label', 's'], ['defaultSelected', 'b', 'selected']], {
  get value() { return this.getAttribute('value') ?? this.text; }, set value(v) { this.setAttribute('value', v); },
  get text() { return this.textContent.replace(/\s+/g, ' ').trim(); }, set text(v) { this.textContent = v; },
  get selected() { if (this._sel !== undefined) return this._sel; return this.hasAttribute('selected'); }, set selected(v) { hide(this, '_sel', !!v); },
  get index() { const s = this.closest('select'); return s ? [...s.options].indexOf(this) : 0; }, get form() { return formOf(this); },
});
defEl('HTMLFormElement', ['form'], [['action', 's'], ['method', 's', 'method', 'get'], ['name', 's'], ['target', 's'], ['enctype', 's'], ['noValidate', 'b', 'novalidate']], {
  get elements() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'input,select,textarea,button,fieldset', 0).map(wrap)); }, get length() { return this.elements.length; },
  submit() {}, reset() { for (const e of this.elements) { delete e._v; delete e._c; delete e._sel; } this.dispatchEvent(new G.Event('reset', { bubbles: true, cancelable: true })); }, requestSubmit() { const ev = new G.Event('submit', { bubbles: true, cancelable: true }); this.dispatchEvent(ev); },
  checkValidity() { return true; }, reportValidity() { return true; },
});
defEl('HTMLAnchorElement', ['a'], [['href', 's'], ['target', 's'], ['rel', 's'], ['download', 's'], ['type', 's'], ['hreflang', 's'], ['ping', 's']], { get text() { return this.textContent; }, set text(v) { this.textContent = v; }, toString() { return this.href; } });
defEl('HTMLLabelElement', ['label'], [['htmlFor', 's', 'for']], { get control() { return this.htmlFor ? this.ownerDocument.getElementById(this.htmlFor) : this.querySelector('input,select,textarea,button'); }, get form() { return formOf(this); } });
defEl('HTMLScriptElement', ['script'], [['src', 's'], ['type', 's'], ['async', 'b'], ['defer', 'b'], ['crossOrigin', 's', 'crossorigin'], ['noModule', 'b', 'nomodule']], { get text() { return this.textContent; }, set text(v) { this.textContent = v; } });
defEl('HTMLStyleElement', ['style'], [['media', 's'], ['type', 's'], ['disabled', 'b']], { get sheet() { return null; } });
defEl('HTMLLinkElement', ['link'], [['href', 's'], ['rel', 's'], ['type', 's'], ['media', 's'], ['as', 's'], ['crossOrigin', 's', 'crossorigin'], ['disabled', 'b']], { get sheet() { return null; } });
defEl('HTMLMetaElement', ['meta'], [['name', 's'], ['content', 's'], ['httpEquiv', 's', 'http-equiv'], ['charset', 's']]);
defEl('HTMLBaseElement', ['base'], [['href', 's'], ['target', 's']]);
defEl('HTMLTitleElement', ['title'], [], { get text() { return this.textContent; }, set text(v) { this.textContent = v; } });
defEl('HTMLHeadElement', ['head']); defEl('HTMLBodyElement', ['body']); defEl('HTMLHtmlElement', ['html']);
defEl('HTMLDivElement', ['div']); defEl('HTMLSpanElement', ['span']); defEl('HTMLParagraphElement', ['p']); defEl('HTMLBRElement', ['br']); defEl('HTMLHRElement', ['hr']);
defEl('HTMLHeadingElement', ['h1', 'h2', 'h3', 'h4', 'h5', 'h6']); defEl('HTMLUListElement', ['ul']); defEl('HTMLOListElement', ['ol'], [['start', 'i', 'start', 1], ['reversed', 'b']]); defEl('HTMLLIElement', ['li'], [['value', 'i', 'value', 0]]);
defEl('HTMLPreElement', ['pre']); defEl('HTMLQuoteElement', ['blockquote', 'q'], [['cite', 's']]); defEl('HTMLDListElement', ['dl']); defEl('HTMLMenuElement', ['menu']);
defEl('HTMLTableElement', ['table'], [['border', 's']], { get rows() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'tr', 0).map(wrap)); }, get tBodies() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'tbody', 0).map(wrap)); } });
defEl('HTMLTableRowElement', ['tr'], [], { get cells() { return live(HTMLCollection.prototype, () => n.children(this._id, 1).map(wrap).filter((c) => /^t[dh]$/.test(lc(c.localName)))); } });
defEl('HTMLTableCellElement', ['td', 'th'], [['colSpan', 'i', 'colspan', 1], ['rowSpan', 'i', 'rowspan', 1], ['headers', 's']]);
defEl('HTMLTableSectionElement', ['thead', 'tbody', 'tfoot']); defEl('HTMLTableCaptionElement', ['caption']); defEl('HTMLTableColElement', ['col', 'colgroup'], [['span', 'i', 'span', 1]]);
defEl('HTMLFieldSetElement', ['fieldset'], [['disabled', 'b'], ['name', 's']]); defEl('HTMLLegendElement', ['legend']);
defEl('HTMLProgressElement', ['progress'], [['max', 's', 'max', '1'], ['value', 's', 'value', '0']]); defEl('HTMLMeterElement', ['meter']);
defEl('HTMLDetailsElement', ['details'], [['open', 'b']]); defEl('HTMLDialogElement', ['dialog'], [['open', 'b']], { show() { this.open = true; }, showModal() { this.open = true; }, close() { this.open = false; this.dispatchEvent(new G.Event('close')); } });
defEl('HTMLSlotElement', ['slot'], [['name', 's']]); defEl('HTMLDataElement', ['data'], [['value', 's']]); defEl('HTMLTimeElement', ['time'], [['dateTime', 's', 'datetime']]);
defEl('HTMLIFrameElement', ['iframe'], [['src', 's'], ['name', 's'], ['width', 's'], ['height', 's']], { get contentWindow() { return null; }, get contentDocument() { return null; } });
defEl('HTMLMediaElement', ['video', 'audio'], [['src', 's'], ['controls', 'b'], ['loop', 'b'], ['muted', 'b'], ['autoplay', 'b'], ['width', 's'], ['height', 's']], { play() { return Promise.resolve(); }, pause() {}, load() {}, get paused() { return true; }, get currentTime() { return 0; }, set currentTime(v) {}, get duration() { return NaN; }, canPlayType() { return ''; } });
defEl('HTMLSourceElement', ['source'], [['src', 's'], ['type', 's'], ['media', 's']]); defEl('HTMLEmbedElement', ['embed'], [['src', 's'], ['type', 's']]); defEl('HTMLObjectElement', ['object'], [['data', 's'], ['type', 's']]);
defEl('HTMLMapElement', ['map'], [['name', 's']]); defEl('HTMLAreaElement', ['area'], [['href', 's'], ['alt', 's']]);
defEl('HTMLImageElement', ['img'], [['src', 's'], ['alt', 's'], ['srcset', 's'], ['sizes', 's'], ['useMap', 's', 'usemap'], ['crossOrigin', 's', 'crossorigin'], ['loading', 's'], ['decoding', 's']]);
defEl('HTMLCanvasElement', ['canvas']);
defEl('HTMLTemplateElement', ['template'], [], {
  get content() { if (!this._content) { const f = new DocumentFragment(); for (const c of n.children(this._id, 0)) n.append(f._id, c, 0); hide(this, '_content', f); } return this._content; },
  _target() { return this.content; },
});
Object.defineProperty(CLASSES.HTMLTemplateElement.prototype, 'innerHTML', { get() { return n.ser(this.content._id, 0); }, set(h) { const c = this.content; clearChildren(c._id); n.parse(c._id, String(h)); touch(); }, configurable: true });
class HTMLUnknownElement extends HTMLElement {} CLASSES.HTMLUnknownElement = HTMLUnknownElement;
class SVGElement extends Element {
  get className() { return { baseVal: this.getAttribute('class') ?? '', animVal: this.getAttribute('class') ?? '' }; } set className(v) { this.setAttribute('class', v); }
  get ownerSVGElement() { for (let p = this.parentElement; p; p = p.parentElement) if (lc(p.localName) === 'svg') return p; return null; }
  get viewportElement() { return this.ownerSVGElement; }
}
class SVGSVGElement extends SVGElement { getBBox() { return { x: 0, y: 0, width: 0, height: 0 }; } createSVGPoint() { return { x: 0, y: 0 }; } }
class SVGGraphicsElement extends SVGElement { getBBox() { return { x: 0, y: 0, width: 0, height: 0 }; } }
const KNOWN = /^(a|abbr|acronym|address|article|aside|b|bdi|bdo|big|center|cite|code|dd|del|dfn|dt|em|figcaption|figure|footer|header|hgroup|i|ins|kbd|main|mark|nav|noscript|optgroup|output|picture|rp|rt|ruby|s|samp|section|small|strike|strong|sub|summary|sup|tt|u|var|font|search|marquee|nobr)$/;
const VALID_NAME = /^[A-Za-z][^\s\/>\u0000]*$|^[:_\u0080-\uFFFF][^\s\/>]*$/;

/* ------------------------------------------------------------ element wrapping & real canvas/image adoption */
const combined = new Map();
function combine(domProto, real) {
  const key = domProto; if (combined.has(key)) return combined.get(key);
  const c = Object.create(domProto);
  for (const k of Reflect.ownKeys(real.prototype)) { if (k === 'constructor' || k in domProto) continue; Object.defineProperty(c, k, Object.getOwnPropertyDescriptor(real.prototype, k)); }
  combined.set(key, c); return c;
}
function syncReal(el, key, v) {
  if (key === 'width' || key === 'height') { const x = parseInt(v, 10); if (x >= 0 && el._real === RealCanvas) el[key] = x; }
  else if (key === 'src' && el._real === RealImage) el.src = v;
}
function adoptReal(id, real, kind) {
  const dom = kind === 'canvas' ? CLASSES.HTMLCanvasElement.prototype : CLASSES.HTMLImageElement.prototype;
  Object.setPrototypeOf(real, combine(dom, kind === 'canvas' ? RealCanvas : RealImage));
  hide(real, '_real', kind === 'canvas' ? RealCanvas : RealImage); hide(real, '_ns', HTML_NS);
  init(real, id); return real;
}
const inSvg = (id) => { for (let p = n.parent(id); p; p = n.parent(p)) if (lc(n.name(p)) === 'svg') return true; return false; };
function wrapElement(id) {
  const name = n.name(id);
  let ns = HTML_NS, proto;
  if (lc(name) === 'svg' || inSvg(id)) ns = SVG_NS;
  if (ns === SVG_NS) proto = lc(name) === 'svg' ? SVGSVGElement.prototype : /^(g|path|rect|circle|ellipse|line|polyline|polygon|text|tspan|image|use)$/i.test(name) ? SVGGraphicsElement.prototype : SVGElement.prototype;
  else proto = (TAGMAP[lc(name)] || (KNOWN.test(lc(name)) ? HTMLElement : (name.includes('-') ? HTMLElement : HTMLUnknownElement))).prototype;
  if (ns === HTML_NS && lc(name) === 'canvas') {
    if (n.getAttr(id, 'data-oni-screen') !== null) { n.delAttr(id, 'data-oni-screen'); const c = adoptReal(id, G.canvas, 'canvas'); const dl = (ev) => { ev.currentTarget = c; invoke(c, ev, null); return !ev.defaultPrevented; }; hide(c, 'dispatchEvent', dl); return c; }
    const w = parseInt(n.getAttr(id, 'width'), 10), h = parseInt(n.getAttr(id, 'height'), 10);
    return adoptReal(id, new RealCanvas(w >= 0 ? w : 300, h >= 0 ? h : 150), 'canvas');
  }
  if (ns === HTML_NS && lc(name) === 'img') { const im = new RealImage(); const s = n.getAttr(id, 'src'); adoptReal(id, im, 'img'); if (s) try { im.src = s; } catch (e) {} return im; }
  const w = Object.create(proto); if (ns !== HTML_NS) hide(w, '_ns', ns);
  return init(w, id);
}
function wrap(id) {
  if (!id) return null;
  let w = wrappers.get(id); if (w) return w;
  switch (n.type(id)) {
    case 1: return wrapElement(id);
    case 3: w = Object.create(Text.prototype); break;
    case 4: w = Object.create(CDATASection.prototype); break;
    case 7: w = Object.create(ProcessingInstruction.prototype); break;
    case 8: w = Object.create(Comment.prototype); break;
    case 10: w = Object.create(DocumentType.prototype); break;
    case 11: w = Object.create(DocumentFragment.prototype); break;
    case 9: w = Object.create(Document.prototype); break;
    default: return null;
  }
  return init(w, id);
}
function cloneOf(node, deep) {
  const id = n.clone(node._id, deep);
  if (node.nodeType === 1 && node._ns && node._ns !== HTML_NS) { const c = wrap(id); hide(c, '_ns', node._ns); if (node._doc) hide(c, '_doc', node._doc); return c; }
  const c = wrap(id);
  if (node._doc) hide(c, '_doc', node._doc);
  if (node._content && c._content === undefined) hide(c, '_content', node._content.cloneNode(true));
  if (node._v !== undefined) hide(c, '_v', node._v); if (node._c !== undefined) hide(c, '_c', node._c);
  return c;
}

/* ------------------------------------------------------------ Document */
function normalizeDoc(doc) {
  const did = doc._id;
  let html = 0; for (let c = n.first(did); c; c = n.next(c)) if (n.type(c) === 1) { html = c; break; }
  if (!html || lc(n.name(html)) !== 'html') {
    const h = n.create(1, 'html', null), loose = [];
    for (let c = n.first(did); c; c = n.next(c)) if (n.type(c) !== 10 && !(c === html && false)) loose.push(c);
    const head = n.create(1, 'head', null), body = n.create(1, 'body', null);
    n.append(h, head, 0); n.append(h, body, 0);
    let inHead = true;
    for (const c of loose) {
      const nm = n.type(c) === 1 ? lc(n.name(c)) : '';
      if (inHead && (/^(title|meta|link|base|style|script|noscript)$/.test(nm) || (n.type(c) === 3 && !n.getData(c).trim()) || n.type(c) === 8)) n.append(head, c, 0);
      else { inHead = false; n.append(body, c, 0); }
    }
    n.append(did, h, 0); html = h;
  }
  let head = 0, body = 0;
  for (let c = n.first(html); c; c = n.next(c)) if (n.type(c) === 1) { const nm = lc(n.name(c)); if (nm === 'head' && !head) head = c; else if ((nm === 'body' || nm === 'frameset') && !body) body = c; }
  if (!head) { head = n.create(1, 'head', null); n.append(html, head, 0, n.first(html)); const f = n.first(html); n.append(html, head, f === head ? 0 : f); }
  if (!body) { body = n.create(1, 'body', null); n.append(html, body, 0); }
  for (const c of n.children(html, 0)) if (c !== head && c !== body) { if (n.type(c) === 1 || (n.type(c) === 3 && n.getData(c).trim())) n.append(body, c, 0); else n.remove(c); }
  touch();
}
class Document extends Node {
  constructor() { super(INTERNAL); init(this, n.create(9, '', null)); hide(this, '_doc', null); }
  get nodeName() { return '#document'; }
  get URL() { return this._url || (G.location && G.location.href) || 'about:blank'; } get documentURI() { return this.URL; } get baseURI() { return this.URL; }
  get compatMode() { const d = this.doctype; return d ? 'CSS1Compat' : 'BackCompat'; } get characterSet() { return 'UTF-8'; } get charset() { return 'UTF-8'; } get inputEncoding() { return 'UTF-8'; }
  get contentType() { return this._ct || 'text/html'; } get implementation() { return impl; }
  get doctype() { for (let c = n.first(this._id); c; c = n.next(c)) if (n.type(c) === 10) return wrap(c); return null; }
  get documentElement() { for (let c = n.first(this._id); c; c = n.next(c)) if (n.type(c) === 1) return wrap(c); return null; }
  get head() { const h = this.documentElement; if (!h) return null; for (let c = n.first(h._id); c; c = n.next(c)) if (n.type(c) === 1 && lc(n.name(c)) === 'head') return wrap(c); return null; }
  get body() { const h = this.documentElement; if (!h) return null; for (let c = n.first(h._id); c; c = n.next(c)) if (n.type(c) === 1 && /^(body|frameset)$/.test(lc(n.name(c)))) return wrap(c); return null; }
  set body(b) { const old = this.body, h = this.documentElement; if (!h) throw DOMEx('No document element exists.', 'HierarchyRequestError'); if (old) h.replaceChild(b, old); else h.appendChild(b); }
  get title() { const t = this.querySelector('title'); return t ? t.textContent.replace(/[ \t\n\f\r]+/g, ' ').trim() : ''; }
  set title(v) {
    v = String(v); let t = this.querySelector('title');
    if (!t) { const h = this.head; if (!h) return; t = this.createElement('title'); h.appendChild(t); }
    t.textContent = v; if (this === defaultDoc && legacy) { try { legacy.title = v; } catch (e) {} }
  }
  get readyState() { return 'complete'; } get hidden() { return false; } get visibilityState() { return 'visible'; } get defaultView() { return this._defaultView ? G : null; }
  get activeElement() { return this._active || this.body; } get currentScript() { return null; } get referrer() { return ''; } get domain() { return ''; } get lastModified() { return ''; }
  get cookie() { return this._cookie || ''; } set cookie(v) { hide(this, '_cookie', String(v)); } get designMode() { return 'off'; } set designMode(v) {} get dir() { return ''; }
  get scrollingElement() { return this.documentElement; } get fullscreenElement() { return null; } get pointerLockElement() { return null; }
  get fonts() { return legacy ? legacy.fonts : undefined; }
  get all() { return live(HTMLCollection.prototype, () => n.qsa(this._id, '*', 0).map(wrap)); }
  get forms() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'form', 0).map(wrap)); }
  get images() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'img', 0).map(wrap)); }
  get links() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'a[href],area[href]', 0).map(wrap)); }
  get anchors() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'a[name]', 0).map(wrap)); }
  get scripts() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'script', 0).map(wrap)); }
  get embeds() { return live(HTMLCollection.prototype, () => n.qsa(this._id, 'embed', 0).map(wrap)); }
  get styleSheets() { return []; } get adoptedStyleSheets() { return []; }
  createElement(tag, opts) {
    tag = String(tag);
    if (!VALID_NAME.test(tag)) throw DOMEx(`The tag name provided ('${tag}') is not a valid name.`, 'InvalidCharacterError');
    const nm = this.contentType === 'text/html' ? lc(tag) : tag;
    const id = n.create(1, nm, null), w = wrap(id);
    if (this !== defaultDoc) hide(w, '_doc', this);
    if (opts && opts.is) w.setAttribute('is', opts.is);
    return w;
  }
  createElementNS(ns, qname) {
    ns = ns || null; qname = String(qname);
    if (ns === HTML_NS) return this.createElement(qname);
    const id = n.create(1, qname, null), w = ns === SVG_NS ? wrap(id) : (() => { const x = Object.create((ns ? Element : Element).prototype); init(x, id); return x; })();
    if (ns) hide(w, '_ns', ns); if (this !== defaultDoc) hide(w, '_doc', this);
    return w;
  }
  createTextNode(d) { const t = new Text(String(d)); if (this !== defaultDoc) hide(t, '_doc', this); return t; }
  createComment(d) { const t = new Comment(String(d)); if (this !== defaultDoc) hide(t, '_doc', this); return t; }
  createCDATASection(d) { const w = Object.create(CDATASection.prototype); init(w, n.create(4, '', String(d))); return w; }
  createProcessingInstruction(t, d) { const w = Object.create(ProcessingInstruction.prototype); init(w, n.create(7, String(t), String(d))); return w; }
  createDocumentFragment() { const f = new DocumentFragment(); if (this !== defaultDoc) hide(f, '_doc', this); return f; }
  createAttribute(name) { return new Attr(null, lc(name)); }
  createEvent(t) { const k = lc(t); const C = k.startsWith('mouse') ? G.MouseEvent : k.startsWith('key') ? G.KeyboardEvent : k.startsWith('custom') ? G.CustomEvent : k.startsWith('ui') ? G.UIEvent : EventC; return new C(''); }
  createRange() { return new Range(this); }
  createTreeWalker(root, show = 0xFFFFFFFF, filter = null) { return new TreeWalker(root, show, filter); }
  createNodeIterator(root, show = 0xFFFFFFFF, filter = null) { return new NodeIterator(root, show, filter); }
  importNode(node, deep = false) { need(node); if (node.nodeType === 9) throw DOMEx('The node provided is a document.', 'NotSupportedError'); const c = cloneOf(node, !!deep); hide(c, '_doc', this === defaultDoc ? undefined : this); if (this === defaultDoc) delete c._doc; return c; }
  adoptNode(node) { need(node); if (node.nodeType === 9) throw DOMEx('The node provided is a document.', 'NotSupportedError'); ChildMixin.remove.call(node); if (this !== defaultDoc) hide(node, '_doc', this); else delete node._doc; return node; }
  getElementsByName(nm) { nm = String(nm); return live(NodeList.prototype, () => n.qsa(this._id, '*', 0).map(wrap).filter((e) => e.getAttribute('name') === nm)); }
  getElementsByTagName(t) { return Element.prototype.getElementsByTagName.call(this, t); }
  getElementsByTagNameNS(ns, t) { return this.getElementsByTagName(t); }
  getElementsByClassName(c) { return Element.prototype.getElementsByClassName.call(this, c); }
  elementFromPoint() { return null; } elementsFromPoint() { return []; } caretPositionFromPoint() { return null; }
  hasFocus() { return true; } exitFullscreen() { return Promise.resolve(); } exitPointerLock() {} getSelection() { return null; }
  open() { clearChildren(this._id); touch(); return this; } close() {}
  write(...a) { const b = this.body || this.documentElement; if (!b) return; n.parse(b._id, a.join('')); touch(); } writeln(...a) { this.write(a.join('') + '\n'); }
  querySelector(s) { return ParentMixin.querySelector.call(this, s); }
}
mix(Document, ParentMixin);
Object.defineProperty(Document.prototype, 'getElementById', { value: ParentMixin.getElementById, writable: true, configurable: true });

function buildDoc(withBody = true) {
  const d = new Document();
  n.append(d._id, n.create(10, 'html', ''), 0);
  const h = n.create(1, 'html', null), hd = n.create(1, 'head', null), bd = n.create(1, 'body', null);
  n.append(h, hd, 0); n.append(h, bd, 0); n.append(d._id, h, 0);
  return d;
}
const impl = {
  hasFeature() { return true; },
  createHTMLDocument(title) { const d = buildDoc(); hide(d, '_doc', null); if (title !== undefined) d.title = title; return d; },
  createDocument(ns, q) { const d = new Document(); hide(d, '_ct', ns === SVG_NS ? 'image/svg+xml' : 'application/xml'); if (q) d.appendChild(d.createElementNS(ns, q)); return d; },
  createDocumentType(name) { const w = Object.create(DocumentType.prototype); init(w, n.create(10, String(name), '')); return w; },
};

/* the one document that backs the global `document` */
const defaultDoc = buildDoc();
hide(defaultDoc, '_defaultView', true);
{
  const body = defaultDoc.body, el = n.create(1, 'canvas', null);
  n.setAttr(el, 'data-oni-screen', ''); n.append(body._id, el, 0);
}

/* ------------------------------------------------------------ DOMParser / XMLSerializer / TreeWalker / Range */
class DOMParser {
  parseFromString(str, type) {
    type = lc(type); str = String(str);
    if (!/^(text\/html|text\/xml|application\/xml|application\/xhtml\+xml|image\/svg\+xml)$/.test(type)) throw new TypeError(`The provided value '${type}' is not a valid enum value of type DOMParserSupportedType.`);
    const d = new Document(); hide(d, '_ct', type);
    n.parse(d._id, str);
    if (type === 'text/html') normalizeDoc(d);
    return d;
  }
}
class XMLSerializer { serializeToString(node) { need(node); return node.nodeType === 9 ? (node.doctype ? n.ser(node.doctype._id, 1) : '') + n.ser(node._id, 0) : n.ser(node._id, 1); } }
const NodeFilter = { FILTER_ACCEPT: 1, FILTER_REJECT: 2, FILTER_SKIP: 3, SHOW_ALL: 0xFFFFFFFF, SHOW_ELEMENT: 1, SHOW_ATTRIBUTE: 2, SHOW_TEXT: 4, SHOW_CDATA_SECTION: 8, SHOW_PROCESSING_INSTRUCTION: 64, SHOW_COMMENT: 128, SHOW_DOCUMENT: 256, SHOW_DOCUMENT_TYPE: 512, SHOW_DOCUMENT_FRAGMENT: 1024 };
const accept = (w, nd) => {
  if (!((w.whatToShow >>> (nd.nodeType - 1)) & 1)) return 3;
  const f = w.filter; if (!f) return 1;
  return typeof f === 'function' ? f(nd) : f.acceptNode(nd);
};
class TreeWalker {
  constructor(root, show, filter) { this.root = root; this.whatToShow = show >>> 0; this.filter = filter; this.currentNode = root; }
  _next(nd, skipKids) { // document-order successor within root
    for (;;) {
      if (!skipKids && nd.firstChild) nd = nd.firstChild;
      else { while (nd !== this.root && !nd.nextSibling) { nd = nd.parentNode; if (!nd) return null; } if (nd === this.root) return null; nd = nd.nextSibling; }
      return nd;
    }
  }
  nextNode() { let nd = this.currentNode, skip = false; for (;;) { nd = this._next(nd, skip); if (!nd) return null; const r = accept(this, nd); if (r === 1) return (this.currentNode = nd); skip = r === 2; } }
  previousNode() {
    let nd = this.currentNode;
    while (nd !== this.root) {
      let s = nd.previousSibling;
      while (s) { nd = s; let r = accept(this, nd); while (r !== 2 && nd.lastChild) { nd = nd.lastChild; r = accept(this, nd); } if (r === 1) return (this.currentNode = nd); s = nd.previousSibling; }
      if (nd === this.root || !nd.parentNode) return null; nd = nd.parentNode; if (accept(this, nd) === 1) return (this.currentNode = nd);
    }
    return null;
  }
  parentNode() { let nd = this.currentNode; while (nd && nd !== this.root) { nd = nd.parentNode; if (nd && accept(this, nd) === 1) return (this.currentNode = nd); } return null; }
  firstChild() { let nd = this.currentNode.firstChild; while (nd) { const r = accept(this, nd); if (r === 1) return (this.currentNode = nd); nd = r === 3 && nd.firstChild ? nd.firstChild : nd.nextSibling; } return null; }
  lastChild() { let nd = this.currentNode.lastChild; while (nd) { const r = accept(this, nd); if (r === 1) return (this.currentNode = nd); nd = r === 3 && nd.lastChild ? nd.lastChild : nd.previousSibling; } return null; }
  nextSibling() { let nd = this.currentNode.nextSibling; while (nd) { if (accept(this, nd) === 1) return (this.currentNode = nd); nd = nd.nextSibling; } return null; }
  previousSibling() { let nd = this.currentNode.previousSibling; while (nd) { if (accept(this, nd) === 1) return (this.currentNode = nd); nd = nd.previousSibling; } return null; }
}
class NodeIterator {
  constructor(root, show, filter) { this.root = root; this.whatToShow = show >>> 0; this.filter = filter; this._cur = root; this._before = true; this.referenceNode = root; this.pointerBeforeReferenceNode = true; }
  nextNode() { const tw = new TreeWalker(this.root, this.whatToShow, this.filter); let nd = this._before ? this._cur : tw._next(this._cur, false);
    for (;;) { if (!nd) return null; if (accept(this, nd) === 1) { this._cur = nd; this._before = false; this.referenceNode = nd; return nd; } nd = tw._next(nd, false); } }
  previousNode() { const tw = new TreeWalker(this.root, this.whatToShow, this.filter); tw.currentNode = this._cur; if (this._before) return null; const r = tw.previousNode(); if (r) { this._cur = r; this.referenceNode = r; return r; } this._before = true; return null; }
  detach() {}
}
class Range {
  constructor(d = defaultDoc) { this.startContainer = this.endContainer = this.commonAncestorContainer = d; this.startOffset = this.endOffset = 0; this.collapsed = true; }
  setStart(nd, o) { this.startContainer = nd; this.startOffset = o; this._u(); } setEnd(nd, o) { this.endContainer = nd; this.endOffset = o; this._u(); }
  _u() { this.collapsed = this.startContainer === this.endContainer && this.startOffset === this.endOffset; this.commonAncestorContainer = this.startContainer; }
  selectNode(nd) { const p = nd.parentNode; const i = [...p.childNodes].indexOf(nd); this.setStart(p, i); this.setEnd(p, i + 1); } selectNodeContents(nd) { this.setStart(nd, 0); this.setEnd(nd, nd.nodeType === 1 ? nd.childNodes.length : nd.length); }
  collapse(toStart) { if (toStart) { this.endContainer = this.startContainer; this.endOffset = this.startOffset; } else { this.startContainer = this.endContainer; this.startOffset = this.endOffset; } this._u(); }
  createContextualFragment(h) { const f = new DocumentFragment(); n.parse(f._id, String(h)); return f; }
  cloneRange() { const r = new Range(); Object.assign(r, this); return r; } detach() {} toString() { return ''; } getBoundingClientRect() { return { x: 0, y: 0, left: 0, top: 0, right: 0, bottom: 0, width: 0, height: 0 }; } getClientRects() { return []; }
  deleteContents() {} insertNode(nd) { if (this.startContainer.nodeType === 1) this.startContainer.insertBefore(nd, this.startContainer.childNodes[this.startOffset] ?? null); }
}

/* ------------------------------------------------------------ install & exports */
for (const [cls, real] of [[CLASSES.HTMLCanvasElement, RealCanvas], [CLASSES.HTMLImageElement, RealImage]]) {
  if (!real) continue;
  const orig = Object.getOwnPropertyDescriptor(real, Symbol.hasInstance);
  Object.defineProperty(real, Symbol.hasInstance, { value(o) { return !!o && typeof o === 'object' && (cls.prototype.isPrototypeOf(o) || Function.prototype[Symbol.hasInstance].call(real, o)); }, configurable: true });
}

const api = { Node, Element, HTMLElement, SVGElement, SVGSVGElement, SVGGraphicsElement, CharacterData, Text, CDATASection, Comment, ProcessingInstruction, DocumentType, Document, DocumentFragment, ShadowRoot, Attr,
  NodeList, HTMLCollection, DOMTokenList, CSSStyleDeclaration, DOMParser, XMLSerializer, NodeFilter, TreeWalker, NodeIterator, Range, HTMLUnknownElement };
for (const k of Object.keys(CLASSES)) api[k] = CLASSES[k];
const NOT_GLOBAL = new Set(['HTMLCanvasElement', 'HTMLImageElement']);
const dom = Object.assign(exports, api, {
  document: defaultDoc, window: G, version: '1.0.0',
  createDocument: () => buildDoc(),
  install(target = G) {
    const def = (k, v) => Object.defineProperty(target, k, { value: v, writable: true, configurable: true, enumerable: false });
    for (const k of Object.keys(api)) if (!NOT_GLOBAL.has(k)) def(k, api[k]);
    def('document', defaultDoc);
    if (legacy && legacy !== defaultDoc) { hide(legacy, 'dispatchEvent', (ev) => { ev.currentTarget = defaultDoc; invoke(defaultDoc, ev, null); return !ev.defaultPrevented; }); }
    def('CSS', Object.assign(G.CSS || {}, { escape: cssEscape, supports: () => false }));
    return dom;
  },
});
hide(dom, 'default', dom);
})
