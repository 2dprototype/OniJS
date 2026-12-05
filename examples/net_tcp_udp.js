// TCP (net), UDP (dgram), DNS, Raw Socket, and Network Interfaces example
import net from 'net';
import dgram from 'dgram';
import dns from 'dns';

async function main() {
  console.log('DNS lookup localhost:', await dns.lookup('localhost'));
  console.log('Network interfaces:', Object.keys(net.interfaces()));

  // TCP echo
  await new Promise((resolve) => {
    const srv = net.createServer((sock) => {
      sock.on('data', (d) => {
        console.log('TCP server got:', new TextDecoder().decode(d));
        sock.write(d);
      });
    });
    srv.listen(0, '127.0.0.1', () => {
      const cli = net.connect(srv.address().port, '127.0.0.1', () => {
        cli.write('Hello TCP!');
      });
      cli.on('data', (d) => {
        console.log('TCP client got:', new TextDecoder().decode(d));
        cli.destroy();
        srv.close();
        resolve();
      });
    });
  });

  // UDP loopback
  await new Promise((resolve) => {
    const rx = dgram.createSocket('udp4');
    const tx = dgram.createSocket('udp4');
    rx.on('message', (data, rinfo) => {
      console.log(`UDP received "${new TextDecoder().decode(data)}" from ${rinfo.address}:${rinfo.port}`);
      rx.close();
      tx.close();
      resolve();
    });
    rx.bind(0, '127.0.0.1', () => {
      tx.send('Hello UDP!', rx.address().port, '127.0.0.1');
    });
  });
}

main();
