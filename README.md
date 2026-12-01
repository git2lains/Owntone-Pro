# OwnTone-Pro

**OwnTone-Pro** is an enhanced build of [OwnTone](https://owntone.github.io/owntone-server/) (`29.4`) designed for lossless network audio streaming (AirPlay 1/2 ALAC, Chromecast, DAAP, MPD, Spotify) with modern **QQ-Music-style playback queue ergonomics** and a **multi-tier real-time LRC lyrics engine**.

---

## ✨ What's New in OwnTone-Pro

### 1. QQ-Music-Style Smart Playback Queue
- **Non-Destructive Single-Track Insert (Default)**: Clicking a track in any list (Files, Albums, Artists, Playlists, Search) **inserts it immediately after the currently playing track and plays it**, preserving the rest of your existing queue so playback continues through your original list afterward.
- **Smart Auto-Context When Queue Is Empty**: Clicking a track when the queue is empty automatically loads the current list/folder and starts playing from the selected track.
- **Play Next (`+`) Action**: Every track row includes a quick one-tap button to queue the song as the next track without interrupting the current song.
- **Flexible Playback Controls**: Toggle between **Insert Mode** and **Replace Mode** directly from the Files page or Web Interface Settings; includes **Play All**, **Shuffle**, and **Locate Current Track** (auto-scrolling to the active item in long queues).

### 2. Five-Tier Lyrics Engine & Zero-Garble Encoding Support
Reserves full compatibility with embedded audio tags while adding comprehensive external and online lyrics resolution (`src/lyrics_helper.c`):

1. **Custom Lyrics (`custom_<track_id>.lrc`)**: User-uploaded or edited lyrics saved in `/var/cache/owntone/lyrics/`.
2. **Local External `.lrc` Files**: Automatically matches `.lrc` / `.LRC` files alongside the audio file or inside `lyrics/` / `lrc/` subdirectories, with case-insensitive matching and normalized suffix stripping (e.g. `_hires`, `_mmm`, `-1`).
3. **Embedded Audio Metadata**: Reads `lyrics`, `unsyncedlyrics`, and `syncedlyrics` tags via FFmpeg.
4. **Cached Online Lyrics (`auto_<track_id>.lrc`)**: Previously matched cloud lyrics cached locally on disk.
5. **Automatic Online Matching (`?online=1`)**: Queries NetEase Cloud Music (including bilingual translation `tlyric` when available) with LRCLIB fallback, automatically caching results locally without modifying your original music directory.

- **UTF-8 / UTF-16 / GBK / GB18030 Support**: Raw `.lrc` bytes are safely Base64-encoded by the C backend (`lyrics_base64`) and decoded on the frontend with strict UTF-8 validation and automatic `GB18030` fallback—eliminating garbled Chinese lyrics on `musl`/Alpine Linux.

### 3. Immersive Real-Time Lyrics UI & Mini Player
- **Responsive Dual-Pane Now Playing View**: Side-by-side cover art + full-height smooth-scrolling lyrics on desktop/tablet, with one-tap Cover/Lyrics switching on mobile.
- **Smooth High-Precision Sync & Click-to-Seek**: Millisecond-accurate progress interpolation removes 1-second timer jitter; click any timed lyric line to seek playback directly to that position.
- **Bilingual Display & Timing Calibration**: Automatically merges same-timestamp translation lines and provides per-track `±0.5s` offset adjustment (ideal for compensating AirPlay speaker buffering).
- **Web LRC Editor & File Import**: Edit lyrics directly in the browser or import local `.lrc` files (UTF-8 & GBK supported) without SSH/file-server access.
- **Persistent Bottom Mini Bar**: Displays top progress bar, cover thumbnail, live synced single-line lyric, playback controls, and queue count badge.

---

## 🔌 New Lyrics JSON API

### `GET /api/library/tracks/:id/lyrics`
Resolves lyrics for track `:id` across the 5-tier pipeline.

- **Query Parameters**:
  - `online=1` (optional): Enable online fallback lookup (NetEase / LRCLIB) and cache result if no local/embedded lyrics exist.
- **Response (`200 OK`)**:
  ```json
  {
    "track_id": 616,
    "source": "lrc",
    "lyrics": "...",
    "lyrics_base64": "...",
    "matched_path": "/srv/media/..."
  }
  ```
  - `source`: `"custom" | "lrc" | "embedded" | "cached" | "online" | "none"`
  - `lyrics`: Present when raw bytes are valid UTF-8.
  - `lyrics_base64`: Raw bytes encoded in Base64 (allows lossless frontend decoding for GBK/GB18030/UTF-16 files).

### `POST /api/library/tracks/:id/lyrics`
Save or clear custom lyrics for track `:id`.

- **Request Body**:
  ```json
  { "lyrics": "[00:12.34] Custom lyric line..." }
  ```
  *(Sending an empty string `""` clears both custom and auto-cached lyrics for that track.)*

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
`Dockerfile.n1` builds directly on top of the official `docker.io/owntone/owntone:latest` runtime image, preserving OpenRC, Avahi, D-Bus, and AirPlay 1/2 compatibility:

```bash
docker build --network=host -f Dockerfile.n1 -t owntone-pro:latest .
```

*(To build against a pinned local image tag, pass `--build-arg BASE_IMAGE=<your-base-image>`.)*

### Run Container
```bash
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
