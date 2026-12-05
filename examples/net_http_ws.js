// Full HTTP Server + WebSocket + fetch() example
import http from 'http';
import ws from 'ws';

console.log(http)

const server = http.createServer((req, res) => {
  if (req.url === '/api/info') {
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ runtime: 'OniJS', method: req.method, time: Date.now() }));
    return;
  }
  res.writeHead(200, { 'Content-Type': 'text/plain' });
  res.end('Hello from OniJS HTTP Server!\nTry GET /api/info or connect via WebSocket.');
});

server.listen(0, '127.0.0.1', async () => {
  const port = server.address().port;
  console.log(`HTTP server listening on http://127.0.0.1:${port}`);

  // Test fetch() against our own HTTP server
  const resp = await fetch(`http://127.0.0.1:${port}/api/info`);
  console.log('fetch() response:', await resp.json());

  // Test live HTTPS fetch()
  const httpsResp = await fetch('https://example.com');
  console.log('HTTPS example.com status:', httpsResp.status);

  // Test WebSocketServer + WebSocket client
  const wss = new ws.WebSocketServer({ port: 0 });
  const wsPort = wss.address().port;
  wss.on('connection', (sock) => {
    sock.on('message', (msg) => {
      console.log('WS server received:', msg);
      sock.send('Echo: ' + msg);
    });
  });

  const client = new WebSocket(`ws://127.0.0.1:${wsPort}`);
  client.onopen = () => client.send('Hello WebSocket!');
  client.onmessage = (e) => {
    console.log('WS client received:', e.data);
    client.close();
    wss.close();
    server.close();
  };
});
