import { defineStore } from 'pinia'

const STORAGE_CLICK_MODE = 'owntone_pro_click_play_mode'
const STORAGE_MINI_LYRICS = 'owntone_pro_mini_bar_lyrics'
const STORAGE_AUTO_ONLINE_LYRICS = 'owntone_pro_auto_online_lyrics'
const STORAGE_STREAM_QUALITY = 'owntone_pro_stream_quality'

const readBool = (key, fallback) => {
  try {
    const val = window.localStorage.getItem(key)
    if (val === null) {
      return fallback
    }
    return val === 'true'
  } catch {
    return fallback
  }
}

const readStr = (key, fallback) => {
  try {
    return window.localStorage.getItem(key) || fallback
  } catch {
    return fallback
  }
}

const writeStorage = (key, value) => {
  try {
    window.localStorage.setItem(key, String(value))
  } catch {
    // Ignore storage errors
  }
}

const syncBodyFullscreenClass = (active) => {
  document.body.classList.toggle('is-player-fullscreen', Boolean(active))
}

const isBrowserFullscreen = () =>
  Boolean(document.fullscreenElement || document.webkitFullscreenElement)

const requestBrowserFullscreen = () => {
  if (isBrowserFullscreen()) {
    return
  }
  const el = document.documentElement
  try {
    if (el.requestFullscreen) {
      el.requestFullscreen().catch(() => null)
    } else if (el.webkitRequestFullscreen) {
      el.webkitRequestFullscreen()
    }
  } catch {
    // Ignore unsupported fullscreen errors
  }
}

const exitBrowserFullscreen = () => {
  if (!isBrowserFullscreen()) {
    return
  }
  try {
    if (document.exitFullscreen) {
      document.exitFullscreen().catch(() => null)
    } else if (document.webkitExitFullscreen) {
      document.webkitExitFullscreen()
    }
  } catch {
    // Ignore exit fullscreen errors
  }
}

export const useUIStore = defineStore('UIStore', {
  actions: {
    enterPlayerFullscreen() {
      this.playerFullscreen = true
      syncBodyFullscreenClass(true)
      requestBrowserFullscreen()
    },
    exitPlayerFullscreen() {
      this.playerFullscreen = false
      syncBodyFullscreenClass(false)
      exitBrowserFullscreen()
    },
    hideMenus() {
      this.showBurgerMenu = false
      this.showPlayerMenu = false
    },
    setAutoOnlineLyrics(enabled) {
      this.autoOnlineLyrics = Boolean(enabled)
      writeStorage(STORAGE_AUTO_ONLINE_LYRICS, this.autoOnlineLyrics)
    },
    setClickPlayMode(mode) {
      if (mode === 'replace') {
        this.clickPlayMode = 'replace'
      } else {
        this.clickPlayMode = 'insert'
      }
      writeStorage(STORAGE_CLICK_MODE, this.clickPlayMode)
    },
    setMiniBarLyrics(enabled) {
      this.miniBarLyrics = Boolean(enabled)
      writeStorage(STORAGE_MINI_LYRICS, this.miniBarLyrics)
    },
    setPlayerFullscreen(active) {
      this.playerFullscreen = Boolean(active)
      syncBodyFullscreenClass(this.playerFullscreen)
    },
    setStreamQuality(mode) {
      if (mode === 'lossless') {
        this.streamQuality = 'lossless'
      } else {
        this.streamQuality = 'lossy'
      }
      writeStorage(STORAGE_STREAM_QUALITY, this.streamQuality)
    },
    toggleBurgerMenu() {
      this.showPlayerMenu = false
      this.showBurgerMenu = !this.showBurgerMenu
    },
    toggleClickPlayMode() {
      if (this.clickPlayMode === 'insert') {
        this.setClickPlayMode('replace')
      } else {
        this.setClickPlayMode('insert')
      }
    },
    toggleHideReadItems() {
      this.hideReadItems = !this.hideReadItems
    },
    togglePlayerFullscreen() {
      if (this.playerFullscreen) {
        this.exitPlayerFullscreen()
      } else {
        this.enterPlayerFullscreen()
      }
    },
    togglePlayerMenu() {
      this.showBurgerMenu = false
      this.showPlayerMenu = !this.showPlayerMenu
    }
  },
  state: () => ({
    autoOnlineLyrics: readBool(STORAGE_AUTO_ONLINE_LYRICS, true),
    clickPlayMode: readStr(STORAGE_CLICK_MODE, 'insert'),
    hideReadItems: false,
    hideSingles: false,
    miniBarLyrics: readBool(STORAGE_MINI_LYRICS, true),
    playerFullscreen: false,
    showBurgerMenu: false,
    showPlayerMenu: false,
    showUpdateDialog: false,
    streamQuality: readStr(STORAGE_STREAM_QUALITY, 'lossy')
  })
})
