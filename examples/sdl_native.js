// Pure JS-side SDL3 library (`sdl.*`) demo (600x420)
import sdl from 'sdl';
if (!sdl) {
  console.error('This example requires SDL3 support.');
  process.exit(1);
}

sdl.init(sdl.INIT_VIDEO | sdl.INIT_EVENTS);

const { window, renderer } = sdl.createWindowAndRenderer(
  'OniJS — Native sdl.* Demo (600x420)',
  600,
  420,
  sdl.WINDOW_RESIZABLE
);
sdl.setRenderVSync(renderer, 1);

let box = { x: 260, y: 170, w: 80, h: 80 };
let vx = 3.2, vy = 2.4;
let running = true;
let mouse = { x: 300, y: 210 };

while (running) {
  let ev;
  while ((ev = sdl.pollEvent()) !== null) {
    if (ev.type === sdl.EVENT_QUIT || ev.type === sdl.EVENT_WINDOW_CLOSE_REQUESTED) {
      running = false;
    } else if (ev.type === sdl.EVENT_KEY_DOWN && ev.scancode === sdl.SCANCODE_ESCAPE) {
      running = false;
    } else if (ev.type === sdl.EVENT_MOUSE_MOTION) {
      mouse.x = ev.x;
      mouse.y = ev.y;
    }
  }

  const kb = sdl.getKeyboardState();
  if (kb[sdl.SCANCODE_LEFT] || kb[sdl.SCANCODE_A]) box.x -= 4;
  if (kb[sdl.SCANCODE_RIGHT] || kb[sdl.SCANCODE_D]) box.x += 4;
  if (kb[sdl.SCANCODE_UP] || kb[sdl.SCANCODE_W]) box.y -= 4;
  if (kb[sdl.SCANCODE_DOWN] || kb[sdl.SCANCODE_S]) box.y += 4;

  const size = sdl.getWindowSize(window);
  box.x += vx;
  box.y += vy;
  if (box.x < 0 || box.x + box.w > size.w) { vx = -vx; box.x = Math.max(0, Math.min(box.x, size.w - box.w)); }
  if (box.y < 0 || box.y + box.h > size.h) { vy = -vy; box.y = Math.max(0, Math.min(box.y, size.h - box.h)); }

  sdl.setRenderDrawColor(renderer, 18, 22, 34, 255);
  sdl.renderClear(renderer);

  // Moving box
  sdl.setRenderDrawColor(renderer, 56, 189, 248, 255);
  sdl.renderFillRect(renderer, box);

  // Mouse reticle
  sdl.setRenderDrawColor(renderer, 244, 114, 182, 255);
  sdl.renderLine(renderer, mouse.x - 12, mouse.y, mouse.x + 12, mouse.y);
  sdl.renderLine(renderer, mouse.x, mouse.y - 12, mouse.x, mouse.y + 12);

  // Debug text
  sdl.setRenderDrawColor(renderer, 248, 250, 252, 255);
  sdl.renderDebugText(renderer, 16, 16, 'OniJS sdl.* Native Renderer (WASD/Arrows to nudge, ESC to quit)');
  sdl.renderDebugText(renderer, 16, 34, `Window: ${size.w}x${size.h} | Mouse: ${mouse.x | 0}, ${mouse.y | 0}`);

  sdl.renderPresent(renderer);
}

sdl.destroyRenderer(renderer);
sdl.destroyWindow(window);
sdl.quit();
