import api from '@/api'

const BASE_URL = './api/library'
const SEARCH_URL = './api/search'

export default {
  files(directory) {
    return api.get(`${BASE_URL}/files`, { params: { directory } })
  },
  rescan(scan_kind) {
    return api.put('./api/rescan', null, { params: { scan_kind } })
  },
  saveTrackLyrics(id, lyrics) {
    return api.post(`${BASE_URL}/tracks/${id}/lyrics`, { lyrics })
  },
  search(params) {
    return api.get(SEARCH_URL, { params })
  },
  state() {
    return api.get(BASE_URL)
  },
  track(id) {
    return api.get(`${BASE_URL}/tracks/${id}`)
  },
  trackLyrics(id, online = false) {
    const params = {}
    if (online) {
      params.online = '1'
    }
    return api.get(`${BASE_URL}/tracks/${id}/lyrics`, { params })
  },
  update(scan_kind) {
    return api.put('./api/update', null, { params: { scan_kind } })
  },
  updateTrack(id, attributes = {}) {
    return api.put(`${BASE_URL}/tracks/${id}`, null, { params: attributes })
  }
}
