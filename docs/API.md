# OniJS Complete API Reference

OniJS exposes **Canvas 2D**, **SDL3 (`sdl.*` + `OniJS.*`)**, **Windows Native GUI (`win32.*`)**, and **Full Networking (`fetch`, `http`, `https`, `ws`, `net`, `dgram`, `dns`, `socket`)** globally and via ES module imports.

---

## 1. Runtime & Window Controls (`OniJS.*`)

- `OniJS.version`, `OniJS.platform`, `OniJS.arch`, `OniJS.backend`, `OniJS.headless`, `OniJS.canvas`
- `OniJS.readFile(path)` → `Uint8Array`, `OniJS.readTextFile(path)` → `string`
- `OniJS.writeFile(path, data)`, `OniJS.exists(path)`
- `OniJS.loadFont(family, source, { weight, style })`
- `OniJS.eval(code, filename?)`, `OniJS.quit(code = 0)`
- **Window Controls:**
  - `setTitle(title)`, `setSize(w, h)`, `setMinSize(w, h)`, `setMaxSize(w, h)`
  - `setPosition(x, y)`, `getPosition()` → `{ x, y }`
  - `setFullscreen(bool)`, `isFullscreen()`, `setBordered(bool)`, `setResizable(bool)`, `setAlwaysOnTop(bool)`
  - `setOpacity(0..1)`, `minimize()`, `maximize()`, `restore()`, `show()`, `hide()`, `focus()`
  - `setVsync(interval)`, `getDisplayScale()`
  - `setCursorVisible(bool)`, `setCursor(name)`, `setRelativeMouse(bool)`
  - `getClipboard()`, `setClipboard(text)`

---

## 2. Canvas 2D Extensions

Standard HTML5 `<canvas>` / `CanvasRenderingContext2D` / `OffscreenCanvas` / `Path2D` / `DOMMatrix` / `ImageData` / `ImageBitmap`, plus:
- **`ctx.filter`:** CSS filter chains (`none`, `blur(px)`, `brightness()`, `contrast()`, `grayscale()`, `sepia()`, `invert()`, `opacity()`, `saturate()`, `hue-rotate()`, `drop-shadow(...)`), preserved by `save()` / `restore()` / `reset()`.
- **`ctx.wordSpacing`**, **`ctx.letterSpacing`**, **`ctx.fontVariantCaps`** (`normal`, `small-caps`), **`ctx.fontStretch`**, **`ctx.textRendering`**.
- **`ctx.imageSmoothingQuality`:** `'low'` (bilinear) or `'high'` (4×4 Catmull-Rom bicubic).
- **`canvas.toBuffer(mime)`**, **`canvas.save(path)`**.

---

## 3. SDL3 Library (`sdl.*`)

Direct bindings to vendored SDL3 (`third_party/sdl3`):
- **Core / Time / Hints:** `init(flags)`, `initSubSystem(flags)`, `quitSubSystem(flags)`, `wasInit(flags)`, `quit()`, `getError()`, `clearError()`, `getVersion()`, `getRevision()`, `getPlatform()`, `setHint(k, v)`, `getHint(k)`, `getTicks()`, `getTicksNS()`, `getPerformanceCounter()`, `getPerformanceFrequency()`, `delay(ms)`, `delayNS(ns)`
- **Displays & Windows:** `getDisplays()`, `getPrimaryDisplay()`, `getDisplayBounds(id)`, `getDisplayUsableBounds(id)`, `getCurrentDisplayMode(id)`, `getDisplayContentScale(id)`, `createWindow(title, w, h, flags)`, `createWindowAndRenderer(title, w, h, flags)`, `destroyWindow(win)`, `getDefaultWindow()`, `getDefaultRenderer()`, `getWindowID`, `getWindowTitle`/`setWindowTitle`, `getWindowSize`/`setWindowSize`, `getWindowSizeInPixels`, `getWindowPosition`/`setWindowPosition`, `setWindowMinimumSize`/`setWindowMaximumSize`, `setWindowFullscreen`, `setWindowResizable`, `setWindowBordered`, `setWindowAlwaysOnTop`, `setWindowOpacity`/`getWindowOpacity`, `getWindowFlags`, `getWindowDisplayScale`, `minimizeWindow`, `maximizeWindow`, `restoreWindow`, `showWindow`, `hideWindow`, `raiseWindow`, `setWindowIcon`
- **Renderer / Textures / Surfaces:** `createRenderer`, `destroyRenderer`, `getRendererName`, `setRenderDrawColor`, `setRenderDrawColorFloat`, `getRenderDrawColor`, `setRenderDrawBlendMode`, `setRenderVSync`, `setRenderViewport`, `setRenderClipRect`, `setRenderLogicalPresentation`, `renderClear`, `renderPresent`, `renderPoint`, `renderLine`, `renderRect`, `renderFillRect`, `renderDebugText`, `createTexture`, `createTextureFromSurface`, `destroyTexture`, `updateTexture`, `setTextureColorMod`, `setTextureAlphaMod`, `setTextureBlendMode`, `setTextureScaleMode`, `renderTexture`, `renderTextureRotated`, `createSurface`, `destroySurface`, `loadBMP`, `saveBMP`, `blitSurface`
- **Events / Input / Clipboard / Gamepad / Audio:** `pollEvent()`, `waitEvent()`, `waitEventTimeout(ms)`, `hasEvent(type)`, `flushEvents(a, b)`, `getKeyboardState()`, `getModState()`, `getKeyName`, `getScancodeName`, `getKeyFromName`, `getMouseState()`, `getGlobalMouseState()`, `warpMouseInWindow`, `setWindowRelativeMouseMode`, `showCursor`, `hideCursor`, `cursorVisible`, `createSystemCursor`, `setCursor`, `destroyCursor`, `startTextInput`, `stopTextInput`, `getClipboardText`, `setClipboardText`, `hasClipboardText`, `getGamepads()`, `openGamepad`, `closeGamepad`, `getGamepadName`, `getGamepadButton`, `getGamepadAxis`, `rumbleGamepad`, `openAudioDeviceStream`, `putAudioStreamData`, `getAudioStreamQueued`, `clearAudioStream`, `pauseAudioStreamDevice`, `resumeAudioStreamDevice`, `destroyAudioStream`, `showSimpleMessageBox`, `getBasePath()`, `getPrefPath(org, app)`, `getPowerInfo()`

---

## 4. Windows Native GUI (`win32.*`, Windows only)

- **System & Monitors:** `init()`, `pump()`, `run()`, `quit(code)`, `getDpi(win?)`, `getScreenSize()`, `getWorkArea()`, `getMonitors()`, `isDarkTheme()`, `getCursorPos()`, `setCursorPos(x, y)`, `isKeyDown(vk)`, `getKeyState(vk)`, `getForegroundWindow()`, `setForegroundWindow(win)`, `openUrl(url)`, `showInExplorer(path)`, `getKnownFolder(name)`, `shellExecute(...)`, `messageBeep(type)`, `playSound(...)`, `getClipboardText()`, `setClipboardText(s)`, `regRead(root, subkey, name)`, `regWrite(root, subkey, name, val)`, `regDelete(root, subkey, name?)`
- **Windows (`createWindow(opts)`):**
  - Options: `title`, `width`, `height`, `x`, `y`, `resizable`, `borderless`, `topmost`, `toolWindow`, `darkMode`, `backdrop` (`'mica'|'acrylic'|'tabbed'`), `show`, `maximized`, `minimized`, `center`, `fullscreen`, `minWidth`, `minHeight`, `maxWidth`, `maxHeight`
  - Positioning & State: `show`, `hide`, `close`, `destroy`, `focus`, `enable`, `setPosition`, `getPosition`, `setSize`, `getSize`, `setBounds`, `getBounds`, `getClientSize`, `center(target?)`, `snapTo(edge)`, `moveToMonitor(idx)`, `setMinSize`, `setMaxSize`, `setFullscreen`, `isFullscreen`, `setBorderless`, `isBorderless`, `setResizable`, `isResizable`, `minimize`, `maximize`, `restore`, `bringToFront`, `sendToBack`, `isVisible`, `isEnabled`, `isFocused`, `isMaximized`, `isMinimized`, `getHandle`, `getPlacement`, `setPlacement`
  - Styling & Events: `setText`, `getText`, `setFont`, `setTopmost`, `setOpacity`, `setDarkMode`, `setBackdrop`, `setCornerPreference`, `setCaptionColor`, `setBorderColor`, `setColors(fg, bg)`, `setIcon`, `setCursor`, `setTooltip`, `flash`, `setTimer`, `killTimer`, `enableDropFiles`, `registerHotKey`, `unregisterHotKey`, `captureMouse`, `screenToClient`, `clientToScreen`, `on(ev, fn)`, `off(ev, fn?)`
- **Controls:** `createButton`, `createCheckBox`, `createRadioButton`, `createGroupBox`, `createLabel`, `createLink`, `createEdit`, `createComboBox`, `createListBox`, `createListView`, `createTreeView`, `createTabControl`, `createProgressBar`, `createSlider`, `createUpDown`, `createDateTimePicker`, `createStatusBar`, `createPanel`, `createCanvas`, `createToolBar`, `createRichEdit`, `createMonthCalendar`, `createScrollBar`, `createSplitter`, `createPictureBox`, `createIpAddress`, `createHotKey`, `createRebar`, `createHeader`
- **Menus, Tray & Dialogs:** `createMenu`, `createPopupMenu`, `setMenu`, `createTrayIcon`, `messageBox`, `taskDialog`, `openFileDialog` (custom `filter` & `multiSelect`), `saveFileDialog`, `browseFolderDialog`, `chooseColorDialog`, `chooseFontDialog`

---

## 5. Networking (`fetch`, `http`, `https`, `ws`, `net`, `dgram`, `dns`, `socket`)

Available globally and via `import ... from 'http' | 'https' | 'net' | 'dgram' | 'dns' | 'socket' | 'ws'`:
- **`fetch(url, init)` / `Headers` / `Response`:** Supports `http://`, `https://` (TLS 1.2 & 1.3 via mbedTLS + embedded Mozilla CA bundle), `file://`, `data:`.
- **`http` / `https`:** `createServer(handler)`, `request(url, opts, cb)`, `get(url, opts, cb)`.
- **`WebSocket` / `ws.WebSocketServer`:** `new WebSocket('ws://...' | 'wss://...')`, `new ws.WebSocketServer({ port })`.
- **`net`:** `createServer(onConn)`, `connect(port, host, cb)`, `createConnection(...)`, `isIP`, `isIPv4`, `isIPv6`, `interfaces()`.
- **`dgram`:** `createSocket('udp4' | 'udp6')` (`bind`, `send`, `address`, `setBroadcast`, `close`).
- **`dns`:** `lookup(host, family?)`, `resolve(host, family?)`.
- **`socket`:** Raw Winsock2/POSIX sockets (`create`, `bind`, `listen`, `accept`, `connect`, `send`, `recv`, `close`, `setReuseAddr`, `setNonBlocking`, `port`, `AF_INET`, `AF_INET6`, `SOCK_STREAM`, `SOCK_DGRAM`).
