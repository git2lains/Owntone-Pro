const LOSSLESS_TYPES = new Set([
  'aif',
  'aiff',
  'alac',
  'ape',
  'dff',
  'dsd',
  'dsf',
  'flac',
  'pcm',
  'tta',
  'wav',
  'wavpack',
  'wv'
])

const LOSSY_TYPES = new Set([
  'aac',
  'ac3',
  'amr',
  'dts',
  'eac3',
  'm4b',
  'm4p',
  'mp2',
  'mp3',
  'mp4',
  'mpc',
  'mpeg',
  'mpp',
  'oga',
  'ogg',
  'opus',
  'ra',
  'vorbis',
  'wmap'
])

const canPlayMime = (mime) => {
  if (typeof document === 'undefined') {
    return false
  }
  const audio = document.createElement('audio')
  if (!audio || typeof audio.canPlayType !== 'function') {
    return false
  }
  return audio.canPlayType(mime) !== ''
}

const isApplePlatform = () => {
  if (typeof navigator === 'undefined') {
    return false
  }
  const ua = navigator.userAgent || ''
  if (/iPhone|iPad|iPod/iu.test(ua)) {
    return true
  }
  if (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1) {
    return true
  }
  return (
    /Safari/iu.test(ua) &&
    !/Chrome|Chromium|CriOS|Edg|OPR|Firefox|FxiOS/iu.test(ua)
  )
}

export const supportsOpusStream = () =>
  !isApplePlatform() && canPlayMime('audio/ogg; codecs="opus"')

export const supportsFlacStream = () => canPlayMime('audio/flac')

export const resolveStreamSpec = (mode) => {
  if (mode === 'lossless' && supportsFlacStream()) {
    return { format: 'flac', label: 'FLAC', url: '/stream.flac' }
  }
  if (mode !== 'lossless' && supportsOpusStream()) {
    return { format: 'opus', label: 'Opus 192k', url: '/stream.opus' }
  }
  return { format: 'mp3', label: 'MP3 320k', url: '/stream.mp3' }
}

const resolveM4aLossless = (track, codec) => {
  if (codec === 'alac') {
    return 'lossless'
  }
  if (codec === 'mp4a' || codec === 'aac') {
    return 'lossy'
  }
  if (Number(track?.bitrate) > 450) {
    return 'lossless'
  }
  return 'lossy'
}

const resolveWmaLossless = (codec) => {
  if (codec === 'wmal') {
    return 'lossless'
  }
  return 'lossy'
}

const resolveContainerLossless = (type, track, trackDetails) => {
  let matchedDetails = null
  if (trackDetails?.id && trackDetails.id === track?.track_id) {
    matchedDetails = trackDetails
  }
  const codec = String(
    matchedDetails?.codectype || track?.codectype || ''
  ).toLowerCase()
  if (type === 'm4a') {
    return resolveM4aLossless(track, codec)
  }
  if (type === 'wma') {
    return resolveWmaLossless(codec)
  }
  return ''
}

export const getTrackLosslessStatus = (track, trackDetails = {}) => {
  const type = String(track?.type || '').toLowerCase()
  if (!type || type === 'unknown') {
    return ''
  }
  if (LOSSLESS_TYPES.has(type)) {
    return 'lossless'
  }
  if (LOSSY_TYPES.has(type)) {
    return 'lossy'
  }
  return resolveContainerLossless(type, track, trackDetails)
}

export const getEffectiveLosslessStatus = ({
  outputs = [],
  streamActive = false,
  streamQuality = 'lossy',
  track,
  trackDetails = {}
}) => {
  const sourceStatus = getTrackLosslessStatus(track, trackDetails)
  if (!sourceStatus) {
    return ''
  }
  const hasSelectedOutput = (outputs || []).some((o) => o.selected)
  if (streamActive && !hasSelectedOutput) {
    const spec = resolveStreamSpec(streamQuality)
    if (spec.format !== 'flac') {
      return 'lossy'
    }
  }
  return sourceStatus
}
