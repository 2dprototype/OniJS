# Third-party code bundled in OniJS

| Component | Location | Version | License |
|---|---|---|---|
| QuickJS-ng (JS engine) | `third_party/quickjs` | 0.18.0 | MIT (`LICENSE`) |
| stb_image / stb_image_write / stb_truetype / stb_rect_pack | `third_party/stb` | – | MIT or public domain (`LICENSE`) |
| Mbed TLS (TLS/crypto) | `third_party/mbedtls` | 3.6.2 | Apache-2.0 OR GPL-2.0-or-later (`LICENSE`) |
| Mongoose (HTTP/WS/TCP/UDP) | `third_party/mongoose` | 7.24 | GPL-2.0-only **or commercial** (see header of `mongoose.h`) |
| SDL3 (windowing, optional; headers + Windows DLL) | `third_party/sdl3` | 3.4.14 | zlib (`share/licenses/SDL3/LICENSE.txt`) |
| Mozilla CA bundle | `third_party/certs/cacert.pem` | – | MPL-2.0 |
| Liberation Sans (default font) | `assets/fonts` | – | SIL Open Font License 1.1 |

Note: Mongoose is GPLv2/commercial dual-licensed; distributing OniJS binaries that include it requires complying with the GPL or holding a commercial Mongoose license.
