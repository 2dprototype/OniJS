import win32 from 'win32';

const assert = {
  ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); },
  equal(a, b, msg) { if (a !== b) throw new Error(msg || `${a} !== ${b}`); },
};

let passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; }
  catch (e) { failed++; console.error('FAIL', name + ':', e.message || e); }
}

test('win32 system info & init', () => {
  assert.ok(win32 && typeof win32 === 'object');
  assert.equal(win32.init(), true);
  assert.ok(win32.getDpi() >= 96);
  const scr = win32.getScreenSize();
  assert.ok(scr.width > 0 && scr.height > 0);
  const wa = win32.getWorkArea();
  assert.ok(wa.width > 0 && wa.height > 0);
  assert.equal(typeof win32.isDarkTheme(), 'boolean');
});

test('win32 hidden window & all controls', () => {
  const win = win32.createWindow({ title: 'Win32 Test', width: 600, height: 420, show: false });
  assert.ok(win);
  assert.equal(win.getText(), 'Win32 Test');
  win.setText('Updated Title');
  assert.equal(win.getText(), 'Updated Title');

  const btn = win32.createButton(win, { text: 'OK', x: 10, y: 10, width: 80, height: 28, default: true });
  const chk = win32.createCheckBox(win, { text: 'Check', x: 10, y: 44, checked: true });
  assert.equal(chk.getChecked(), true);
  chk.setChecked(false);
  assert.equal(chk.getChecked(), false);

  const rad = win32.createRadioButton(win, { text: 'Radio', x: 10, y: 72, group: true, checked: true });
  const grp = win32.createGroupBox(win, { text: 'Group', x: 10, y: 100, width: 150, height: 60 });
  const lbl = win32.createLabel(win, { text: 'Label', x: 20, y: 120 });
  const lnk = win32.createLink(win, { text: '<a href="https://example.com">Site</a>', x: 20, y: 140 });
  const edt = win32.createEdit(win, { text: 'hello', placeholder: 'type...', x: 170, y: 10, width: 150 });
  assert.equal(edt.getText(), 'hello');

  const cmb = win32.createComboBox(win, { items: ['One', 'Two', 'Three'], selectedIndex: 1, x: 170, y: 44 });
  assert.equal(cmb.getSelectedIndex(), 1);
  cmb.addItem('Four');
  cmb.setSelectedIndex(3);
  assert.equal(cmb.getSelectedIndex(), 3);

  const lbx = win32.createListBox(win, { items: ['A', 'B'], x: 170, y: 80, width: 120, height: 60 });
  lbx.setSelectedIndex(1);
  assert.equal(lbx.getSelectedIndex(), 1);

  const lv = win32.createListView(win, { columns: ['Name', 'Val'], x: 330, y: 10, width: 240, height: 120 });
  assert.equal(lv.addRow(['Item 1', '100']), 0);

  const tv = win32.createTreeView(win, { x: 330, y: 140, width: 240, height: 100 });
  const root = tv.addNode(null, 'Root');
  tv.addNode(root, 'Child');
  tv.expandNode(root, true);

  const tab = win32.createTabControl(win, { tabs: ['Tab 1', 'Tab 2'], x: 10, y: 170, width: 300, height: 100 });
  assert.equal(tab.getSelectedIndex(), 0);
  tab.setSelectedIndex(1);
  assert.equal(tab.getSelectedIndex(), 1);

  const pb = win32.createProgressBar(win, { min: 0, max: 100, value: 45, x: 10, y: 280, width: 200, height: 20 });
  assert.equal(pb.getValue(), 45);
  pb.setValue(80);
  assert.equal(pb.getValue(), 80);

  const sld = win32.createSlider(win, { min: 0, max: 100, value: 25, x: 10, y: 310, width: 200, height: 30 });
  assert.equal(sld.getValue(), 25);

  const ud = win32.createUpDown(win, { min: 0, max: 50, value: 12, x: 220, y: 280 });
  assert.equal(ud.getValue(), 12);

  const dtp = win32.createDateTimePicker(win, { x: 260, y: 280, width: 140, height: 24 });
  const sb = win32.createStatusBar(win, { text: 'Ready' });
  sb.setParts([200, -1]);
  sb.setPartText(1, 'OK');

  const pnl = win32.createPanel(win, { x: 10, y: 350, width: 80, height: 40 });
  const cv = win32.createCanvas(win, { x: 100, y: 350, width: 80, height: 40 });
  assert.ok(cv.getCanvas());

  const menu = win32.createMenu();
  const sub = win32.createPopupMenu();
  const mid = sub.append({ text: 'About', onClick: () => {} });
  sub.setItemChecked(mid, true);
  sub.setItemEnabled(mid, false);
  sub.setItemText(mid, 'About OniJS');
  menu.append({ text: 'Help', submenu: sub });
  win32.setMenu(win, menu);

  // Window positioning, fullscreen, borderless, snapping, z-order
  win.setPosition(50, 60);
  const pos = win.getPosition();
  assert.equal(pos.x, 50);
  assert.equal(pos.y, 60);
  win.center();
  win.snapTo('left');
  win.setMinSize(300, 200);
  win.setMaxSize(1200, 900);
  win.setBorderless(true);
  assert.equal(win.isBorderless(), true);
  win.setBorderless(false);
  assert.equal(win.isBorderless(), false);
  win.setResizable(false);
  assert.equal(win.isResizable(), false);
  win.setResizable(true);
  win.setFullscreen(true);
  assert.equal(win.isFullscreen(), true);
  win.setFullscreen(false);
  assert.equal(win.isFullscreen(), false);
  const pl = win.getPlacement();
  assert.ok(pl.width > 0);
  win.setPlacement(pl);

  // New controls
  const tb = win32.createToolBar(win, { buttons: [{ text: 'New', id: 5001 }, { separator: true }, { text: 'Save', id: 5002 }] });
  const re = win32.createRichEdit(win, { text: 'Rich text', x: 10, y: 40, width: 120, height: 60 });
  re.appendText(' more');
  assert.ok(re.getText().includes('more'));
  const mc = win32.createMonthCalendar(win, { x: 140, y: 40 });
  const sb2 = win32.createScrollBar(win, { min: 0, max: 50, value: 10, x: 10, y: 110 });
  assert.equal(sb2.getValue(), 10);
  const spl = win32.createSplitter(win, { x: 200, y: 10, width: 6, height: 100 });
  const pic = win32.createPictureBox(win, { x: 210, y: 10, width: 40, height: 40 });
  const ip = win32.createIpAddress(win, { x: 210, y: 60 });
  ip.setAddress('127.0.0.1');
  assert.equal(ip.getAddress(), '127.0.0.1');
  const hk = win32.createHotKey(win, { x: 210, y: 90 });
  const rb = win32.createRebar(win, {});
  const hdr = win32.createHeader(win, { columns: ['ColA', 'ColB'], x: 10, y: 140 });
  assert.ok(tb && mc && spl && pic && hk && rb && hdr);

  // Monitors, cursor, known folders
  const mons = win32.getMonitors();
  assert.ok(Array.isArray(mons) && mons.length >= 1);
  const cp = win32.getCursorPos();
  assert.ok(typeof cp.x === 'number' && typeof cp.y === 'number');
  assert.ok(win32.getKnownFolder('temp').length > 0);

  // off()
  const fn = () => {};
  win.on('resize', fn);
  win.off('resize', fn);

  assert.ok(btn && rad && grp && lbl && lnk && dtp && pnl);
  win32.pump();
  win.destroy();
  win32.pump();
});

console.log(`win32_test: ${passed} passed, ${failed} failed`);
if (failed) process.exit(1);
