# OwnTone-Pro

**OwnTone-Pro** is a streamlined, high-efficiency fork of [OwnTone](https://owntone.github.io/owntone-server/) (`29.4`) purpose-built for **lossless AirPlay 1/2 (RAOP ALAC) network audio streaming** with modern **QQ-Music-style playback queue ergonomics**, **Custom Songlists**, and a **multi-tier real-time LRC lyrics engine**.

---

## ✨ What's New in OwnTone-Pro

### 1. Lean & Focused Architecture
Unused legacy subsystems have been stripped out from both the C daemon and the Vue 3 web client (reducing the compiled `owntone` binary from **5.4 MB to 1.0 MB** and significantly shrinking the frontend bundle):
- **Compiled out of C backend**: Spotify (`librespot-c`), Chromecast, MPD, Last.fm, ALSA / PulseAudio / PipeWire local audio sinks, RSS podcast scanner, iTunes XML scanner, `.smartpl` / `.m3u` disk scanners, and podcast/audiobook classification.
- **Removed from Vue 3 UI**: Spotify integration, Podcasts, Audiobooks, Internet Radio streams, legacy metadata browsing (Albums / Composers / Genres), and `.m3u` / Smart Playlists.
- **Core Navigation**: Streamlined directly to **Files (`/files`)**, **Artists (`/artists`)**, **Songlists (`/songlists`)**, **Search (`/search`)**, **Queue (`/queue`)**, **Now Playing (`/player`)**, **Outputs (`/outputs`)**, **Equalizer (`/equalizer`)**, and **Settings (`/settings`)**.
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
- **Responsive Dual-Pane View, Fullscreen Mode & Mini Player**: Side-by-side cover + smooth-scrolling lyrics, one-click fullscreen immersive lyrics toggle (hides the top navbar, expands the lyric viewport/typography, syncs with `Esc` / browser fullscreen), click-to-seek, `±0.5s` timing calibration, inline LRC editor/importer, and persistent bottom mini bar with live single-line lyric display.

---

### 5. 10-Band Graphic Equalizer & DSP Effects (`均衡器`)
A server-side equalizer and audio DSP engine (`src/equalizer.c`) processes the player's PCM output right before it reaches the outputs, so **AirPlay 1/2 speakers and the browser HTTP stream share the same EQ/effects in real time** (using click-free Transposed Direct Form II filters, 16/24/32-bit PCM support, and soft-knee limiting):
- **10-Band Graphic EQ**: 31 Hz – 16 kHz (`±12 dB`) with 11 presets (`Off`, `Pop`, `Dance`, `Blues`, `Classical`, `Jazz`, `Ballad`, `Electronic`, `Rock`, `Country`, `Vocal`, plus `Custom`) and `±12 dB` preamp. Double-click any band or preamp slider to reset it to `0`.
- **6 Audio Enhancement Controls**:
  - **Clarity (`高保真度`, 0–100%)**: High-shelf treble boost (6.5 kHz) with gentle odd-harmonic excitation.
  - **Bass Boost (`超重低音`, 0–100%)**: Low-shelf sub-bass boost (85 Hz).
  - **Reverb (`混响强度`, 0–100%)**: Lightweight stereo Schroeder reverb network (4 parallel combs + 2 all-pass filters).
  - **Dynamic Boost (`动态推进`, 0–100%)**: Envelope-tracked dynamic loudness boost and soft compression.
  - **Surround (`环绕强度`, 0–100%)**: Stereo Mid-Side soundstage widening with energy normalization.
  - **Balance (`声道平衡`, -100 to +100)**: Left/right channel balance (double-click to center).
- Settings persist in `/var/cache/owntone/equalizer.json` (with fallback to `CONFDIR/equalizer.json`); zero-cost bypass when disabled.
- New **Equalizer** entry in the top navigation bar (`/equalizer`).

### 6. Unified Output Controls (`输出同步与防叠音`)
- **Single Shared HTTP Stream State (`stores/stream.js`)**: Both the top **Outputs** page (`/outputs`) and the bottom-right output menu share one Pinia stream store and `AudioContext` instance, keeping play/loading status and volume sliders synchronized (with `localStorage` volume persistence).
- **Zero Audio Doubling**: Starting the browser stream tears down any existing stream and uses `BroadcastChannel` to stop streams in other open tabs.
- **Synced Main Volume Mute**: Fixed mute toggling in `ControlMainVolume.vue` so mute/unmute properly restores the previous volume level across both output panels.

### 7. Artists Directory & Quick Track Switching (`歌手页与快捷切歌`)
- **QQ-Music-Style Artists View (`/artists` & `/artists/:id`)**: Auto-complete artist name search, `All / A–Z / #` index bar with Chinese Pinyin initial grouping, circular artist artwork grid, and dedicated artist track pages that automatically aggregate both solo and collaboration tracks.
- **Quick Track Switching**: Swipe left/right on the bottom mini-player bar (mobile touch) or press `←` / `→` arrow keys (desktop, ignored inside inputs/sliders/modals) to skip to the previous/next track.
- **Unbiased Full-Coverage Shuffle (`src/rng.c` & `src/db.c`)**: Fixed `rng_init` seed clamping, unbiased rejection sampling in `rng_rand_range`, and `queue_reshuffle(item_id)` so reshuffling always includes every remaining track in the queue (regardless of its original `pos`), guaranteeing uniform 100% track coverage per cycle.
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
- **`GET /api/equalizer`**: Returns `{ enabled, preamp, bands: [10], frequencies: [10], clarity, bass_boost, reverb, dynamic_boost, surround, balance }`.
- **`PUT /api/equalizer`**: Accepts any subset of `{ enabled, preamp, bands, clarity, bass_boost, reverb, dynamic_boost, surround, balance }`, applies immediately without resetting active filter state, and persists to disk.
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
