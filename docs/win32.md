# `win32` — native Windows GUI (Windows only)

Win32 top-level windows with Common Controls v6, menus, tray icons, dialogs, DWM styling (dark mode, Mica/Acrylic),
drag-and-drop, hotkeys, and embedded Canvas 2D surfaces. On other platforms importing `win32` throws `ReferenceError: module 'win32' is not available on this platform`.
Requires the `Conijs_comctl6.manifest` that is linked into the Windows build.

```js
import win32 from 'win32';
win32.init();
const win = win32.createWindow({ title: 'Hello', width: 600, height: 420, darkMode: win32.isDarkTheme(), backdrop: 'mica' });
const btn = win32.createButton(win, { text: 'Click', x: 20, y: 20, width: 90, height: 26, default: true });
btn.on('click', () => win32.messageBox(win, 'Hi!', 'OniJS'));
win.on('close', () => win32.quit(0));
win32.run();                // message loop (or call win32.pump() yourself)
```
Examples: `examples/win32_gui.js`, `examples/win32_advanced.js`.

## System
`init() pump() run() quit(code) getDpi(win?) getScreenSize() getWorkArea() getMonitors() isDarkTheme() getCursorPos() setCursorPos(x,y) isKeyDown(vk) getKeyState(vk) getForegroundWindow() setForegroundWindow(win) openUrl(url) showInExplorer(path) getKnownFolder(name) shellExecute(...) messageBeep(type) playSound(...) getClipboardText() setClipboardText(s) regRead(root, subkey, name) regWrite(root, subkey, name, val) regDelete(root, subkey, name?)`

## Windows — `createWindow(opts)`
Options: `title width height x y resizable borderless topmost toolWindow darkMode backdrop('mica'|'acrylic'|'tabbed') show maximized minimized center fullscreen minWidth minHeight maxWidth maxHeight`.

Methods: `show hide close destroy focus enable setPosition getPosition setSize getSize setBounds getBounds getClientSize center(target?) snapTo(edge) moveToMonitor(idx) setMinSize setMaxSize setFullscreen isFullscreen setBorderless isBorderless setResizable isResizable minimize maximize restore bringToFront sendToBack isVisible isEnabled isFocused isMaximized isMinimized getHandle getPlacement setPlacement`
Styling: `setText getText setFont setTopmost setOpacity setDarkMode setBackdrop setCornerPreference setCaptionColor setBorderColor setColors(fg, bg) setIcon setCursor setTooltip flash setTimer killTimer enableDropFiles registerHotKey unregisterHotKey captureMouse screenToClient clientToScreen`
Events: `on(name, fn)` / `off(name, fn?)`. Event names emitted by windows/controls: `blur change char click close columnclick dblclick destroy drag dropfiles focus hotkey itemclick link move paint resize select timer wheel`.

## Controls — `createX(parent, opts)`
`createButton createCheckBox createRadioButton createGroupBox createLabel createLink createEdit createComboBox createListBox createListView createTreeView createTabControl createProgressBar createSlider createUpDown createDateTimePicker createStatusBar createPanel createCanvas createToolBar createRichEdit createMonthCalendar createScrollBar createSplitter createPictureBox createIpAddress createHotKey createRebar createHeader`
Common options: `text x y width height`; controls share the window-style methods/events above. `createCanvas(parent, opts)` returns a node with `getCanvas()` giving a Canvas 2D-compatible canvas that renders into a native child window.

## Menus, tray, dialogs
`createMenu() createPopupMenu() setMenu(win, menu) createTrayIcon(opts)`; menu `append({ text, onClick, ... })`;
`messageBox taskDialog openFileDialog(win, {title, filter, multiSelect}) saveFileDialog browseFolderDialog chooseColorDialog chooseFontDialog`.
