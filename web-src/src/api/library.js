import api from '@/api'
import { matchesArtistName } from '@/lib/ArtistIndex'

const BASE_URL = './api/library'
const SEARCH_URL = './api/search'

const escapeSmartplString = (value) =>
  String(value || '')
    .replace(/\\/gu, '\\\\')
    .replace(/"/gu, '\\"')

const mergeUniqueTracks = (primary = [], extra = []) => {
  const seen = new Set()
  const merged = []
  for (const item of [...primary, ...extra]) {
    if (item && !seen.has(item.id)) {
      seen.add(item.id)
      merged.push(item)
    }
  }
  return merged
}

const fetchCollabTracks = async (artistName, primaryTracks) => {
  const safeName = escapeSmartplString(artistName)
  const collabData = await api.get(SEARCH_URL, {
    params: { expression: `artist includes "${safeName}"`, type: 'tracks' }
  })
  const collabItems = (collabData.tracks?.items || []).filter((track) =>
    matchesArtistName(track.artist, artistName)
  )
  const items = mergeUniqueTracks(primaryTracks.items, collabItems)
  return { ...primaryTracks, items, total: items.length }
}

export default {
  artist(id) {
    return api.get(`${BASE_URL}/artists/${id}`)
  },
  async artistTracks(artistId, artistName = '') {
    const primaryData = await api.get(SEARCH_URL, {
      params: { expression: `songartistid is "${artistId}"`, type: 'tracks' }
    })
    if (!artistName || artistName === 'Unknown artist') {
      return primaryData.tracks
    }
    try {
      return await fetchCollabTracks(artistName, primaryData.tracks || {})
    } catch {
      return primaryData.tracks
    }
  },
  artists(media_kind = 'music') {
    return api.get(`${BASE_URL}/artists`, { params: { media_kind } })
  },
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
