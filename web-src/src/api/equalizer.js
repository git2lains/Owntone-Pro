import api from '@/api'

const BASE_URL = './api/equalizer'

export default {
  get() {
    return api.get(BASE_URL)
  },
  update(settings) {
    return api.put(BASE_URL, settings)
  }
}