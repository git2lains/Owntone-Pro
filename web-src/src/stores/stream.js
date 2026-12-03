import { defineStore } from 'pinia'
import audio from '@/lib/Audio'

// Single source of truth for the browser HTTP stream, shared by every control
// (top "Outputs" page, bottom-right player menu) so they stay in sync and only
// one stream can ever be playing.
export const useStreamStore = defineStore('StreamStore', {
  actions: {
    applyVolume() {
      audio.setVolume(this.volume / 100)
    },
    start() {
      this.loading = true
      this.playing = false
      audio.play('/stream.mp3')
      this.applyVolume()
      const element = audio.audio
      if (!element) {
        this.loading = false
        return
      }
      const isCurrent = () => audio.audio === element
      element.addEventListener('waiting', () => {
        if (isCurrent()) {
          this.playing = false
          this.loading = true
        }
      })
      element.addEventListener('playing', () => {
        if (isCurrent()) {
          this.playing = true
          this.loading = false
        }
      })
      element.addEventListener('ended', () => {
        if (isCurrent()) {
          this.playing = false
          this.loading = false
        }
      })
      element.addEventListener('error', () => {
        if (isCurrent()) {
          this.stop()
        }
      })
    },
    stop() {
      audio.stop()
      this.playing = false
      this.loading = false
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