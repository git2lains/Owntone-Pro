import audio from '@/lib/Audio'
import { defineStore } from 'pinia'
import outputsApi from '@/api/outputs'
import { resolveStreamSpec } from '@/lib/AudioQuality'
import { useUIStore } from '@/stores/ui'

const STORAGE_STREAM_VOLUME = 'owntone_pro_stream_volume'
const DEFAULT_VOLUME = 30
const TAB_ID = Math.random().toString(36).slice(2)

const readSavedVolume = () => {
  try {
    const raw = window.localStorage.getItem(STORAGE_STREAM_VOLUME)
    if (raw === null) {
      return DEFAULT_VOLUME
    }
    const parsed = Number(raw)
    if (Number.isFinite(parsed) && parsed >= 0 && parsed <= 100) {
      return parsed
    }
    return DEFAULT_VOLUME
  } catch {
    return DEFAULT_VOLUME
  }
}

const saveVolume = (value) => {
  try {
    window.localStorage.setItem(STORAGE_STREAM_VOLUME, String(value))
  } catch {
    // Ignore storage errors
  }
}

const createChannel = () => {
  if (typeof BroadcastChannel === 'undefined') {
    return null
  }
  return new BroadcastChannel('owntone_pro_stream')
}

const channel = createChannel()

// Single source of truth for the browser HTTP stream, shared by every control
// (top "Outputs" page, bottom-right player menu) and coordinated across tabs.
export const useStreamStore = defineStore('StreamStore', {
  actions: {
    applyVolume() {
      audio.setVolume(this.volume / 100)
    },
    bind(element) {
      const on = (event, handler) =>
        element.addEventListener(event, () => audio.audio === element && handler())
      on('waiting', () => this.setState(false, true))
      on('playing', () => this.setState(true, false))
      on('ended', () => this.setState(false, false))
      on('error', () => this.stop())
    },
    ensureChannelListener() {
      if (!channel || this.listening) {
        return
      }
      this.listening = true
      channel.onmessage = (event) => {
        const msg = event.data
        if (msg?.type === 'start' && msg.tabId !== TAB_ID && (this.playing || this.loading)) {
          this.stop()
        }
      }
    },
    async fetchStats() {
      try {
        const data = await outputsApi.streaming()
        this.liveStreams = data?.streams || []
      } catch {
        // Ignore transient polling errors
      }
    },
    restart() {
      if (!this.playing && !this.loading) {
        return
      }
      this.stop()
      setTimeout(() => this.start(), 80)
    },
    setState(playing, loading) {
      this.playing = playing
      this.loading = loading
    },
    setVolume(value) {
      const clamped = Math.max(0, Math.min(100, Number(value) || 0))
      this.volume = clamped
      saveVolume(clamped)
      this.applyVolume()
    },
    start() {
      const spec = resolveStreamSpec(useUIStore().streamQuality)
      this.activeFormat = spec.format
      this.activeLabel = spec.label
      this.ensureChannelListener()
      channel?.postMessage({ tabId: TAB_ID, type: 'start' })
      this.startUrl(spec.url)
    },
    startUrl(url) {
      this.setState(false, true)
      audio.play(url)
      this.applyVolume()
      if (audio.audio) {
        this.bind(audio.audio)
        setTimeout(() => this.fetchStats(), 350)
      } else {
        this.setState(false, false)
      }
    },
    stop() {
      audio.stop()
      this.liveStreams = []
      this.setState(false, false)
    },
    toggle() {
      if (this.playing || this.loading) {
        this.stop()
      } else {
        this.start()
      }
    }
  },
  state: () => ({
    activeFormat: '',
    activeLabel: '',
    listening: false,
    liveStreams: [],
    loading: false,
    playing: false,
    volume: readSavedVolume()
  })
})
