<template>
  <section
    class="player-page px-4 py-4"
    :class="{ 'is-fullscreen': uiStore.playerFullscreen }"
  >
    <div v-if="!queueStore.isEmpty" class="player-shell mx-auto">
      <div
        class="player-grid"
        :class="{ 'has-lyrics-split': playerStore.showLyrics }"
      >
        <div
          class="player-left"
          :class="{ 'is-hidden-mobile': playerStore.showLyrics }"
        >
          <div class="artwork-wrap mx-auto">
            <control-image
              :url="track.artwork_url"
              :caption="track.album"
              class="is-big"
              @click="openDetails(track)"
            />
          </div>

          <div class="track-meta mt-4">
            <p class="title is-5 mb-1" v-text="track.title" />
            <p class="subtitle is-6 mb-1" v-text="track.artist" />
            <p
              v-if="track.album"
              class="is-size-7 has-text-grey mb-2"
              v-text="track.album"
            />
            <div class="tags is-centered mb-2">
              <span v-if="qualityBadge" class="tag is-rounded is-light is-small" v-text="qualityBadge" />
              <span v-if="losslessStatus" class="tag is-rounded is-small" :class="losslessTagClass" v-text="$t(`player.quality.${losslessStatus}`)" />
              <span v-if="activeOutputBadge" class="tag is-rounded is-success is-light is-small" v-text="activeOutputBadge" />
            </div>
            <p
              v-if="settingsStore.showFilepathNowPlaying"
              class="is-size-7 has-text-grey mb-2"
              v-text="track.path"
            />
          </div>

          <div class="progress-wrap mt-2">
            <control-slider
              v-model:value="trackProgress"
              :disabled="isLive"
              :max="trackProgressMax"
              @change="seek"
              @mousedown="startDragging"
              @mouseup="endDragging"
              @touchstart="startDragging"
              @touchend="endDragging"
            />
            <div class="is-flex is-justify-content-space-between">
              <p class="subtitle is-7" v-text="trackElapsedTime" />
              <p class="subtitle is-7" v-text="trackTotalTime" />
            </div>
          </div>

          <div class="mt-2 is-flex is-justify-content-center" style="gap: 0.5rem">
            <button
              class="button is-small is-rounded"
              :class="{ 'is-success is-light': playerStore.showLyrics }"
              @click="playerStore.toggleShowLyrics"
            >
              <mdicon
                class="icon"
                :name="
                  playerStore.showLyrics
                    ? 'script-text-play'
                    : 'script-text-outline'
                "
                size="16"
              />
              <span v-text="$t('player.button.toggle-lyrics')" />
            </button>
            <button
              v-if="track.track_id"
              class="button is-small is-rounded"
              @click="addCurrentToSonglist"
            >
              <mdicon class="icon" name="playlist-plus" size="16" />
              <span v-text="$t('songlists.add-to-button')" />
            </button>
          </div>
        </div>

        <div v-if="playerStore.showLyrics" class="player-right">
          <div class="mobile-lyrics-header is-hidden-tablet mb-2">
            <div class="is-text-clipped has-text-left">
              <strong class="is-size-6" v-text="track.title" />
              <div class="is-size-7 has-text-grey" v-text="track.artist" />
            </div>
            <button
              class="button is-small is-rounded"
              @click="playerStore.toggleShowLyrics"
            >
              <mdicon class="icon" name="album" size="15" />
              <span v-text="$t('lyrics.show-cover')" />
            </button>
          </div>
          <pane-lyrics />
        </div>
      </div>
    </div>

    <div v-else class="player-empty">
      <p class="title is-5" v-text="$t('page.player.title')" />
      <p class="subtitle" v-text="$t('page.player.info')" />
    </div>
  </section>

  <modal-dialog-queue-item
    :show="showDetailsModal"
    :item="selectedItem"
    @close="showDetailsModal = false"
  />
</template>

<script setup>
import { computed, onMounted, onUnmounted, ref, watch } from 'vue'
import ControlImage from '@/components/ControlImage.vue'
import ControlSlider from '@/components/ControlSlider.vue'
import ModalDialogQueueItem from '@/components/ModalDialogQueueItem.vue'
import PaneLyrics from '@/components/PaneLyrics.vue'
import formatters from '@/lib/Formatters'
import { getEffectiveLosslessStatus } from '@/lib/AudioQuality'
import player from '@/api/player'
import { useI18n } from 'vue-i18n'
import { useOutputsStore } from '@/stores/outputs'
import { usePlayerStore } from '@/stores/player'
import { useQueueStore } from '@/stores/queue'
import { useSettingsStore } from '@/stores/settings'
import { useSonglistsStore } from '@/stores/songlists'
import { useStreamStore } from '@/stores/stream'
import { useUIStore } from '@/stores/ui'

const INTERVAL = 1000
const TICK_MS = 250

const outputsStore = useOutputsStore()
const playerStore = usePlayerStore()
const queueStore = useQueueStore()
const settingsStore = useSettingsStore()
const songlistsStore = useSonglistsStore()
const streamStore = useStreamStore()
const uiStore = useUIStore()
const { t } = useI18n()

const intervalId = ref(0)
const isDragged = ref(false)
const draggedSec = ref(0)
const nowClock = ref(performance.now())
const selectedItem = ref({})
const showDetailsModal = ref(false)

const track = computed(() => queueStore.current)
const isLive = computed(() => track.value.length_ms === 0)
const losslessStatus = computed(() =>
  getEffectiveLosslessStatus({
    outputs: outputsStore.outputs,
    streamActive: streamStore.playing || streamStore.loading,
    streamQuality: uiStore.streamQuality,
    track: track.value,
    trackDetails: playerStore.trackDetails
  })
)
const losslessTagClass = computed(() => {
  if (losslessStatus.value === 'lossless') {
    return 'is-info is-light'
  }
  return 'is-warning is-light'
})

watch(
  () => track.value.track_id,
  (id) => {
    if (id && id !== playerStore.trackDetailsId) {
      playerStore.loadTrackDetails(id)
    }
  },
  { immediate: true }
)

const qualityBadge = computed(() => {
  if (!track.value.type) {
    return ''
  }
  const parts = [String(track.value.type).toUpperCase()]
  if (track.value.samplerate) {
    parts.push(`${(track.value.samplerate / 1000).toFixed(1)}kHz`)
  }
  if (track.value.bitrate) {
    parts.push(`${track.value.bitrate}kbps`)
  }
  return parts.join(' · ')
})

const activeOutputBadge = computed(() => {
  const selected = (outputsStore.outputs || []).filter((o) => o.selected)
  if (selected.length === 0) {
    return ''
  }
  return selected
    .map((o) => `${o.name} (${String(o.format || o.type).toUpperCase()})`)
    .join(' + ')
})

const liveProgressMs = computed(() => {
  if (!playerStore.isPlaying) {
    return playerStore.serverProgressMs
  }
  const elapsed = Math.max(0, nowClock.value - playerStore.progressSyncAt)
  const raw = playerStore.serverProgressMs + elapsed
  if (track.value.length_ms > 0) {
    return Math.min(raw, track.value.length_ms)
  }
  return raw
})

const trackProgress = computed({
  get() {
    if (isDragged.value) {
      return draggedSec.value
    }
    return Math.floor(liveProgressMs.value / INTERVAL)
  },
  set(value) {
    draggedSec.value = value
  }
})

const trackProgressMax = computed(
  () =>
    Number(isLive.value) || Math.floor((track.value.length_ms || 0) / INTERVAL)
)

const trackElapsedTime = computed(() =>
  formatters.toTimecode(trackProgress.value * INTERVAL)
)

const trackTotalTime = computed(() =>
  t('page.player.time', track.value.length_ms, {
    named: { time: formatters.toTimecode(track.value.length_ms) }
  })
)

const addCurrentToSonglist = () => {
  if (track.value.track_id) {
    songlistsStore.openAddModal({
      title: track.value.title,
      trackIds: [track.value.track_id]
    })
  }
}

const startDragging = () => {
  draggedSec.value = Math.floor(liveProgressMs.value / INTERVAL)
  isDragged.value = true
}

const endDragging = () => {
  isDragged.value = false
}

const openDetails = (item) => {
  selectedItem.value = item
  showDetailsModal.value = true
}

const seek = () => {
  if (!isLive.value) {
    const targetMs = draggedSec.value * INTERVAL
    playerStore.setProgressOptimistic(targetMs)
    nowClock.value = performance.now()
    player.seekToPosition(targetMs)
  }
  isDragged.value = false
}

onMounted(() => {
  nowClock.value = performance.now()
  intervalId.value = window.setInterval(() => {
    if (playerStore.isPlaying) {
      nowClock.value = performance.now()
    }
  }, TICK_MS)
})

onUnmounted(() => {
  if (intervalId.value > 0) {
    window.clearInterval(intervalId.value)
    intervalId.value = 0
  }
  if (uiStore.playerFullscreen) {
    uiStore.exitPlayerFullscreen()
  }
})
</script>
