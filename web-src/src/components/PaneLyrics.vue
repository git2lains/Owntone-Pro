<template>
  <div class="lyrics-panel">
    <div class="lyrics-toolbar">
      <span class="tag is-rounded is-light is-small" v-text="sourceLabel" />
      <div class="lyrics-tools">
        <div
          v-if="parsed.synchronised"
          class="buttons has-addons mb-0 is-flex-wrap-nowrap"
        >
          <button
            class="button is-small is-rounded"
            :title="$t('lyrics.offset-earlier')"
            @click="adjustOffset(-500)"
          >
            <mdicon class="icon" name="minus" size="14" />
          </button>
          <button
            class="button is-small"
            :title="$t('lyrics.offset-reset')"
            @click="resetOffset"
          >
            <span class="is-size-7" v-text="offsetLabel" />
          </button>
          <button
            class="button is-small is-rounded"
            :title="$t('lyrics.offset-later')"
            @click="adjustOffset(500)"
          >
            <mdicon class="icon" name="plus" size="14" />
          </button>
        </div>
        <button
          v-if="userScrolling && parsed.synchronised"
          class="button is-small is-rounded is-success is-light"
          :title="$t('lyrics.center-active')"
          @click="recenterActive"
        >
          <mdicon class="icon" name="crosshairs-gps" size="15" />
        </button>
        <button
          class="button is-small is-rounded"
          :class="{ 'is-success is-light': uiStore.playerFullscreen }"
          :title="fullscreenTitle"
          @click="uiStore.togglePlayerFullscreen"
        >
          <mdicon class="icon" :name="fullscreenIcon" size="15" />
        </button>
        <button
          class="button is-small is-rounded"
          :class="{ 'is-loading': playerStore.lyricsLoading }"
          :disabled="!trackId || playerStore.lyricsLoading"
          :title="$t('lyrics.search-online')"
          @click="searchOnline"
        >
          <mdicon class="icon" name="cloud-search-outline" size="15" />
        </button>
        <button
          class="button is-small is-rounded"
          :disabled="!trackId"
          :title="$t('lyrics.edit')"
          @click="showEditor = true"
        >
          <mdicon class="icon" name="file-edit-outline" size="15" />
        </button>
      </div>
    </div>

    <div
      ref="scrollContainer"
      class="lyrics-scroll"
      @wheel.passive="onUserScroll"
      @touchmove.passive="onUserScroll"
    >
      <div v-if="playerStore.lyricsLoading" class="lyrics-empty">
        <mdicon class="icon mdi-spin mb-2" name="loading" size="28" />
        <p class="is-size-6 has-text-grey" v-text="$t('lyrics.loading')" />
      </div>

      <div v-else-if="parsed.verses.length === 0" class="lyrics-empty">
        <mdicon class="icon has-text-grey-light mb-2" name="music-note" size="36" />
        <p class="is-size-6 has-text-grey mb-4" v-text="$t('lyrics.empty')" />
        <div class="buttons is-centered">
          <button
            class="button is-small is-rounded is-success is-light"
            :disabled="!trackId"
            @click="searchOnline"
          >
            <mdicon class="icon" name="cloud-search-outline" size="16" />
            <span v-text="$t('lyrics.search-online')" />
          </button>
          <button
            class="button is-small is-rounded"
            :disabled="!trackId"
            @click="showEditor = true"
          >
            <mdicon class="icon" name="file-edit-outline" size="16" />
            <span v-text="$t('lyrics.import-edit')" />
          </button>
        </div>
      </div>

      <div v-else class="lyrics-list">
        <div class="lyrics-spacer" />
        <div
          v-for="(verse, index) in parsed.verses"
          :key="`${index}-${verse.time}`"
          :ref="(el) => setVerseRef(el, index)"
          class="lyrics-line"
          :class="{
            'is-active': parsed.synchronised && index === activeIndex,
            'is-clickable': parsed.synchronised && !isNaN(verse.time)
          }"
          @click="seekToVerse(verse)"
        >
          <div class="lyrics-main" v-text="verse.text" />
          <div v-if="verse.subText" class="lyrics-sub" v-text="verse.subText" />
        </div>
        <div class="lyrics-spacer" />
      </div>
    </div>

    <modal-dialog-lyrics-editor
      :show="showEditor"
      :track-id="trackId"
      @close="showEditor = false"
    />
  </div>
</template>

<script setup>
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import ModalDialogLyricsEditor from '@/components/ModalDialogLyricsEditor.vue'
import { findActiveVerseIndex } from '@/lib/LyricsParser'
import player from '@/api/player'
import { useI18n } from 'vue-i18n'
import { useNotificationsStore } from '@/stores/notifications'
import { usePlayerStore } from '@/stores/player'
import { useQueueStore } from '@/stores/queue'
import { useUIStore } from '@/stores/ui'

const TICK_INTERVAL_MS = 100
const USER_SCROLL_LOCK_MS = 4000
const playerStore = usePlayerStore()
const queueStore = useQueueStore()
const notificationsStore = useNotificationsStore()
const uiStore = useUIStore()
const { t } = useI18n()

const nowMs = ref(0)
const scrollContainer = ref(null)
const verseRefs = ref([])
const userScrolling = ref(false)
const showEditor = ref(false)
let tickTimer = null
let scrollReleaseTimer = null

const trackId = computed(() => queueStore.current?.track_id || 0)
const parsed = computed(() => playerStore.parsedLyrics)
const fullscreenIcon = computed(() => {
  if (uiStore.playerFullscreen) {
    return 'fullscreen-exit'
  }
  return 'fullscreen'
})
const fullscreenTitle = computed(() => {
  if (uiStore.playerFullscreen) {
    return t('lyrics.fullscreen-exit')
  }
  return t('lyrics.fullscreen')
})
const activeIndex = computed(() => {
  if (!parsed.value.synchronised) {
    return -1
  }
  return findActiveVerseIndex(parsed.value.verses, nowMs.value)
})
const sourceLabel = computed(() =>
  t(`lyrics.source.${playerStore.lyricsSource || 'none'}`)
)
const offsetLabel = computed(() => {
  const sec = (playerStore.lyricsOffsetMs / 1000).toFixed(1)
  if (playerStore.lyricsOffsetMs > 0) {
    return `+${sec}s`
  }
  return `${sec}s`
})
const setVerseRef = (el, idx) => {
  if (el) {
    verseRefs.value[idx] = el
  }
}
const updateNowMs = () => {
  if (playerStore.isPlaying) {
    nowMs.value =
      playerStore.serverProgressMs +
      (performance.now() - playerStore.progressSyncAt)
  } else {
    nowMs.value = playerStore.serverProgressMs
  }
}
const applyScrollTop = (container, top, smooth) => {
  let behavior = 'auto'
  if (smooth) {
    behavior = 'smooth'
  }
  container.scrollTo({ behavior, top: Math.max(0, top) })
}
const scrollToActive = (smooth = true) => {
  const container = scrollContainer.value
  if (userScrolling.value || !container) {
    return
  }
  if (activeIndex.value < 0) {
    applyScrollTop(container, 0, smooth)
    return
  }
  const el = verseRefs.value[activeIndex.value]
  if (el) {
    const top = el.offsetTop - container.clientHeight / 2 + el.clientHeight / 2
    applyScrollTop(container, top, smooth)
  }
}
const onUserScroll = () => {
  if (!parsed.value.synchronised) {
    return
  }
  userScrolling.value = true
  window.clearTimeout(scrollReleaseTimer)
  scrollReleaseTimer = window.setTimeout(() => {
    userScrolling.value = false
    scrollToActive(true)
  }, USER_SCROLL_LOCK_MS)
}
const recenterActive = () => {
  userScrolling.value = false
  window.clearTimeout(scrollReleaseTimer)
  scrollToActive(true)
}
const seekToVerse = async (verse) => {
  if (!parsed.value.synchronised || isNaN(verse.time)) {
    return
  }
  userScrolling.value = false
  playerStore.setProgressOptimistic(verse.time)
  updateNowMs()
  await player.seekToPosition(Math.round(verse.time))
  scrollToActive(true)
}
const adjustOffset = (deltaMs) => {
  playerStore.adjustLyricsOffset(deltaMs)
  updateNowMs()
}
const resetOffset = () => {
  playerStore.setLyricsOffset(0)
  updateNowMs()
}
const searchOnline = async () => {
  if (!trackId.value) {
    return
  }
  await playerStore.loadLyrics(trackId.value, true)
  if (playerStore.lyricsSource === 'none') {
    notificationsStore.add({
      text: t('lyrics.online-not-found'),
      timeout: 2500,
      type: 'warning'
    })
  }
}
watch(activeIndex, () => nextTick(() => scrollToActive(true)))
watch(
  () => uiStore.playerFullscreen,
  () => nextTick(() => scrollToActive(false))
)
watch(
  () => [playerStore.lyricsTrackId, playerStore.lyricsContent],
  () => {
    verseRefs.value = []
    userScrolling.value = false
    nextTick(() => scrollToActive(false))
  }
)
watch(
  () => [playerStore.serverProgressMs, playerStore.isPlaying],
  updateNowMs
)
onMounted(() => {
  updateNowMs()
  tickTimer = window.setInterval(updateNowMs, TICK_INTERVAL_MS)
  nextTick(() => scrollToActive(false))
})
onBeforeUnmount(() => {
  window.clearInterval(tickTimer)
  window.clearTimeout(scrollReleaseTimer)
})
</script>
