import { defineStore } from 'pinia'

const STORAGE_CLICK_MODE = 'owntone_pro_click_play_mode'
const STORAGE_MINI_LYRICS = 'owntone_pro_mini_bar_lyrics'
const STORAGE_AUTO_ONLINE_LYRICS = 'owntone_pro_auto_online_lyrics'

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

export const useUIStore = defineStore('UIStore', {
  actions: {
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
    togglePlayerMenu() {
      this.showBurgerMenu = false
      this.showPlayerMenu = !this.showPlayerMenu
    }
  },
  state: () => ({
    albumsSort: 1,
    artistAlbumsSort: 1,
    artistTracksSort: 1,
    artistsSort: 1,
    autoOnlineLyrics: readBool(STORAGE_AUTO_ONLINE_LYRICS, true),
    clickPlayMode: readStr(STORAGE_CLICK_MODE, 'insert'),
    composerTracksSort: 1,
    genreTracksSort: 1,
    hideReadItems: false,
    hideSingles: false,
    hideSpotify: false,
    miniBarLyrics: readBool(STORAGE_MINI_LYRICS, true),
    showBurgerMenu: false,
    showPlayerMenu: false,
    showUpdateDialog: false
  })
})
