# Canvas 2D

```js
import { canvas, OffscreenCanvas, Path2D, ImageData, Image, DOMMatrix, FontFace, loadImage, createImageBitmap } from 'canvas';
const ctx = canvas.getContext('2d');     // `canvas` is also a global
```

Native engine in `src/canvas/` (path → flatten → stroke → raster → blit): exact-area analytic antialiasing, premultiplied RGBA8,
no GPU. Scripts written for HTML canvas run unchanged.

## Objects
| Object | Notes |
|---|---|
| `canvas` | Screen canvas. Set `canvas.width/height` (or `--size`, `oni.setSize`). Events (`mousemove`, `keydown`, ...) fire on it. Extra: `toBuffer(mime?, quality?)` → `ArrayBuffer`, `save(path)` (PNG/JPEG by extension), `toDataURL`, `toBlob(cb, type, q)`, `getContext('2d')`. |
| `OffscreenCanvas(w, h)` | `getContext('2d')`, `convertToBlob({type})`, `transferToImageBitmap`, same extras. |
| `CanvasRenderingContext2D` | The 2D context (see below). `document.createElement('canvas')` also works. |
| `Path2D` | Constructor accepts another `Path2D` or an SVG path string; `addPath`, `moveTo`, `lineTo`, `bezierCurveTo`, `quadraticCurveTo`, `arc`, `arcTo`, `ellipse`, `rect`, `roundRect`, `closePath`. |
| `ImageData(w, h)` / `ImageData(data, w, h)` | `data` is `Uint8ClampedArray` RGBA. |
| `Image` / `HTMLImageElement` | `src` = path, URL, or `data:` URL; `onload`/`onerror`; `width`, `height`, `complete`. Decodes PNG, JPEG, BMP, GIF (first frame), TGA via stb_image. |
| `loadImage(src)` | Promise of a loaded `Image`. |
| `ImageBitmap`, `createImageBitmap(src, [sx,sy,sw,sh])` | |
| `DOMMatrix` | `a..f`, `multiply`, `inverse`, `translate`, `scale`, `rotate`, `transformPoint`, ... Returned by `ctx.getTransform()`. |
| `FontFace(family, source, descriptors)` | `await face.load(); document.fonts.add(face)` or use `OniJS.loadFont`. Fonts are TrueType (TTF); default is embedded Liberation Sans (Regular/Bold). |

## Context API

**State**: `save() restore() reset() isContextLost() getContextAttributes()`
**Transform**: `translate scale rotate transform setTransform(a..f | DOMMatrix) resetTransform getTransform`
**Rects**: `fillRect strokeRect clearRect`
**Paths**: `beginPath closePath moveTo lineTo bezierCurveTo quadraticCurveTo arc arcTo ellipse rect roundRect`,
`fill([path], rule)`, `stroke([path])`, `clip([path], rule)` (`'nonzero'|'evenodd'`), `isPointInPath`, `isPointInStroke`.
The current path stays anchored in device space across CTM changes, as the spec requires.
**Stroke style**: `lineWidth lineCap lineJoin miterLimit setLineDash getLineDash lineDashOffset`
**Paint**: `fillStyle`/`strokeStyle` = CSS color string (hex, `rgb()/rgba()/hsl()/hsla()`, names), `CanvasGradient`, or `CanvasPattern`;
`createLinearGradient`, `createRadialGradient` (two-circle), `createConicGradient`, `createPattern(img, 'repeat|repeat-x|repeat-y|no-repeat')` with `setTransform`.
**Compositing**: `globalAlpha`, `globalCompositeOperation` (all 26 modes: Porter-Duff + blend modes).
**Shadows**: `shadowBlur shadowColor shadowOffsetX shadowOffsetY`
**Images**: `drawImage` (3, 5, 9 args; source = Image, canvas, OffscreenCanvas, ImageBitmap, ImageData-backed), `imageSmoothingEnabled`,
`imageSmoothingQuality` (`'low'` bilinear, `'high'` 4×4 bicubic), `createImageData`, `getImageData`, `putImageData` (with dirty rect).
**Text**: `fillText strokeText measureText(→ TextMetrics) font textAlign textBaseline direction letterSpacing wordSpacing fontKerning fontStretch fontVariantCaps textRendering`;
`maxWidth` argument; kerning from the `kern` table. Complex scripts (Arabic, Bengali, Devanagari, ligatures, bidi) are **not** shaped.
**Filters**: `ctx.filter = 'blur(4px) grayscale(50%)'` — `blur brightness contrast grayscale sepia invert opacity saturate hue-rotate drop-shadow(...)`.

Not implemented: `drawFocusIfNeeded`/`scrollPathIntoView` (stubs), WebGL (use the [OpenGL plugin](opengl.md)), DOM tree.

## Animation & input
`requestAnimationFrame(cb)` (cb receives a `DOMHighResTimeStamp`; paced to `--fps`), `cancelAnimationFrame`.
Input events on `canvas`/`window`: `mousedown mouseup mousemove click dblclick contextmenu wheel keydown keyup pointerdown pointerup pointermove resize`
(browser-style `clientX/Y`, `offsetX/Y`, `button(s)`, `key`, `code`, modifier flags).
Presenting uploads only the dirty rectangle, and only when something was drawn.

## Example
```js
const ctx = canvas.getContext('2d');
function frame(t) {
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  ctx.fillStyle = `hsl(${t / 20 % 360} 80% 55%)`;
  ctx.beginPath(); ctx.arc(200 + Math.sin(t / 500) * 100, 150, 40, 0, Math.PI * 2); ctx.fill();
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
```
