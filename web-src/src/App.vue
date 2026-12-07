<template>
  <navbar-top v-show="!uiStore.playerFullscreen" />
  <router-view v-slot="{ Component }">
    <component :is="Component" />
  </router-view>
  <modal-dialog-add-to-songlist />
  <modal-dialog-remote-pairing
    :show="remotesStore.active"
    @close="remotesStore.active = false"
  />
  <modal-dialog-update
    :show="uiStore.showUpdateDialog"
    @close="uiStore.showUpdateDialog = false"
  />
  <list-notifications v-show="!uiStore.showBurgerMenu" />
  <navbar-bottom />
  <div
    v-show="uiStore.showBurgerMenu || uiStore.showPlayerMenu"
    class="overlay-fullscreen"
    @click="uiStore.hideMenus"
  />
</template>

<script setup>
import { onBeforeUnmount, onMounted, watch } from 'vue'
import ListNotifications from '@/components/ListNotifications.vue'
import ModalDialogAddToSonglist from '@/components/ModalDialogAddToSonglist.vue'
import ModalDialogRemotePairing from '@/components/ModalDialogRemotePairing.vue'
import ModalDialogUpdate from '@/components/ModalDialogUpdate.vue'
import NavbarBottom from '@/components/NavbarBottom.vue'
import NavbarTop from '@/components/NavbarTop.vue'
import ReconnectingWebSocket from 'reconnectingwebsocket'
import player from '@/api/player'
import { useConfigurationStore } from '@/stores/configuration'
import { useI18n } from 'vue-i18n'
import { useLibraryStore } from '@/stores/library'
import { useNotificationsStore } from '@/stores/notifications'
import { useOutputsStore } from '@/stores/outputs'
import { usePlayerStore } from '@/stores/player'
import { useQueueStore } from '@/stores/queue'
import { useRemotesStore } from '@/stores/remotes'
import { useSettingsStore } from '@/stores/settings'
import { useSonglistsStore } from '@/stores/songlists'
import { useUIStore } from '@/stores/ui'

const configurationStore = useConfigurationStore()
const libraryStore = useLibraryStore()
const notificationsStore = useNotificationsStore()
const outputsStore = useOutputsStore()
const playerStore = usePlayerStore()
const queueStore = useQueueStore()
const remotesStore = useRemotesStore()
const settingsStore = useSettingsStore()
const songlistsStore = useSonglistsStore()
const uiStore = useUIStore()
const { t } = useI18n()

let socket = null
const handlers = {
  database: [libraryStore.initialise],
  options: [playerStore.initialise],
  outputs: [outputsStore.initialise],
  pairing: [remotesStore.initialise],
  player: [playerStore.initialise],
  queue: [queueStore.initialise],
  settings: [settingsStore.initialise],
  update: [libraryStore.initialise],
  volume: [playerStore.initialise, outputsStore.initialise]
}
const scheduledHandlers = new Map()
const EVENTS = Object.keys(handlers)
const HANDLER_DEBOUNCE_MS = 50
const SYNC_INTERVAL_MS = 8000
let syncTimerId = 0

const updateClipping = () => {
  document.documentElement.classList.toggle(
    'is-clipped',
    uiStore.showBurgerMenu || uiStore.showPlayerMenu
  )
}

watch(() => [uiStore.showBurgerMenu, uiStore.showPlayerMenu], updateClipping)

const updateDocumentTitle = () => {
  const { artist, title } = queueStore.current
  if (title) {
    document.title = [title, artist].filter(Boolean).join(' - ')
  } else {
    document.title = configurationStore.library_name
  }
}

watch(
  () => [
    queueStore.current?.title,
    queueStore.current?.artist,
    configurationStore.library_name
  ],
  updateDocumentTitle
)

watch(
  () => queueStore.current?.track_id,
  (trackId) => {
    if (trackId && trackId !== playerStore.lyricsTrackId) {
      playerStore.loadLyrics(trackId, false)
    } else if (!trackId && playerStore.lyricsTrackId) {
      playerStore.resetLyricsState()
    }
  }
)

const handleEvents = (events = []) => {
  events.forEach((event) => {
    const list = handlers[event] || []
    list.forEach((handler) => {
      if (!scheduledHandlers.has(handler)) {
        const timeoutId = setTimeout(() => {
          handler()
          scheduledHandlers.delete(handler)
        }, HANDLER_DEBOUNCE_MS)
        scheduledHandlers.set(handler, timeoutId)
      }
    })
  })
}

const createWebsocket = () => {
  const protocol = window.location.protocol.replace('http', 'ws')
  let { hostname } = window.location
  if (import.meta.env.VITE_OWNTONE_URL) {
    ;({ hostname } = new URL(import.meta.env.VITE_OWNTONE_URL))
  }
  const suffix =
    configurationStore.websocket_port || `${window.location.port}/ws`
  const url = `${protocol}//${hostname}:${suffix}`
  return new ReconnectingWebSocket(url, 'notify', {
    maxReconnectInterval: 2000,
    reconnectInterval: 1000
  })
}

const focusHandler = () => handleEvents(EVENTS)
const visibilityHandler = () => {
  if (document.visibilityState === 'visible') {
    handleEvents(EVENTS)
  }
}

const fullscreenChangeHandler = () => {
  const active = Boolean(
    document.fullscreenElement || document.webkitFullscreenElement
  )
  if (!active && uiStore.playerFullscreen) {
    uiStore.setPlayerFullscreen(false)
  }
}

const isEditableTarget = (target) => {
  if (!target) {
    return false
  }
  const tag = target.tagName
  if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') {
    return true
  }
  return Boolean(target.isContentEditable)
}

const shouldHandleTrackKey = (event) => {
  if (
    event.defaultPrevented ||
    event.repeat ||
    event.altKey ||
    event.ctrlKey ||
    event.metaKey ||
    event.shiftKey ||
    queueStore.isEmpty ||
    uiStore.showUpdateDialog
  ) {
    return false
  }
  if (isEditableTarget(event.target) || isEditableTarget(document.activeElement)) {
    return false
  }
  return !document.querySelector('.modal.is-active')
}

const keydownHandler = (event) => {
  if (event.key === 'Escape' && uiStore.playerFullscreen) {
    uiStore.exitPlayerFullscreen()
    return
  }
  if (!shouldHandleTrackKey(event)) {
    return
  }
  if (event.key === 'ArrowLeft') {
    event.preventDefault()
    player.previous()
  } else if (event.key === 'ArrowRight') {
    event.preventDefault()
    player.next()
  }
}

const openWebsocket = () => {
  socket = createWebsocket()
  socket.onopen = () => {
    socket.send(JSON.stringify({ notify: EVENTS }))
    handleEvents(EVENTS)
  }
  socket.onmessage = ({ data }) => handleEvents(JSON.parse(data).notify)
}

const connect = async () => {
  try {
    await configurationStore.initialise()
    uiStore.hideSingles = configurationStore.hide_singles
    updateDocumentTitle()
    openWebsocket()
    songlistsStore.fetchAll()
  } catch {
    notificationsStore.add({
      text: t('server.connection-failed') ?? 'Connection failed',
      topic: 'connection',
      type: 'danger'
    })
  }
}

onMounted(() => {
  connect()
  window.addEventListener('focus', focusHandler)
  window.addEventListener('keydown', keydownHandler)
  document.addEventListener('visibilitychange', visibilityHandler)
  document.addEventListener('fullscreenchange', fullscreenChangeHandler)
  document.addEventListener('webkitfullscreenchange', fullscreenChangeHandler)
  syncTimerId = window.setInterval(() => {
    if (playerStore.isPlaying && document.visibilityState === 'visible') {
      playerStore.initialise()
    }
  }, SYNC_INTERVAL_MS)
})

onBeforeUnmount(() => {
  window.removeEventListener('focus', focusHandler)
  window.removeEventListener('keydown', keydownHandler)
  document.removeEventListener('visibilitychange', visibilityHandler)
  document.removeEventListener('fullscreenchange', fullscreenChangeHandler)
  document.removeEventListener('webkitfullscreenchange', fullscreenChangeHandler)
  window.clearInterval(syncTimerId)
  scheduledHandlers.forEach((timeoutId) => clearTimeout(timeoutId))
  scheduledHandlers.clear()
  socket?.close()
})
</script>
