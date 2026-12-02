import { defineStore } from 'pinia'
import songlists from '@/api/songlists'

const defaultPayload = () => ({
  directory: '',
  fromQueue: false,
  paths: [],
  title: '',
  trackIds: []
})

const buildTargetBody = (src, base = {}) => {
  const payload = { ...base }
  if (src.trackIds?.length) {
    payload.track_ids = src.trackIds
  }
  if (src.paths?.length) {
    payload.paths = src.paths
  }
  if (src.directory) {
    payload.directory = src.directory
  }
  if (src.fromQueue) {
    payload.from_queue = true
  }
  return payload
}

export const useSonglistsStore = defineStore('SonglistsStore', {
  actions: {
    async addToSonglist(songlistId) {
      const payload = buildTargetBody(this.addModalPayload)
      const res = await songlists.addTracks(songlistId, payload)
      await this.fetchAll()
      this.closeAddModal()
      return res
    },
    closeAddModal() {
      this.addModalOpen = false
      this.addModalPayload = defaultPayload()
    },
    async createAndMaybeAdd(name, description = '') {
      const body = buildTargetBody(this.addModalPayload, { description, name })
      const created = await songlists.create(body)
      await this.fetchAll()
      this.closeAddModal()
      return created
    },
    async fetchAll() {
      this.loading = true
      try {
        const data = await songlists.list()
        this.items = data.items || []
      } finally {
        this.loading = false
      }
    },
    openAddModal(payload = {}) {
      this.addModalPayload = {
        ...defaultPayload(),
        ...payload
      }
      this.addModalOpen = true
      this.fetchAll()
    }
  },
  state: () => ({
    addModalOpen: false,
    addModalPayload: defaultPayload(),
    items: [],
    loading: false
  })
})
