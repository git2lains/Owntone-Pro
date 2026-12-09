# OwnTone-Pro

**OwnTone-Pro** is a streamlined, high-efficiency fork of [OwnTone](https://owntone.github.io/owntone-server/) (`29.4`) tailored for **AirPlay 1/2 lossless audio**, **adaptive Opus/MP3/FLAC browser streaming**, **QQ-Music-style library & queue ergonomics**, **Custom Songlists**, **5-tier live LRC lyrics**, and a **server-side 10-band graphic EQ + DSP engine**.

---

## Architecture Overview

Legacy and rarely used subsystems have been stripped from both the C daemon and the Vue 3 client, reducing the compiled `owntone` binary from **5.4 MB to ~1.0 MB** while preserving full AirPlay, FFmpeg decoding/encoding, WebSockets, JSON API, Artwork, and DAAP/DACP support:

- **Removed from C backend**: Spotify (`librespot-c`), Chromecast, MPD, Last.fm, local ALSA / PulseAudio / PipeWire sinks, RSS podcast scanner, iTunes XML scanner, `.smartpl` / `.m3u` disk scanners.
- **Streamlined Vue 3 navigation**: `/files`, `/artists`, `/songlists`, `/search`, `/queue`, `/player`, `/outputs`, `/equalizer`, and `/settings`.
- **Single-source output sync (`stores/stream.js`)**: Top **Outputs** page and bottom-right output menu share one Pinia store, `AudioContext`, persisted volume (`localStorage`), and `BroadcastChannel` tab lock to prevent overlapping browser audio.

---

## Core Features

### 1. Adaptive Browser Streaming & Track Quality Badges
- **Three HTTP streaming endpoints (`src/httpd_streaming.c`, `src/outputs/streaming.c`)**:
  - `GET /stream.opus` — **192 kbps Ogg Opus** (`audio/ogg`, `48 kHz`, `16-bit`, stereo) with automatic container header replay for every connecting client and low-latency page flushing (`page_duration = 40ms`).
  - `GET /stream.mp3` — **320 kbps MP3** (`audio/mpeg`, upgraded from 128 kbps default) with optional ICY metadata.
  - `GET /stream.flac` — **Lossless FLAC** (`audio/flac`, `44.1 kHz`, `16-bit`, stereo).
- **Web Settings Quality Switch (`/settings/webinterface`)**:
  - **Lossy (default)**: Streams `192k Opus` on Chromium/Firefox/Android/Windows; automatically falls back to `320k MP3` on Apple devices (iOS/iPadOS/macOS Safari) or browsers without Ogg Opus playback support.
  - **Lossless**: Streams raw `FLAC` (`/stream.flac`), automatically falling back to `320k MP3` if unsupported.
- **Live Player Stream Spec Badge (`/player`)**: Automatically reflects the real-time effective output format, sample rate, and measured bitrate (e.g. `OPUS · 48kHz · 201kbps` or `MP3 · 44.1kHz · 320kbps` when streaming over HTTP, or `FLAC · 44.1kHz · 853kbps` for lossless FLAC / AirPlay playback) via `GET /api/streaming`.
- **Non-FLAC Smart Metadata, Artwork & Lyrics Parsing (`src/library/filescanner_ffmpeg.c`, `src/artwork.c`, `src/lyrics_helper.c`)**:
  - Recognizes `M4A` (AAC/ALAC), `MP3/MP2`, `OGG`, `Opus`, `WAV`, `APE`, `WavPack`, `TTA`, `DSD`, `AIFF`, and `WMA`; reads ID3v2/Vorbis tags on WAV/APE/Opus as well.
  - Automatically extracts clean `Artist` and `Title` from filenames (`Artist - Title`, `歌手-歌名`, `A _ B - Title`, stripping extensions, trailing dots, `_H`/`_L`/`_SQ`/`_HQ`/`_hires`/`_mmm`, and `【...】` tags) whenever non-FLAC tracks lack embedded tags, eliminating `Unknown artist` entries in `/artists`.
  - Falls back to stripped-suffix local covers, NetEase Cloud Music (`music.163.com`), and iTunes Search artwork when non-FLAC single tracks have no embedded image or album tag.

### 2. Custom Songlists (`自定义歌单`)
Persistent custom songlists stored in `/var/cache/owntone/songlists.json` (`src/songlists_helper.c`), keyed by track `path` so lists survive library rescans or SQLite rebuilds:
- Create, rename, delete, and reorder tracks with drag-and-drop.
- Add single tracks, entire directories from `/files`, or save the current play queue (deduplicated).
- Play sequentially or shuffled via native `library:songlist:<id>` queue items.

### 3. QQ-Music-Style Smart Queue, Artists & Quick Controls
- **Non-destructive Insert Mode (default)**: Clicking any track inserts and plays it immediately after the current song without wiping the active queue; when the queue is empty, it auto-loads the full list context.
- **Play Next**: One-tap queue insertion right after the current track.
- **Unbiased Full-Coverage Shuffle (`src/rng.c`, `src/db.c`)**: Uniform rejection sampling and full-queue `queue_reshuffle(item_id)` ensure every remaining track is covered in each shuffle cycle.
- **Artists Directory (`/artists` & `/artists/:id`)**: Name autocomplete filter, `All / A–Z / #` index bar with Chinese Pinyin grouping, circular artist artwork grid, and aggregated solo + collaboration track pages.
- **Quick Track Switching**: Swipe left/right on mobile mini player or press `←` / `→` arrow keys on desktop.
- **Enhanced Search**: Searches title, artist, album, and filename (`fname`), plus `query:` smart expressions.

### 4. Five-Tier Lyrics Engine & Immersive Lyrics UI (`src/lyrics_helper.c`)
Resolves lyrics in priority order without altering your music files:
1. Custom user-saved lyrics (`/var/cache/owntone/lyrics/custom_<track_id>.lrc`)
2. Local `.lrc` / `.LRC` files (alongside audio or under `lyrics/` / `lrc/` subdirectories, with suffix normalization)
3. Embedded FFmpeg metadata tags (`lyrics`, `unsyncedlyrics`, `syncedlyrics`)
4. Cached online lyrics (`/var/cache/owntone/lyrics/auto_<track_id>.lrc`)
5. Automatic online matching (`?online=1` via NetEase Cloud Music with bilingual `tlyric` support and LRCLIB fallback)

- Full **UTF-8 / UTF-16 / GBK / GB18030** decoding (`lyrics_base64` -> `TextDecoder` fallback).
- Split cover + synced lyrics view, one-click fullscreen lyrics mode, `±0.5s` timing offset calibration, inline LRC editor/importer, and persistent bottom mini bar single-line lyrics.

### 5. 10-Band Graphic Equalizer & DSP Effects (`src/equalizer.c`)
Processes server-side PCM audio in real time across AirPlay 1/2 speakers and browser HTTP streams (16/24/32-bit PCM, TDF-II filters, soft-knee limiter, zero-cost bypass when disabled):
- **10-Band EQ (31 Hz – 16 kHz, `±12 dB`)** + `±12 dB` preamp + 11 presets (`Off`, `Pop`, `Dance`, `Blues`, `Classical`, `Jazz`, `Ballad`, `Electronic`, `Rock`, `Country`, `Vocal`, `Custom`). Double-click any slider to reset to `0`.
- **6 DSP Effects**: `Clarity`, `Bass Boost`, `Reverb`, `Dynamic Boost`, `Surround`, and `Balance`.
- Persisted in `/var/cache/owntone/equalizer.json`.

---

## Extended JSON API

| Area | Endpoint | Notes |
| :--- | :--- | :--- |
| **HTTP Streams** | `GET /stream.opus`<br>`GET /stream.mp3`<br>`GET /stream.flac`<br>`GET /api/streaming` | Live transcoded/lossless HTTP audio streams and real-time encoder bitrate/sample-rate stats |
| **Track Codec Metadata** | `GET /api/library/tracks/:id` | Includes `codectype` (`alac`/`mp4a`/`wmal`/etc.) and `bits_per_sample` |
| **Lyrics** | `GET /api/library/tracks/:id/lyrics[?online=1]`<br>`POST /api/library/tracks/:id/lyrics` | Returns `source`, `lyrics`, `lyrics_base64`, `matched_path`; saves or clears custom lyrics |
| **Songlists** | `GET /api/songlists`, `POST /api/songlists`<br>`GET/PUT/DELETE /api/songlists/:id`<br>`POST /api/songlists/:id/tracks`<br>`POST /api/songlists/:id/tracks/remove` | Manage custom songlists and member tracks |
| **Equalizer** | `GET /api/equalizer`<br>`PUT /api/equalizer` | Read/update EQ gains, presets, and 6 DSP controls immediately |

---

## Build & Docker Deployment

### Frontend Build
```bash
cd web-src
npm install
npm run lint
npm run build
```
Outputs production assets to `../htdocs` and injects cache-busting query strings into `htdocs/index.html`.

### Docker Image (`Dockerfile.n1`, Alpine Linux / x86_64 & aarch64)
```bash
docker build --network=host -f Dockerfile.n1 -t owntone-pro:latest .
```
To build on top of an existing local image tag, pass `--build-arg BASE_IMAGE=<your-base-image>`.

### Run Container
```bash
chown -R root:root /path/to/owntone/cache
chmod -R 777 /path/to/owntone/cache
docker run -d --name=owntone \
  --dns=127.0.0.1 \
  -e TZ=Asia/Shanghai \
  --network=host \
  --privileged \
  -e UID=0 \
  -e GID=0 \
  -v /sys/fs/cgroup:/sys/fs/cgroup:ro \
  -v /path/to/owntone/etc:/etc/owntone \
  -v /path/to/music:/srv/media \
  -v /path/to/owntone/cache:/var/cache/owntone \
  -v /mnt:/mnt:rslave \
  --restart always \
  owntone-pro:latest
```
Open `http://<your-server-ip>:3689` in your browser.

---

## Upstream & License
- Upstream project: [OwnTone Documentation](https://owntone.github.io/owntone-server/)
- License: GNU General Public License v2.0 (see [COPYING](COPYING))

---

## Author

- Personal Site: [https://git2lains.github.io/personal-site](https://git2lains.github.io/personal-site)
