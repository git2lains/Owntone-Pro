// Boundary characters in zh-CN pinyin collation order for A-Z (excluding I, U, V)
const PINYIN_BOUNDARIES = [
  ['A', '阿'],
  ['B', '芭'],
  ['C', '擦'],
  ['D', '搭'],
  ['E', '蛾'],
  ['F', '发'],
  ['G', '噶'],
  ['H', '哈'],
  ['J', '击'],
  ['K', '喀'],
  ['L', '拉'],
  ['M', '妈'],
  ['N', '拿'],
  ['O', '哦'],
  ['P', '啪'],
  ['Q', '期'],
  ['R', '然'],
  ['S', '撒'],
  ['T', '塌'],
  ['W', '挖'],
  ['X', '昔'],
  ['Y', '压'],
  ['Z', '匝']
]

const zhCollator = new Intl.Collator('zh-CN')

export const ARTIST_ALPHABET = [
  'ALL',
  'A',
  'B',
  'C',
  'D',
  'E',
  'F',
  'G',
  'H',
  'I',
  'J',
  'K',
  'L',
  'M',
  'N',
  'O',
  'P',
  'Q',
  'R',
  'S',
  'T',
  'U',
  'V',
  'W',
  'X',
  'Y',
  'Z',
  '#'
]

const resolveChineseInitial = (ch) => {
  if (zhCollator.compare(ch, '阿') < 0) {
    return '#'
  }
  let matched = 'Z'
  for (let i = PINYIN_BOUNDARIES.length - 1; i >= 0; i -= 1) {
    const [letter, boundary] = PINYIN_BOUNDARIES[i]
    if (zhCollator.compare(ch, boundary) >= 0) {
      matched = letter
      break
    }
  }
  return matched
}

export const getArtistInitial = (name = '') => {
  const trimmed = String(name).trim()
  if (!trimmed) {
    return '#'
  }
  const ch = trimmed.charAt(0)
  const asciiUpper = ch.toUpperCase()
  if (/^[A-Z]$/u.test(asciiUpper)) {
    return asciiUpper
  }
  if (/^\p{Script=Han}$/u.test(ch)) {
    return resolveChineseInitial(ch)
  }
  return '#'
}

const STAGE_PREFIX_RE =
  /^(?:[A-Za-z0-9]+(?:[._][A-Za-z0-9]+)+[._\s]*|[A-Za-z0-9]{1,8}[._\s]+)(?=[\p{Script=Han}])/u

export const splitArtistNames = (raw = '') =>
  String(raw)
    .split(/\s*(?:[/、,&＆]| _ |feat\.?|ft\.?)\s*/iu)
    .map((part) => part.trim())
    .filter(Boolean)

export const normalizeArtistName = (raw = '') => {
  const trimmed = String(raw || '').trim()
  if (!trimmed || trimmed === 'Unknown artist') {
    return trimmed
  }
  const stripped = trimmed.replace(STAGE_PREFIX_RE, '').trim()
  if (stripped) {
    return stripped
  }
  return trimmed
}

export const normalizeArtistKey = (raw = '') =>
  normalizeArtistName(raw).replace(/\s+/gu, ' ').toLowerCase()

const extractFilenameArtists = (path = '') => {
  const filename = String(path || '').split('/').pop() || ''
  const dotIdx = filename.lastIndexOf('.')
  let base = filename
  if (dotIdx > 0) {
    base = filename.slice(0, dotIdx)
  }
  const sepIdx = base.indexOf(' - ')
  if (sepIdx <= 0) {
    return ''
  }
  return base.slice(0, sepIdx)
}

export const matchesArtistName = (trackArtist, targetName) => {
  const targetKey = normalizeArtistKey(targetName)
  if (!targetKey) {
    return false
  }
  if (normalizeArtistKey(trackArtist) === targetKey) {
    return true
  }
  return splitArtistNames(trackArtist).some(
    (part) => normalizeArtistKey(part) === targetKey
  )
}

export const matchesArtistTrack = (track, targetName) => {
  if (!track || !targetName) {
    return false
  }
  const candidates = [
    track.artist,
    track.album_artist,
    extractFilenameArtists(track.path)
  ]
  return candidates.some((field) => matchesArtistName(field, targetName))
}

const pickPreferredIdentity = (existing, incoming, meta) => {
  const incomingBetter =
    (!meta.prevSolo && meta.isSolo) ||
    (meta.prevSolo === meta.isSolo &&
      (incoming.track_count || 0) > meta.bestCount)
  if (incomingBetter) {
    return {
      bestCount: incoming.track_count || 0,
      id: incoming.id,
      prevSolo: meta.isSolo,
      uri: incoming.uri
    }
  }
  return {
    bestCount: meta.bestCount,
    id: existing.id,
    prevSolo: meta.prevSolo,
    uri: existing.uri
  }
}

const chooseMergedItem = (existing, incoming, meta) => {
  const pref = pickPreferredIdentity(existing, incoming, meta)
  return {
    merged: {
      ...existing,
      album_count: Math.max(
        existing.album_count || 0,
        incoming.album_count || 0
      ),
      artwork_url: existing.artwork_url || incoming.artwork_url || '',
      id: pref.id,
      track_count: (existing.track_count || 0) + (incoming.track_count || 0),
      uri: pref.uri
    },
    meta: { bestCount: pref.bestCount, prevSolo: pref.prevSolo }
  }
}

const initMergedArtist = (state, entry, info) => {
  state.byKey.set(info.key, { ...entry.item, name: info.displayName })
  state.meta.set(info.key, {
    bestCount: entry.item.track_count || 0,
    prevSolo: entry.isSolo
  })
}

const upsertMergedArtist = (state, entry, part) => {
  const displayName = normalizeArtistName(part)
  const key = normalizeArtistKey(displayName)
  const prev = state.byKey.get(key)
  if (!prev) {
    initMergedArtist(state, entry, { displayName, key })
    return
  }
  const prevMeta = state.meta.get(key)
  const next = chooseMergedItem(prev, entry.item, {
    ...prevMeta,
    isSolo: entry.isSolo
  })
  state.byKey.set(key, next.merged)
  state.meta.set(key, next.meta)
}

export const mergeArtistCatalog = (rawItems = []) => {
  const state = { byKey: new Map(), meta: new Map() }
  for (const item of rawItems) {
    const parts = splitArtistNames(item?.name)
    const entry = { isSolo: parts.length <= 1, item }
    for (const part of parts) {
      upsertMergedArtist(state, entry, part)
    }
  }
  return Array.from(state.byKey.values())
}
