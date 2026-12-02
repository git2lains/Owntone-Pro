import api from '@/api'

const BASE_URL = './api/songlists'

export default {
  addTracks(id, payload) {
    return api.post(`${BASE_URL}/${id}/tracks`, payload)
  },
  create(payload) {
    return api.post(BASE_URL, payload)
  },
  get(id) {
    return api.get(`${BASE_URL}/${id}`)
  },
  list() {
    return api.get(BASE_URL)
  },
  remove(id) {
    return api.delete(`${BASE_URL}/${id}`)
  },
  removeTracks(id, payload) {
    return api.post(`${BASE_URL}/${id}/tracks/remove`, payload)
  },
  update(id, payload) {
    return api.put(`${BASE_URL}/${id}`, payload)
  }
}
