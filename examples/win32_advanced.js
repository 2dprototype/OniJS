// Advanced Windows Native GUI showcase (600x420)
import win32 from 'win32';
if (!win32) {
  console.error('win32 library is only available on Windows.');
  process.exit(1);
}

win32.init();

const win = win32.createWindow({
  title: 'OniJS — Advanced Win32 GUI (600x420)',
  width: 600,
  height: 420,
  center: true,
  darkMode: win32.isDarkTheme(),
  minWidth: 500,
  minHeight: 360,
});

const tb = win32.createToolBar(win, {
  buttons: [
    { text: 'Center', id: 101 },
    { text: 'Snap Left', id: 102 },
    { text: 'Snap Right', id: 103 },
    { separator: true },
    { text: 'Fullscreen', id: 104 },
    { text: 'TaskDialog', id: 105 },
  ],
});

const tabs = win32.createTabControl(win, {
  tabs: ['Editor & Inputs', 'Calendar & Tree'],
  x: 10, y: 36, width: 580, height: 340,
});

// Tab 0 controls
const rich = win32.createRichEdit(win, {
  text: 'Welcome to OniJS Win32 RichEdit!\r\nVisit https://github.com/2dprototype/OniJS',
  x: 22, y: 70, width: 320, height: 220,
});
const ip = win32.createIpAddress(win, { x: 356, y: 70, width: 180 });
ip.setAddress('127.0.0.1');
ip.setTooltip('Enter an IPv4 address');
const hk = win32.createHotKey(win, { x: 356, y: 104, width: 180 });
hk.setTooltip('Press a shortcut combination');
const scroll = win32.createScrollBar(win, { x: 22, y: 300, width: 320, min: 0, max: 100, value: 40 });
const scrollLbl = win32.createLabel(win, { text: 'Scroll: 40', x: 356, y: 300, width: 120 });

// Tab 1 controls (hidden initially)
const cal = win32.createMonthCalendar(win, { x: 22, y: 70, width: 240, height: 175 });
cal.hide();
const tree = win32.createTreeView(win, { x: 274, y: 70, width: 300, height: 220 });
const r = tree.addNode(null, 'OniJS');
tree.addNode(r, 'Canvas 2D');
tree.addNode(r, 'SDL3');
tree.addNode(r, 'Win32 Native GUI');
tree.addNode(r, 'Networking (HTTP/WS/TCP/UDP)');
tree.expandNode(r, true);
tree.hide();

tabs.on('change', (idx) => {
  const t0 = idx === 0;
  [rich, ip, hk, scroll, scrollLbl].forEach((c) => (t0 ? c.show() : c.hide()));
  [cal, tree].forEach((c) => (t0 ? c.hide() : c.show()));
});

scroll.on('change', (v) => scrollLbl.setText('Scroll: ' + v));

tb.on('click', (id) => {
  if (id === 101) win.center();
  else if (id === 102) win.snapTo('left');
  else if (id === 103) win.snapTo('right');
  else if (id === 104) win.setFullscreen(!win.isFullscreen());
  else if (id === 105) {
    win32.taskDialog(win, {
      title: 'OniJS TaskDialog',
      header: 'Native Windows TaskDialog',
      content: 'IP: ' + ip.getAddress(),
      buttons: win32.TDCBF_OK_BUTTON | win32.TDCBF_CANCEL_BUTTON,
    });
  }
});

const sb = win32.createStatusBar(win, { text: 'Ready — 600x420' });
win.on('close', () => win32.quit(0));
