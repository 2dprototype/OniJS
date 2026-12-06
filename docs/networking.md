# Networking

Implemented in `src/js_net.c` on Mongoose (HTTP/WS/TCP/UDP) + mbedTLS (TLS 1.2/1.3) with an embedded Mozilla CA bundle
(`third_party/certs/cacert.pem`), and raw Winsock2/POSIX sockets.

## fetch
```js
const r = await fetch('https://example.com/api', { method: 'POST', headers: {...}, body: '...', rejectUnauthorized: true });
r.status; r.headers; await r.text(); await r.json(); await r.arrayBuffer(); await r.blob();
```
Schemes: `http:`, `https:`, `file:` (and plain paths), `data:`. Network failures reject with `TypeError('fetch failed: ...')`.
`Headers`, `Response` are provided as globals.

## http / https
```js
import http from 'http';
const srv = http.createServer((req, res) => {
  // req: { method, url (with ?query), headers, body }
  res.setHeader('content-type', 'text/plain');
  res.writeHead(200, { 'x-a': 'b' });  // optional
  res.write('chunk'); res.end('done');
});
srv.listen(8080, '127.0.0.1', () => console.log(srv.address().port));   // port 0 = pick free port
srv.close();
```
`https.createServer({ cert, key }, handler)`. `http.request(url, opts, cb)` / `http.get(...)` are thin wrappers over `fetch`
and return a promise of the `Response` (not a Node ClientRequest). Response bodies are buffered and sent on `res.end()`.

## WebSocket / ws
```js
const ws = new WebSocket('wss://host/path');             // browser API: onopen/onmessage/onerror/onclose, send(), close(), readyState
ws.on('message', e => ...);                              // emitter-style also works
import { WebSocketServer } from 'ws';
const wss = new WebSocketServer({ port: 9000 });
wss.on('connection', (sock, req) => { sock.on('message', m => sock.send(m)); sock.on('close', ...); });
```
Server `wss.address()`, `wss.close()`.

## net (TCP)
```js
import net from 'net';
net.createServer(sock => { sock.on('data', d => sock.write(d)); sock.on('close', ...); }).listen(7000, '127.0.0.1');
const c = net.connect(7000, '127.0.0.1', () => c.write('hi'));   // also connect({port, host}), createConnection
c.on('data', d => ...); c.on('error', e => ...); c.end(); c.destroy();
net.isIP(s) /* 4|6|0 */; net.isIPv4(s); net.isIPv6(s); net.interfaces();
```
Sockets expose `remoteAddress`, `remotePort` (server side), `write`, `end`, `destroy`, and events `connect data error close`.

## dgram (UDP)
`dgram.createSocket('udp4'|'udp6')` → `bind(port, host, cb)`, `send(msg, port, host, cb)`, `address()`, `setBroadcast(bool)`, `close()`;
events `message (data, {address, port, size})`, `listening`, `close`.

## dns
`dns.lookup(host, family=0)` → Promise of first address; `dns.resolve(host, family=0)` → Promise of all addresses.

## socket (raw)
Constants `AF_INET AF_INET6 SOCK_STREAM SOCK_DGRAM`; functions `create(af, type, proto)`, `bind(fd, host, port)`, `listen(fd, backlog)`,
`accept(fd)`, `connect(fd, host, port)`, `send(fd, data)`, `recv(fd, max)`, `close(fd)`, `setReuseAddr(fd, bool)`, `setNonBlocking(fd)`, `port(fd)`.
