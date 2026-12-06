# `fs`, `fs/promises`, `os`, `path`

Node-compatible subsets. Import as `import fs from 'fs'`, `import { join } from 'path'`, `import fsp from 'fs/promises'`.

## fs
Sync API (the async API in `fs.promises` / `fs/promises` wraps the same calls and returns promises):

| Function | Notes |
|---|---|
| `existsSync(p)`, `accessSync(p)` | `accessSync` throws `ENOENT` |
| `readFileSync(p, enc?)` | returns `Uint8Array`, or a string if `enc` (`'utf8'`) / `{encoding}` is given |
| `writeFileSync(p, data)`, `appendFileSync(p, data)` | string or bytes |
| `statSync(p)`, `lstatSync(p)` | stat object + `isFile()`, `isDirectory()`, `isSymbolicLink()` (always false) |
| `readdirSync(p, { withFileTypes })` | names, or Dirent-like objects |
| `mkdirSync(p, { recursive })`, `rmdirSync(p, { recursive })`, `rmSync(p, { recursive, force })` | |
| `unlinkSync`, `renameSync`, `copyFileSync`, `realpathSync`, `chmodSync(p, mode)` | |
| `openSync(p, flags='r')`, `readSync(fd, buf, offset, length)`, `writeSync(fd, data)`, `closeSync(fd)` | file descriptors |
| `constants` | `F_OK R_OK W_OK X_OK` |

`fs/promises`: `readFile writeFile appendFile stat lstat readdir mkdir rmdir rm unlink rename copyFile realpath chmod access`.

## os
`EOL`, `devNull`, `platform()`, `arch()`, `type()`, `release()`, `version()`, `machine()`, `hostname()`, `homedir()`, `tmpdir()`,
`cpus()`, `totalmem()`, `freemem()`, `uptime()`, `loadavg()` (zeros), `userInfo()`, `networkInterfaces()`, `endianness()`, `constants.signals`.

## path
`sep`, `delimiter`, `isAbsolute`, `normalize`, `join`, `resolve`, `dirname`, `basename(p, ext?)`, `extname`, `parse`, `format`, `relative`.
Handles both `/` and `\` and drive letters on Windows. There is no `path.posix`/`path.win32`.
