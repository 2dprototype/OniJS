# `sdl` — native SDL3 bindings

Available only in SDL-enabled builds. Direct handle-based bindings to SDL 3.x (windows, renderer, textures, surfaces, input,
gamepads, audio streams). Use this *instead of* the Canvas model when you want a pure SDL renderer; `OniJS.*` window control
applies to the built-in canvas window.

```js
import sdl from 'sdl';
sdl.init(sdl.INIT_VIDEO | sdl.INIT_EVENTS);
const { window, renderer } = sdl.createWindowAndRenderer('Demo', 600, 420, sdl.WINDOW_RESIZABLE);
let ev, running = true;
while (running) {
  while ((ev = sdl.pollEvent()) !== null) if (ev.type === sdl.EVENT_QUIT || ev.type === sdl.EVENT_WINDOW_CLOSE_REQUESTED) running = false;
  sdl.setRenderDrawColor(renderer, 20, 20, 30, 255); sdl.renderClear(renderer);
  sdl.setRenderDrawColor(renderer, 255, 120, 0, 255); sdl.renderFillRect(renderer, { x: 10, y: 10, w: 80, h: 80 });
  sdl.renderPresent(renderer);
}
sdl.quit();
```
See `examples/sdl_native.js` for a complete program.

## Constants
`INIT_AUDIO INIT_VIDEO INIT_JOYSTICK INIT_HAPTIC INIT_GAMEPAD INIT_EVENTS`,
`WINDOW_FULLSCREEN WINDOW_HIDDEN WINDOW_BORDERLESS WINDOW_RESIZABLE WINDOW_MINIMIZED WINDOW_MAXIMIZED WINDOW_HIGH_PIXEL_DENSITY WINDOW_ALWAYS_ON_TOP`,
plus event-type and key/scancode/button constants (inspect `Object.keys(sdl)`).

## Functions
**Core / time / hints**: `init initSubSystem quitSubSystem wasInit quit getError clearError getVersion getRevision getPlatform setHint getHint getTicks getTicksNS getPerformanceCounter getPerformanceFrequency delay delayNS`

**Displays / windows**: `getDisplays getPrimaryDisplay getDisplayBounds getDisplayUsableBounds getCurrentDisplayMode getDisplayContentScale createWindow createWindowAndRenderer destroyWindow getDefaultWindow getDefaultRenderer getWindowID getWindowTitle setWindowTitle getWindowSize setWindowSize getWindowSizeInPixels getWindowPosition setWindowPosition setWindowMinimumSize setWindowMaximumSize setWindowFullscreen setWindowResizable setWindowBordered setWindowAlwaysOnTop setWindowOpacity getWindowOpacity getWindowFlags getWindowDisplayScale minimizeWindow maximizeWindow restoreWindow showWindow hideWindow raiseWindow setWindowIcon`

**Renderer / textures / surfaces**: `createRenderer destroyRenderer getRendererName setRenderDrawColor setRenderDrawColorFloat getRenderDrawColor setRenderDrawBlendMode setRenderVSync setRenderViewport setRenderClipRect setRenderLogicalPresentation renderClear renderPresent renderPoint renderLine renderRect renderFillRect renderDebugText createTexture createTextureFromSurface destroyTexture updateTexture setTextureColorMod setTextureAlphaMod setTextureBlendMode setTextureScaleMode renderTexture renderTextureRotated createSurface destroySurface loadBMP saveBMP blitSurface`

**Events / input**: `pollEvent` (→ event object or `null`), `waitEvent`, `waitEventTimeout(ms)`, `hasEvent(type)`, `flushEvents(min, max)`, `getKeyboardState getModState getKeyName getScancodeName getKeyFromName getMouseState getGlobalMouseState warpMouseInWindow setWindowRelativeMouseMode showCursor hideCursor cursorVisible createSystemCursor setCursor destroyCursor startTextInput stopTextInput`
Event objects: `{type, timestamp, windowID, ...}` with — key: `scancode key mod down repeat`; text: `text`; mouse motion: `x y xrel yrel state`; mouse button: `button down clicks x y`; wheel: `x y mouseX mouseY`; gamepad button: `which button down`; gamepad axis: `which axis value`; drop: `data x y`.

**Clipboard / gamepad / audio / misc**: `getClipboardText setClipboardText hasClipboardText getGamepads openGamepad closeGamepad getGamepadName getGamepadButton getGamepadAxis rumbleGamepad openAudioDeviceStream putAudioStreamData getAudioStreamQueued clearAudioStream pauseAudioStreamDevice resumeAudioStreamDevice destroyAudioStream showSimpleMessageBox getBasePath getPrefPath(org, app) getPowerInfo`
