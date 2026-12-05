// Native Windows GUI Showcase (600x420)
import win32 from 'win32';
if (!win32) {
  console.error('win32 library is only available on Windows.');
  process.exit(1);
}


win32.init();
const dark = win32.isDarkTheme();

const win = win32.createWindow({
  title: 'OniJS — Native Windows GUI (600x420)',
  width: 600,
  height: 420,
  darkMode: dark,
  backdrop: 'mica',
});

// Native Menu Bar
const menubar = win32.createMenu();
const fileMenu = win32.createPopupMenu();
fileMenu.append({
  text: 'Open File...',
  onClick: () => {
// console.log(win)
    const f = win32.openFileDialog(win, { title: 'Pick a file' });
    if (f) status.setPartText(0, 'Opened: ' + f);
  },
});
fileMenu.append({
  text: 'Choose Color...',
  onClick: () => {
    const c = win32.chooseColorDialog(win);
    if (c) status.setPartText(0, `Color: rgb(${c.r}, ${c.g}, ${c.b})`);
  },
});
fileMenu.append({ separator: true });
fileMenu.append({ text: 'Exit', onClick: () => win.close() });
menubar.append({ text: '&File', submenu: fileMenu });

const viewMenu = win32.createPopupMenu();
let isDark = dark;
viewMenu.append({
  text: 'Toggle Dark Mode',
  onClick: () => {
    isDark = !isDark;
    win.setDarkMode(isDark);
  },
});
menubar.append({ text: '&View', submenu: viewMenu });
win32.setMenu(win, menubar);

// Left column: standard controls
win32.createGroupBox(win, { text: 'Controls', x: 12, y: 10, width: 270, height: 220 });
const edit = win32.createEdit(win, { x: 24, y: 34, width: 165, height: 24, placeholder: 'Enter your name...' });
const greetBtn = win32.createButton(win, { text: 'Greet', x: 196, y: 33, width: 74, height: 26, default: true });
const combo = win32.createComboBox(win, { x: 24, y: 68, width: 246, items: ['Mica Backdrop', 'Acrylic Backdrop', 'None'], selectedIndex: 0 });
const slider = win32.createSlider(win, { x: 24, y: 102, width: 246, height: 30, min: 0, max: 100, value: 65 });
const progress = win32.createProgressBar(win, { x: 24, y: 138, width: 246, height: 18, min: 0, max: 100, value: 65 });
const chk = win32.createCheckBox(win, { text: 'Always on top', x: 24, y: 166, width: 130 });
const msgBtn = win32.createButton(win, { text: 'MessageBox', x: 160, y: 164, width: 110, height: 26 });
win32.createLabel(win, { text: 'DPI: ' + win32.getDpi(win), x: 24, y: 198, width: 100 });

// Right column: ListView + embedded OniJS Canvas2D
const lv = win32.createListView(win, {
  x: 294, y: 12, width: 294, height: 130,
  columns: [{ text: 'Control', width: 130 }, { text: 'Status', width: 140 }],
});
lv.addRow(['ComCtl32 v6', 'Enabled']);
lv.addRow(['DWM Dark Mode', isDark ? 'On' : 'Off']);
lv.addRow(['Canvas2D Embed', 'Active']);

const embed = win32.createCanvas(win, { x: 294, y: 152, width: 294, height: 200 });
const ocv = embed.getCanvas();
const octx = ocv.getContext('2d');

let angle = 0;
function drawEmbed() {
  const w = ocv.width, h = ocv.height;
  octx.fillStyle = '#0f172a';
  octx.fillRect(0, 0, w, h);
  octx.save();
  octx.translate(w / 2, h / 2);
  octx.rotate(angle);
  octx.fillStyle = '#38bdf8';
  octx.fillRect(-35, -35, 70, 70);
  octx.restore();
  octx.fillStyle = '#f8fafc';
  octx.font = '13px sans-serif';
  octx.textAlign = 'center';
  octx.fillText('OniJS Canvas2D inside Win32!', w / 2, h - 16);
  embed.invalidate(false);
}

win.setTimer(1, 16);
win.on('timer', (id) => {
  if (id === 1) {
    angle += 0.03;
    drawEmbed();
  }
});

// Status Bar
const status = win32.createStatusBar(win, { text: 'Ready' });
status.setParts([380, -1]);
status.setPartText(1, 'Win32 Native');

// Events
greetBtn.on('click', () => {
  const name = edit.getText() || 'World';
  status.setPartText(0, 'Hello, ' + name + '!');
});
combo.on('change', () => {
  const idx = combo.getSelectedIndex();
  win.setBackdrop(idx === 0 ? 'mica' : idx === 1 ? 'acrylic' : 'none');
});
slider.on('change', (val) => {
  progress.setValue(val);
  status.setPartText(0, 'Value: ' + val);
});
chk.on('change', () => win.setTopmost(chk.getChecked()));
msgBtn.on('click', () => win32.messageBox(win, 'Hello from native Win32 MessageBox!', 'OniJS', win32.MB_OK | win32.MB_ICONINFORMATION));
win.on('resize', (e) => {
  status.setBounds(0, 0, 0, 0);
});
win.on('close', () => win32.quit(0));

drawEmbed();
