# DOM plugin (`plugins/oni_dom.c` + `plugins/oni_dom.js`)

A real DOM for OniJS: native node tree, HTML parser, serializer and CSS selector engine in C, exposed through
the standard JS objects (`document`, `Node`, `Element`, `Text`, `DocumentFragment`, `DOMParser`, events, `classList`,
`style`, `dataset`, `TreeWalker`, ...).

Build: `build_dom.bat` (MinGW-w64 gcc) -> `build\oni_dom.dll`. `build_dom.bat test` also runs `examples/dom_demo.js`.

```js
import dom from './build/oni_dom.dll';
dom.install();            // sets globalThis.document, Node, Element, HTMLElement, Text, DOMParser, NodeFilter, ...
// or without touching globals:  const { document, DOMParser } = dom;
```

* The window's `canvas` is the first child of `document.body` (`document.querySelector('canvas') === canvas`).
  `document.createElement('canvas')` / `'img'` return real canvases / images, so `drawImage` and `getContext` work on them.
* Events bubble and capture through element -> ancestors -> `document` -> `window`. Input events from the window reach
  `document` / `window` listeners as before.
* Selectors: tag, `#id`, `.class`, `[attr op value i]`, `> + ~` combinators, `:not :is :where :has :nth-child(an+b)
  :nth-last-child :first/last/only-child :first/last/only-of-type :nth-of-type :empty :root :checked :disabled :enabled ...`.
* Not implemented: layout (geometry getters return 0), CSS cascade / `getComputedStyle`, custom elements, `MutationObserver`,
  full HTML5 tree-construction error recovery (a forgiving stack parser is used), Range beyond a minimal stub.
* Wrapper objects are kept for the process lifetime; subtrees that were never exposed to JS are freed on `innerHTML` /
  `textContent` replacement.

The plugin needs `OniPluginAPI.eval_fn` (plugin ABI version 2, added to `include/oni_plugin.h`).
