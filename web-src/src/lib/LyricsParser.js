const base64ToBytes = (base64) => {
  const binary = window.atob(base64)
  const bytes = new Uint8Array(binary.length)
  for (let i = 0; i < binary.length; i += 1) {
    bytes[i] = binary.charCodeAt(i)
  }
  return bytes
}

const stripUtf8Bom = (bytes) => {
  if (
    bytes.length >= 3 &&
    bytes[0] === 0xef &&
    bytes[1] === 0xbb &&
    bytes[2] === 0xbf
  ) {
    return bytes.subarray(3)
  }
  return bytes
}

const decodeWithBom = (bytes) => {
  if (bytes.length >= 2 && bytes[0] === 0xff && bytes[1] === 0xfe) {
    return new TextDecoder('utf-16le').decode(bytes.subarray(2))
  }
  if (bytes.length >= 2 && bytes[0] === 0xfe && bytes[1] === 0xff) {
    return new TextDecoder('utf-16be').decode(bytes.subarray(2))
  }
  const slice = stripUtf8Bom(bytes)
  try {
    return new TextDecoder('utf-8', { fatal: true }).decode(slice)
  } catch {
    return new TextDecoder('gb18030').decode(slice)
  }
}

export const decodeLyricsBytes = (base64Str, fallbackText = '') => {
  if (!base64Str) {
    return fallbackText || ''
  }
  try {
    return decodeWithBom(base64ToBytes(base64Str))
  } catch {
    return fallbackText || ''
  }
}

const TIME_TAG_RE = /\[(?<minutes>\d{1,3}):(?<seconds>\d{1,2})(?:[.:](?<frac>\d{1,3}))?\]/gu
const OFFSET_TAG_RE = /^\[offset:(?<offset>[+-]?\d+)\]$/iu
const META_TAG_RE = /^\[(?:ti|ar|al|by|re|ve|length|id|hash|sign|qq|total):.*\]$/iu

const parseTimeMs = (minStr, secStr, fracStr = '') => {
  const minutes = Number(minStr)
  const seconds = Number(secStr)
  let ms = 0
  if (fracStr.length === 1) {
    ms = Number(fracStr) * 100
  } else if (fracStr.length === 2) {
    ms = Number(fracStr) * 10
  } else if (fracStr.length >= 3) {
    ms = Number(fracStr.slice(0, 3))
  }
  return (minutes * 60 + seconds) * 1000 + ms
}

const extractTimeTags = (line) => {
  const tags = []
  TIME_TAG_RE.lastIndex = 0
  for (const match of line.matchAll(TIME_TAG_RE)) {
    const { frac, minutes, seconds } = match.groups
    tags.push(parseTimeMs(minutes, seconds, frac))
  }
  return tags
}

const mergeBilingualRows = (timedRows, totalOffset) => {
  timedRows.sort((a, b) => a.baseTime - b.baseTime)
  const merged = []
  timedRows.forEach((row) => {
    const time = Math.max(0, row.baseTime + totalOffset)
    const prev = merged[merged.length - 1]
    if (prev && Math.abs(prev.time - time) <= 50) {
      if (prev.text !== row.text && !prev.subText) {
        prev.subText = row.text
      }
    } else {
      merged.push({ subText: '', text: row.text, time })
    }
  })
  return merged
}

const pushLineContent = (line, state) => {
  const tags = extractTimeTags(line)
  const text = line.replace(TIME_TAG_RE, '').trim()
  if (tags.length > 0 && text && text !== '//') {
    tags.forEach((baseTime) => state.timedRows.push({ baseTime, text }))
  } else if (tags.length === 0 && text && !line.startsWith('[')) {
    state.plainRows.push({ subText: '', text, time: NaN })
  }
}

const processLrcLine = (rawLine, state) => {
  const line = rawLine.trim()
  if (!line || META_TAG_RE.test(line)) {
    return
  }
  const offsetMatch = OFFSET_TAG_RE.exec(line)
  if (offsetMatch) {
    state.lrcOffsetMs = Number(offsetMatch.groups.offset) || 0
    return
  }
  pushLineContent(line, state)
}

export const parseLrc = (rawText, userOffsetMs = 0) => {
  if (!rawText || !rawText.trim()) {
    return { synchronised: false, verses: [] }
  }
  const state = { lrcOffsetMs: 0, plainRows: [], timedRows: [] }
  rawText
    .replace(/\r\n/gu, '\n')
    .replace(/\r/gu, '\n')
    .split('\n')
    .forEach((rawLine) => processLrcLine(rawLine, state))

  if (state.timedRows.length === 0) {
    return { synchronised: false, verses: state.plainRows }
  }
  return {
    synchronised: true,
    verses: mergeBilingualRows(
      state.timedRows,
      userOffsetMs - state.lrcOffsetMs
    )
  }
}

export const findActiveVerseIndex = (verses, currentMs) => {
  if (!verses || verses.length === 0) {
    return -1
  }
  let idx = -1
  for (let i = 0; i < verses.length; i += 1) {
    if (verses[i].time <= currentMs) {
      idx = i
    } else {
      break
    }
  }
  return idx
}
