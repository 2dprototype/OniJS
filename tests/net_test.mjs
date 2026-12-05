import http from 'http';
import net from 'net';
import dgram from 'dgram';
import dns from 'dns';
import socket from 'socket';
import ws from 'ws';

const assert = {
  ok(v, msg) { if (!v) throw new Error(msg || 'assertion failed'); },
  equal(a, b, msg) { if (a !== b) throw new Error(msg || `${a} !== ${b}`); },
};

let passed = 0, failed = 0;
async function test(name, fn) {
  try { await fn(); passed++; }
  catch (e) { failed++; console.error('FAIL', name + ':', e.message || e); }
}

await test('dns.lookup & net.interfaces & net.isIP', async () => {
  const res = await dns.lookup('localhost');
  assert.ok(res && res.address);
  const ifaces = net.interfaces();
  assert.ok(ifaces && typeof ifaces === 'object' && Object.keys(ifaces).length > 0);
  assert.equal(net.isIP('127.0.0.1'), 4);
  assert.equal(net.isIP('::1'), 6);
  assert.equal(net.isIP('not-an-ip'), 0);
});

await test('http.createServer + fetch GET & POST', async () => {
  const srv = http.createServer((req, res) => {
    const bodyText = new TextDecoder().decode(req.body);
    res.writeHead(200, { 'Content-Type': 'application/json', 'X-Echo': req.method });
    res.end(JSON.stringify({ url: req.url, body: bodyText }));
  });
  srv.listen(0, '127.0.0.1');
  const port = srv.address().port;
  assert.ok(port > 0);

  const r = await fetch(`http://127.0.0.1:${port}/hello`, {
    method: 'POST',
    headers: { 'Content-Type': 'text/plain' },
    body: 'onijs-net',
  });
  assert.equal(r.status, 200);
  assert.equal(r.ok, true);
  assert.equal(r.headers.get('x-echo'), 'POST');
  const data = await r.json();
  assert.equal(data.url, '/hello');
  assert.equal(data.body, 'onijs-net');
  srv.close();
});

await test('net.createServer + net.connect TCP echo', async () => {
  await new Promise((resolve, reject) => {
    const srv = net.createServer((c) => {
      c.on('data', (d) => c.write(d));
    });
    srv.listen(0, '127.0.0.1', () => {
      const port = srv.address().port;
      const cli = net.connect(port, '127.0.0.1', () => {
        cli.write('ping-tcp');
      });
      cli.on('data', (d) => {
        const msg = new TextDecoder().decode(d);
        cli.destroy();
        srv.close();
        if (msg === 'ping-tcp') resolve();
        else reject(new Error('unexpected: ' + msg));
      });
      cli.on('error', reject);
    });
  });
});

await test('dgram UDP loopback', async () => {
  await new Promise((resolve, reject) => {
    const rx = dgram.createSocket('udp4');
    const tx = dgram.createSocket('udp4');
    rx.on('message', (data, rinfo) => {
      const msg = new TextDecoder().decode(data);
      rx.close(); tx.close();
      if (msg === 'hello-udp' && rinfo.port > 0) resolve();
      else reject(new Error('unexpected udp: ' + msg));
    });
    rx.bind(0, '127.0.0.1', () => {
      const port = rx.address().port;
      tx.send('hello-udp', port, '127.0.0.1');
    });
  });
});

await test('WebSocketServer + WebSocket client', async () => {
  await new Promise((resolve, reject) => {
    const wss = new ws.WebSocketServer({ port: 0 });
    const port = wss.address().port;
    wss.on('connection', (sock) => {
      sock.on('message', (msg) => sock.send('echo:' + msg));
    });
    const client = new WebSocket(`ws://127.0.0.1:${port}`);
    client.onopen = () => client.send('hi-ws');
    client.onmessage = (e) => {
      client.close();
      wss.close();
      if (e.data === 'echo:hi-ws') resolve();
      else reject(new Error('unexpected ws: ' + e.data));
    };
    client.onerror = () => reject(new Error('ws error'));
  });
});

await test('raw socket TCP loopback', async () => {
  const sfd = socket.create(socket.AF_INET, socket.SOCK_STREAM, 0);
  socket.setReuseAddr(sfd, true);
  assert.equal(socket.bind(sfd, '127.0.0.1', 0), 0);
  assert.equal(socket.listen(sfd, 4), 0);
  const port = socket.port(sfd);
  const cfd = socket.create(socket.AF_INET, socket.SOCK_STREAM, 0);
  assert.equal(socket.connect(cfd, '127.0.0.1', port), 0);
  const afd = socket.accept(sfd);
  assert.ok(afd >= 0);
  socket.send(cfd, 'raw-ok');
  const got = new TextDecoder().decode(socket.recv(afd, 64));
  assert.equal(got, 'raw-ok');
  socket.close(cfd);
  socket.close(afd);
  socket.close(sfd);
});

await test('live HTTPS fetch (https://example.com)', async () => {
  const r = await fetch('https://example.com');
  assert.equal(r.status, 200);
  const txt = await r.text();
  assert.ok(txt.includes('Example Domain'));
});

console.log(`net_test: ${passed} passed, ${failed} failed`);
if (failed) process.exit(1);
