// minimal test harness
let pass = 0, fail = 0;
export function test(name, fn) {
  try { fn(); pass++; }
  catch (e) { fail++; console.error(`  FAIL ${name}: ${e.message}`); }
}
export async function atest(name, fn) {
  try { await fn(); pass++; } catch (e) { fail++; console.error(`  FAIL ${name}: ${e.message}`); }
}
export function eq(a, b, msg = '') {
  if (JSON.stringify(a) !== JSON.stringify(b)) throw new Error(`${msg} expected ${JSON.stringify(b)}, got ${JSON.stringify(a)}`);
}
export function near(a, b, tol = 2, msg = '') {
  for (let i = 0; i < b.length; i++) if (Math.abs(a[i] - b[i]) > tol) throw new Error(`${msg} expected ~[${[...b]}], got [${[...a]}]`);
}
export function throws(fn, name) {
  try { fn(); } catch (e) { if (name && e.name !== name) throw new Error(`expected ${name}, got ${e.name}`); return; }
  throw new Error('expected throw');
}
export function px(ctx, x, y) { return [...ctx.getImageData(x, y, 1, 1).data]; }
export function mk(w = 100, h = 100) { const c = new OffscreenCanvas(w, h); return [c, c.getContext('2d')]; }
export function done(label) {
  console.log(`${label}: ${pass} passed, ${fail} failed`);
  if (fail) process.exitCode = 1;
}
