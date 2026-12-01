import { defineStore } from 'pinia'
import queue from '@/api/queue'
import { useConfigurationStore } from '@/stores/configuration'
import { usePlayerStore } from '@/stores/player'

export const useQueueStore = defineStore('QueueStore', {
  actions: {
    async initialise() {
      const data = await queue.state()
      this.$patch(data)
      const playerStore = usePlayerStore()
      const trackId = this.current.track_id || 0
      if (trackId && trackId !== playerStore.lyricsTrackId) {
        playerStore.loadLyrics(trackId, false)
      } else if (!trackId && playerStore.lyricsTrackId) {
        playerStore.resetLyricsState()
      }
    }
  },
  getters: {
    current(state) {
      const playerStore = usePlayerStore()
      return state.items.find((item) => item.id === playerStore.item_id) ?? {}
    },
    isEmpty(state) {
      return state.count === 0
    },
    isPauseAllowed() {
      return this.current && this.current.data_kind !== 'pipe'
    },
    isSavingAllowed() {
      const configuration = useConfigurationStore()
      return (
        configuration.allow_modifying_stored_playlists &&
        configuration.default_playlist_directory
      )
    }
  },
  state: () => ({ count: 0, items: [], version: 0 })
})
