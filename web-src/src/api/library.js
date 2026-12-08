import { matchesArtistTrack, normalizeArtistName } from '@/lib/ArtistIndex'
import api from '@/api'

const BASE_URL = './api/library'
const SEARCH_URL = './api/search'
const ARTISTS_CACHE_TTL_MS = 30000

let artistsCache = { data: null, expiresAt: 0, mediaKind: '', pending: null }

const clearArtistsCache = () => {
  artistsCache = { data: null, expiresAt: 0, mediaKind: '', pending: null }
}

const escapeSmartplString = (value) =>
  String(value || '')
    .replace(/\\/gu, '\\\\')
    .replace(/"/gu, '\\"')

const mergeUniqueTracks = (lists) => {
  const seen = new Set()
  const merged = []
  for (const list of lists) {
    for (const item of list) {
      if (item && !seen.has(item.id)) {
        seen.add(item.id)
        merged.push(item)
      }
    }
  }
  return merged
}

const collectFulfilledTracks = (results) =>
  results
    .filter((res) => res.status === 'fulfilled')
    .flatMap((res) => res.value?.tracks?.items || [])

const fetchExtraArtistTracks = async (targetName, primaryTracks) => {
  const canonical = normalizeArtistName(targetName)
  const safeName = escapeSmartplString(canonical)
  const results = await Promise.allSettled([
    api.get(SEARCH_URL, { params: { query: canonical, type: 'tracks' } }),
    api.get(SEARCH_URL, {
      params: { expression: `artist includes "${safeName}"`, type: 'tracks' }
    })
  ])
  const matched = collectFulfilledTracks(results).filter((track) =>
    matchesArtistTrack(track, canonical)
  )
  const items = mergeUniqueTracks([primaryTracks.items || [], matched])
  return { ...primaryTracks, items, total: items.length }
}

const fetchCachedArtists = (mediaKind, forceRefresh) => {
  const now = Date.now()
  if (
    !forceRefresh &&
    artistsCache.data &&
    artistsCache.mediaKind === mediaKind &&
    now < artistsCache.expiresAt
  ) {
    return Promise.resolve(artistsCache.data)
  }
  if (!forceRefresh && artistsCache.pending && artistsCache.mediaKind === mediaKind) {
    return artistsCache.pending
  }
  const req = api
    .get(`${BASE_URL}/artists`, { params: { media_kind: mediaKind } })
    .then((data) => {
      artistsCache = {
        data,
        expiresAt: Date.now() + ARTISTS_CACHE_TTL_MS,
        mediaKind,
        pending: null
      }
      return data
    })
    .catch((err) => {
      clearArtistsCache()
      throw err
    })
  artistsCache = { ...artistsCache, mediaKind, pending: req }
  return req
}

export default {
  artist(id) {
    return api.get(`${BASE_URL}/artists/${id}`)
  },
  async artistTracks(artistId, artistName = '') {
    const primaryData = await api.get(SEARCH_URL, {
      params: { expression: `songartistid is "${artistId}"`, type: 'tracks' }
    })
    const primary = primaryData.tracks || { items: [], total: 0 }
    if (!artistName || artistName === 'Unknown artist') {
      return primary
    }
    try {
      return await fetchExtraArtistTracks(artistName, primary)
    } catch {
      return primary
    }
  },
  artists(media_kind = 'music', forceRefresh = false) {
    return fetchCachedArtists(media_kind, forceRefresh)
  },
  files(directory) {
    return api.get(`${BASE_URL}/files`, { params: { directory } })
  },
  rescan(scan_kind) {
    clearArtistsCache()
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
    clearArtistsCache()
    return api.put('./api/update', null, { params: { scan_kind } })
  },
  updateTrack(id, attributes = {}) {
    clearArtistsCache()
    return api.put(`${BASE_URL}/tracks/${id}`, null, { params: attributes })
  }
}
