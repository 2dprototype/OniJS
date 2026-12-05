// Complete fs, fs/promises, os, and path example
import fs from 'fs';
import { readFile, writeFile, rm } from 'fs/promises';
import os from 'os';
import path from 'path';

console.log('OS:', os.type(), os.platform(), os.arch(), 'Host:', os.hostname());
console.log('User:', os.userInfo().username, 'Home:', os.homedir());
console.log('CPUs:', os.cpus().length, 'Mem (MB):', Math.round(os.totalmem() / 1048576), 'Free:', Math.round(os.freemem() / 1048576));

const dir = path.join(os.tmpdir(), 'onijs_example_' + Date.now());
fs.mkdirSync(dir, { recursive: true });
const file = path.join(dir, 'note.txt');

fs.writeFileSync(file, 'Hello ');
fs.appendFileSync(file, 'OniJS!');
console.log('Sync read:', fs.readFileSync(file, 'utf8'));
console.log('Files in dir:', fs.readdirSync(dir));

await writeFile(file, 'Async write via fs/promises');
console.log('Async read:', await readFile(file, 'utf8'));

await rm(dir, { recursive: true, force: true });
console.log('Cleaned up:', !fs.existsSync(dir));
