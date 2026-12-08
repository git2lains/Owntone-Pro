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

export const splitArtistNames = (raw = '') =>
  String(raw)
    .split(/\s*(?:[/、,&＆]| _ |feat\.?|ft\.?)\s*/iu)
    .map((part) => part.trim())
    .filter(Boolean)

export const matchesArtistName = (trackArtist, targetName) => {
  const target = String(targetName || '').trim().toLowerCase()
  if (!target) {
    return false
  }
  const current = String(trackArtist || '').trim().toLowerCase()
  if (current === target) {
    return true
  }
  return splitArtistNames(current).includes(target)
}
