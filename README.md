# OwnTone-Pro

**OwnTone-Pro** is a streamlined, high-efficiency fork of [OwnTone](https://owntone.github.io/owntone-server/) (`29.4`) purpose-built for **lossless AirPlay 1/2 (RAOP ALAC) network audio streaming** with modern **QQ-Music-style playback queue ergonomics**, **Custom Songlists**, and a **multi-tier real-time LRC lyrics engine**.

---

## ✨ What's New in OwnTone-Pro

### 1. Lean & Focused Architecture
Unused legacy subsystems have been stripped out from both the C daemon and the Vue 3 web client (reducing the compiled `owntone` binary from **5.4 MB to 1.0 MB** and significantly shrinking the frontend bundle):
- **Compiled out of C backend**: Spotify (`librespot-c`), Chromecast, MPD, Last.fm, ALSA / PulseAudio / PipeWire local audio sinks, RSS podcast scanner, iTunes XML scanner, `.smartpl` / `.m3u` disk scanners, and podcast/audiobook classification.
- **Removed from Vue 3 UI**: Spotify integration, Podcasts, Audiobooks, Internet Radio streams, metadata-based browsing (Albums / Artists / Composers / Genres), and legacy `.m3u` / Smart Playlists.
- **Core Navigation**: Streamlined directly to **Files (`/files`)**, **Songlists (`/songlists`)**, **Search (`/search`)**, **Queue (`/queue`)**, **Now Playing (`/player`)**, **Outputs (`/outputs`)**, and **Settings (`/settings`)**.
- **Uncompromised AirPlay Pipeline**: Retains full AirPlay 1/2 (RAOP lossless ALAC), Avahi mDNS discovery, FFmpeg decoding, WebSockets, JSON API, Artwork, and DAAP/DACP compatibility.

### 2. Custom Songlists (`自定义歌单`)
Persistent custom songlists stored in `/var/cache/owntone/songlists.json` (`src/songlists_helper.c`), keyed by track file `path` so songlists survive SQLite media database rebuilds or rescans:
- **Create, Rename & Delete**: Manage personal songlists with optional descriptions and auto-derived cover art.
- **Add From Anywhere**: Add individual tracks (`+` on any track row or Now Playing / Queue / Track modals), save entire directories from the Files browser, or save the entire current playback queue with duplicate prevention.
- **Reorder & Remove**: Edit track order with drag-and-drop or remove individual tracks inline.
- **Flexible Playback**: Play All sequentially, Shuffle Play, or click individual tracks in Insert/Replace mode via native queue URI `library:songlist:<id>`.

### 3. QQ-Music-Style Smart Playback Queue
- **Non-Destructive Single-Track Insert (Default)**: Clicking a track in Files, Songlists, or Search **inserts it immediately after the currently playing track and plays it**, preserving the rest of your existing queue so playback continues through your original list afterward.
- **Smart Auto-Context When Queue Is Empty**: Clicking a track when the queue is empty automatically loads the current list/folder/songlist and starts playing from the selected track.
- **Play Next Action**: Every track row includes a quick one-tap button to queue the song as the next track without interrupting playback.
- **Enhanced Track Search**: Searches across track title, artist, album, and filename (`fname`), in addition to `query:` smart expressions.

### 4. Five-Tier Lyrics Engine & Real-Time Lyrics UI
Reserves full compatibility with embedded audio tags while adding comprehensive external and online lyrics resolution (`src/lyrics_helper.c`):

1. **Custom Lyrics (`custom_<track_id>.lrc`)**: User-uploaded or edited lyrics saved in `/var/cache/owntone/lyrics/`.
2. **Local External `.lrc` Files**: Automatically matches `.lrc` / `.LRC` files alongside the audio file or inside `lyrics/` / `lrc/` subdirectories, with case-insensitive matching and normalized suffix stripping (e.g. `_hires`, `_mmm`, `-1`).
3. **Embedded Audio Metadata**: Reads `lyrics`, `unsyncedlyrics`, and `syncedlyrics` tags via FFmpeg.
4. **Cached Online Lyrics (`auto_<track_id>.lrc`)**: Previously matched cloud lyrics cached locally on disk.
5. **Automatic Online Matching (`?online=1`)**: Queries NetEase Cloud Music (including bilingual translation `tlyric` when available) with LRCLIB fallback, automatically caching results locally without modifying your original music directory.

- **UTF-8 / UTF-16 / GBK / GB18030 Support**: Raw `.lrc` bytes are safely Base64-encoded by the C backend (`lyrics_base64`) and decoded on the frontend with strict UTF-8 validation and automatic `GB18030` fallback—eliminating garbled Chinese lyrics on `musl`/Alpine Linux.
- **Responsive Dual-Pane View & Mini Player**: Side-by-side cover + smooth-scrolling lyrics, click-to-seek, `±0.5s` timing calibration, inline LRC editor/importer, and persistent bottom mini bar with live single-line lyric display.

---

### 5. 10-Band Graphic Equalizer (`均衡器`)
A server-side equalizer (`src/equalizer.c`) is applied to the player's PCM right before it reaches the outputs, so **AirPlay speakers and the browser HTTP stream share one EQ** and changes are heard live (no track restart):
- 10 peaking bands (31 Hz - 16 kHz, ±12 dB) plus a ±12 dB preamp, with presets (Pop, Dance, Blues, Classical, Jazz, Ballad, Electronic, Rock, Country, Vocal, Custom). Double-click a band to zero it.
- Settings persist in `/var/cache/owntone/equalizer.json`; the bypass path is zero-cost when disabled.
- New **Equalizer** entry in the top navigation (`/equalizer`).

### 6. Unified Output Controls
The browser HTTP stream now has a single shared state (`stores/stream.js`): the top **Outputs** page and the bottom-right player menu stay in sync, and starting the stream always stops any previous one, so the sound can no longer be doubled.
---

## 🔌 Extended JSON API

### Lyrics Endpoints
- **`GET /api/library/tracks/:id/lyrics[?online=1]`**: Resolves lyrics across the 5-tier pipeline and returns `source`, `lyrics` (UTF-8), `lyrics_base64`, and `matched_path`.
- **`POST /api/library/tracks/:id/lyrics`**: Body `{ "lyrics": "..." }` saves custom lyrics (or clears custom/cached lyrics when empty).

### Custom Songlists Endpoints
- **`GET /api/songlists`**: Lists all custom songlists with `track_count`, `uri` (`library:songlist:<id>`), and `artwork_url`.
- **`POST /api/songlists`**: Creates a songlist (`{ "name": "...", "description": "..." }`); optionally accepts `track_ids`, `paths`, `directory`, or `from_queue: true` to populate tracks immediately.
- **`GET /api/songlists/:id`**: Returns songlist metadata and resolved `tracks.items[]`.
- **`PUT /api/songlists/:id`**: Updates `name`, `description`, and/or reordered `paths[]`.
- **`DELETE /api/songlists/:id`**: Deletes a songlist.
- **`POST /api/songlists/:id/tracks`**: Appends deduplicated tracks from `track_ids[]`, `paths[]`, `directory`, or `from_queue: true`.
- **`POST /api/songlists/:id/tracks/remove`**: Removes tracks matching `path` or `paths[]`.

---

### Equalizer Endpoints
- `GET /api/equalizer` - `{ enabled, preamp, bands: [10 dB values], frequencies: [10 Hz values] }`
- `PUT /api/equalizer` - body accepts any of `enabled`, `preamp`, `bands` (array of 10); persisted immediately.
---

## 🛠️ Build & Docker Deployment

### Frontend Development & Production Build
```bash
cd web-src
npm install
npm run lint
npm run build
```
Built assets are output to `../htdocs` with automatic cache-busting query strings (`?v=...`) injected into `htdocs/index.html`.

### Multi-Stage Docker Build (Alpine Linux / x86_64 & aarch64)
`Dockerfile.n1` builds on top of an OwnTone Alpine base image while preserving OpenRC, Avahi, D-Bus, and AirPlay 1/2 compatibility:

```bash
docker build --network=host -f Dockerfile.n1 -t owntone-pro:latest .
```

*(To build against a pinned local image tag, pass `--build-arg BASE_IMAGE=<your-base-image>`.)*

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

## 📚 Upstream & License
- Upstream documentation: [OwnTone Documentation](https://owntone.github.io/owntone-server/)
- License: GNU General Public License v2.0 (see [COPYING](COPYING))
