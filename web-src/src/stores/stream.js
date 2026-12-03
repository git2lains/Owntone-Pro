import audio from '@/lib/Audio'
import { defineStore } from 'pinia'

// Single source of truth for the browser HTTP stream, shared by every control
// (top "Outputs" page, bottom-right player menu) so they stay in sync and only
// One stream can ever be playing.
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
    setState(playing, loading) {
      this.playing = playing
      this.loading = loading
    },
    start() {
      this.setState(false, true)
      audio.play('/stream.mp3')
      this.applyVolume()
      if (audio.audio) {
        this.bind(audio.audio)
      } else {
        this.setState(false, false)
      }
    },
    stop() {
      audio.stop()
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
  state: () => ({ loading: false, playing: false, volume: 10 })
})
