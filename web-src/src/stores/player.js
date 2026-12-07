import {
  decodeLyricsBytes,
  findActiveVerseIndex,
  parseLrc
} from '@/lib/LyricsParser'
import { defineStore } from 'pinia'
import library from '@/api/library'
import player from '@/api/player'
import { useQueueStore } from '@/stores/queue'
import { useUIStore } from '@/stores/ui'

const STORAGE_SHOW_LYRICS = 'owntone_pro_show_lyrics'
const STORAGE_OFFSET_PREFIX = 'owntone_pro_lyrics_offset_'
const trackDetailsCache = new Map()
let detailsRequestSeq = 0
let lyricsRequestSeq = 0

const readShowLyrics = () => {
  try {
    const val = window.localStorage.getItem(STORAGE_SHOW_LYRICS)
    if (val === null) {
      return true
    }
    return val === 'true'
  } catch {
    return true
  }
}

const readTrackOffset = (trackId) => {
  if (!trackId) {
    return 0
  }
  try {
    return (
      Number(window.localStorage.getItem(`${STORAGE_OFFSET_PREFIX}${trackId}`)) ||
      0
    )
  } catch {
    return 0
  }
}

const writeTrackOffset = (trackId, offsetMs) => {
  if (!trackId) {
    return
  }
  try {
    window.localStorage.setItem(
      `${STORAGE_OFFSET_PREFIX}${trackId}`,
      String(offsetMs)
    )
  } catch {
    // Ignore storage errors
  }
}

const fetchTrackLyricsData = async (trackId, forceOnline) => {
  let res = await library.trackLyrics(trackId, forceOnline)
  if (!forceOnline && (res.source || 'none') === 'none' && useUIStore().autoOnlineLyrics) {
    res = await library.trackLyrics(trackId, true)
  }
  return {
    content: decodeLyricsBytes(res.lyrics_base64, res.lyrics),
    matchedPath: res.matched_path || '',
    source: res.source || 'none'
  }
}

const applyLyricsState = (store, result) => {
  store.lyricsContent = result.content
  store.lyricsSource = result.source
  store.lyricsMatchedPath = result.matchedPath
}

const beginLyricsLoad = (store, trackId) => {
  store.lyricsTrackId = trackId
  store.lyricsOffsetMs = readTrackOffset(trackId)
  store.lyricsContent = ''
  store.lyricsSource = 'none'
  store.lyricsMatchedPath = ''
  store.lyricsLoading = true
}

const executeLyricsLoad = async (store, trackId, forceOnline) => {
  lyricsRequestSeq += 1
  const seq = lyricsRequestSeq
  try {
    const result = await fetchTrackLyricsData(trackId, forceOnline)
    if (seq === lyricsRequestSeq && store.lyricsTrackId === trackId) {
      applyLyricsState(store, result)
    }
  } catch {
    if (seq === lyricsRequestSeq && store.lyricsTrackId === trackId) {
      applyLyricsState(store, { content: '', matchedPath: '', source: 'none' })
    }
  } finally {
    if (seq === lyricsRequestSeq && store.lyricsTrackId === trackId) {
      store.lyricsLoading = false
    }
  }
}

const executeTrackDetailsLoad = async (store, trackId) => {
  detailsRequestSeq += 1
  const seq = detailsRequestSeq
  try {
    const data = await library.track(trackId)
    trackDetailsCache.set(trackId, data)
    if (seq === detailsRequestSeq && store.trackDetailsId === trackId) {
      store.trackDetails = data
    }
  } catch {
    if (seq === detailsRequestSeq && store.trackDetailsId === trackId) {
      store.trackDetails = {}
    }
  }
}

const syncTrackDetails = async (store, trackId) => {
  if (!trackId) {
    store.resetTrackDetails()
    return
  }
  if (trackId !== store.trackDetailsId) {
    await store.loadTrackDetails(trackId)
  }
}

const syncTrackLyrics = async (store) => {
  const queueStore = useQueueStore()
  if (store.item_id > 0 && !queueStore.current?.id) {
    await queueStore.initialise()
  }
  const trackId = queueStore.current?.track_id || 0
  syncTrackDetails(store, trackId)
  if (trackId && trackId !== store.lyricsTrackId) {
    await store.loadLyrics(trackId, false)
  } else if (!trackId && store.lyricsTrackId) {
    store.resetLyricsState()
  }
}

export const usePlayerStore = defineStore('PlayerStore', {
  actions: {
    adjustLyricsOffset(deltaMs) {
      this.setLyricsOffset(this.lyricsOffsetMs + deltaMs)
    },
    async initialise() {
      const data = await player.state()
      const syncedAt = performance.now()

      this.$patch({
        consume: data.consume,
        item_id: data.item_id,
        item_length_ms: data.item_length_ms,
        item_progress_ms: data.item_progress_ms,
        progressSyncAt: syncedAt,
        repeat: data.repeat,
        serverProgressMs: data.item_progress_ms,
        shuffle: data.shuffle,
        state: data.state,
        volume: data.volume
      })

      await syncTrackLyrics(this)
    },
    async loadLyrics(trackId, forceOnline = false) {
      if (!trackId) {
        this.resetLyricsState()
        return
      }
      beginLyricsLoad(this, trackId)
      await executeLyricsLoad(this, trackId, forceOnline)
    },
    async loadTrackDetails(trackId) {
      if (!trackId) {
        this.resetTrackDetails()
        return
      }
      this.trackDetailsId = trackId
      if (trackDetailsCache.has(trackId)) {
        this.trackDetails = trackDetailsCache.get(trackId)
        return
      }
      await executeTrackDetailsLoad(this, trackId)
    },
    resetLyricsState() {
      this.lyricsContent = ''
      this.lyricsLoading = false
      this.lyricsMatchedPath = ''
      this.lyricsOffsetMs = 0
      this.lyricsSource = 'none'
      this.lyricsTrackId = 0
    },
    resetTrackDetails() {
      this.trackDetails = {}
      this.trackDetailsId = 0
    },
    async saveCustomLyrics(trackId, content) {
      if (!trackId) {
        return
      }
      await library.saveTrackLyrics(trackId, content)
      await this.loadLyrics(trackId, false)
    },
    setLyricsOffset(offsetMs) {
      this.lyricsOffsetMs = offsetMs
      writeTrackOffset(this.lyricsTrackId, offsetMs)
    },
    setProgressOptimistic(progressMs) {
      this.item_progress_ms = progressMs
      this.serverProgressMs = progressMs
      this.progressSyncAt = performance.now()
    },
    toggleShowLyrics() {
      this.showLyrics = !this.showLyrics
      try {
        window.localStorage.setItem(
          STORAGE_SHOW_LYRICS,
          String(this.showLyrics)
        )
      } catch {
        // Ignore storage errors
      }
    }
  },
  getters: {
    currentLyricLine() {
      const parsed = this.parsedLyrics
      if (!parsed.synchronised || parsed.verses.length === 0) {
        return ''
      }
      let nowMs = this.serverProgressMs
      if (this.isPlaying) {
        nowMs = this.serverProgressMs + (performance.now() - this.progressSyncAt)
      }
      const idx = findActiveVerseIndex(parsed.verses, nowMs)
      if (idx < 0) {
        return ''
      }
      return parsed.verses[idx]?.text || ''
    },
    isMuted: (state) => state.volume === 0,
    isPlaying: (state) => state.state === 'play',
    isRepeatAll: (state) => state.repeat === 'all',
    isRepeatOff: (state) => state.repeat === 'off',
    isRepeatSingle: (state) => state.repeat === 'single',
    isStopped: (state) => state.state === 'stop',
    parsedLyrics: (state) => parseLrc(state.lyricsContent, state.lyricsOffsetMs)
  },
  state: () => ({
    consume: false,
    item_id: 0,
    item_length_ms: 0,
    item_progress_ms: 0,
    lyricsContent: '',
    lyricsLoading: false,
    lyricsMatchedPath: '',
    lyricsOffsetMs: 0,
    lyricsSource: 'none',
    lyricsTrackId: 0,
    progressSyncAt: 0,
    repeat: 'off',
    serverProgressMs: 0,
    showLyrics: readShowLyrics(),
    shuffle: false,
    state: 'stop',
    trackDetails: {},
    trackDetailsId: 0,
    volume: 0
  })
})
