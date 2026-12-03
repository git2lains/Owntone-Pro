export default {
  audio: null,
  context: null,
  play(url) {
    // Never let two streams overlap: tear down any existing one first
    this.stop()
    const audio = new Audio(`${String(url || '')}?x=${Date.now()}`)
    audio.crossOrigin = 'anonymous'
    const context = new (window.AudioContext || window.webkitAudioContext)()
    const source = context.createMediaElementSource(audio)
    source.connect(context.destination)
    audio.addEventListener('canplay', () => {
      if (this.audio === audio) {
        context.resume().then(() => this.audio === audio && audio.play())
      }
    })
    this.audio = audio
    this.context = context
    audio.load()
  },
  setVolume(volume) {
    if (this.audio) {
      this.audio.volume = Math.max(0, Math.min(1, Number(volume) || 0))
    }
  },
  stop() {
    const { audio, context } = this
    this.audio = null
    this.context = null
    try {
      audio?.pause()
      audio?.removeAttribute('src')
      audio?.load()
    } catch {
      // Do nothing
    }
    try {
      context?.close()
    } catch {
      // Do nothing
    }
  }
}