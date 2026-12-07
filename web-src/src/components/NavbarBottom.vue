<template>
  <nav
    class="navbar is-fixed-bottom"
    :class="{ 'is-bottom': !isPlayerPage }"
    @touchstart.passive="onTouchStart"
    @touchmove.passive="onTouchMove"
    @touchend.passive="onTouchEnd"
    @touchcancel.passive="onTouchCancel"
    @click.capture="onClickCapture"
  >
    <div
      v-if="!isPlayerPage && !queueStore.isEmpty"
      class="mini-progress-track"
    >
      <div
        class="mini-progress-fill"
        :style="{ width: `${progressPercent}%` }"
      />
    </div>

    <div class="navbar-brand is-flex-grow-1 is-align-items-center">
      <control-link
        class="navbar-item queue-entry"
        :to="{ name: 'queue' }"
        :title="$t('page.queue.title')"
      >
        <mdicon class="icon" name="playlist-play" />
        <span
          v-if="queueStore.count > 0"
          class="queue-badge"
          v-text="queueStore.count"
        />
      </control-link>

      <template v-if="isPlayerPage">
        <control-player-previous class="navbar-item ml-auto" />
        <control-player-play class="navbar-item" />
        <control-player-next class="navbar-item mr-auto" />
      </template>

      <template v-else>
        <control-link
          :to="{ name: 'player' }"
          exact
          class="navbar-item is-justify-content-flex-start is-expanded is-clipped is-size-7 mini-track-link"
          :style="swipeStyle"
        >
          <img
            v-if="queueStore.current.artwork_url"
            :src="queueStore.current.artwork_url"
            class="mini-cover mr-2"
            alt=""
          />
          <div class="is-text-clipped">
            <strong v-text="queueStore.current.title || $t('page.player.title')" />
            <br />
            <span
              v-if="miniLyricText"
              class="mini-lyric-active"
              v-text="miniLyricText"
            />
            <span v-else v-text="metadata" />
          </div>
        </control-link>

        <control-player-previous class="navbar-item is-hidden-mobile" />
        <control-player-play class="navbar-item" />
        <control-player-next class="navbar-item" />
        <a
          class="navbar-item is-hidden-mobile"
          :title="$t('player.button.toggle-lyrics')"
          @click="openPlayerWithLyrics"
        >
          <mdicon class="icon" name="script-text-play" size="16" />
        </a>
      </template>

      <a class="navbar-item" @click="uiStore.togglePlayerMenu">
        <mdicon
          class="icon"
          :name="uiStore.showPlayerMenu ? 'chevron-down' : 'chevron-up'"
        />
      </a>

      <div
        class="dropdown is-up is-right"
        :class="{ 'is-active': uiStore.showPlayerMenu }"
      >
        <div class="dropdown-menu is-mobile">
          <div class="dropdown-content">
            <div class="dropdown-item pt-0">
              <control-main-volume />
              <control-output-volume
                v-for="output in outputsStore.outputs"
                :key="output.id"
                :output="output"
              />
              <control-stream-volume />
            </div>
            <hr class="dropdown-divider" />
            <div class="dropdown-item is-flex is-justify-content-center">
              <div class="buttons has-addons">
                <control-player-repeat class="button" />
                <control-player-shuffle class="button" />
                <control-player-consume class="button" />
                <control-player-lyrics class="button" />
              </div>
            </div>
          </div>
        </div>
      </div>
    </div>
  </nav>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import ControlLink from '@/components/ControlLink.vue'
import ControlMainVolume from '@/components/ControlMainVolume.vue'
import ControlOutputVolume from '@/components/ControlOutputVolume.vue'
import ControlPlayerConsume from '@/components/ControlPlayerConsume.vue'
import ControlPlayerLyrics from '@/components/ControlPlayerLyrics.vue'
import ControlPlayerNext from '@/components/ControlPlayerNext.vue'
import ControlPlayerPlay from '@/components/ControlPlayerPlay.vue'
import ControlPlayerPrevious from '@/components/ControlPlayerPrevious.vue'
import ControlPlayerRepeat from '@/components/ControlPlayerRepeat.vue'
import ControlPlayerShuffle from '@/components/ControlPlayerShuffle.vue'
import ControlStreamVolume from '@/components/ControlStreamVolume.vue'
import { findActiveVerseIndex } from '@/lib/LyricsParser'
import { useBottomSwipe } from '@/lib/BottomSwipe'
import { useOutputsStore } from '@/stores/outputs'
import { usePlayerStore } from '@/stores/player'
import { useQueueStore } from '@/stores/queue'
import { useUIStore } from '@/stores/ui'

const TICK_MS = 250

const route = useRoute()
const router = useRouter()
const outputsStore = useOutputsStore()
const playerStore = usePlayerStore()
const queueStore = useQueueStore()
const uiStore = useUIStore()

const nowClock = ref(performance.now())
let timerId = null

const {
  onClickCapture,
  onTouchCancel,
  onTouchEnd,
  onTouchMove,
  onTouchStart,
  swipeOffsetX,
  tracking
} = useBottomSwipe(queueStore, uiStore)

const swipeStyle = computed(() => {
  if (tracking.value) {
    return {
      transform: `translateX(${swipeOffsetX.value}px)`,
      transition: 'none'
    }
  }
  return {
    transform: 'translateX(0)',
    transition: 'transform 0.2s ease'
  }
})

const isPlayerPage = computed(() => route.name === 'player')

const liveProgressMs = computed(() => {
  if (playerStore.isPlaying) {
    return (
      playerStore.serverProgressMs +
      Math.max(0, nowClock.value - playerStore.progressSyncAt)
    )
  }
  return playerStore.serverProgressMs
})

const progressPercent = computed(() => {
  const total = queueStore.current?.length_ms || playerStore.item_length_ms
  if (!total) {
    return 0
  }
  return Math.min(100, Math.max(0, (liveProgressMs.value / total) * 100))
})

const miniLyricText = computed(() => {
  if (!uiStore.miniBarLyrics || !playerStore.parsedLyrics.synchronised) {
    return ''
  }
  const { verses } = playerStore.parsedLyrics
  const idx = findActiveVerseIndex(verses, liveProgressMs.value)
  if (idx < 0) {
    return ''
  }
  return verses[idx].text
})

const metadata = computed(() => {
  const { current } = queueStore
  return [current.artist, current.album].filter(Boolean).join(' - ')
})

const openPlayerWithLyrics = () => {
  if (!playerStore.showLyrics) {
    playerStore.toggleShowLyrics()
  }
  router.push({ name: 'player' })
}

onMounted(() => {
  timerId = window.setInterval(() => {
    if (playerStore.isPlaying) {
      nowClock.value = performance.now()
    }
  }, TICK_MS)
})

onBeforeUnmount(() => {
  if (timerId) {
    window.clearInterval(timerId)
    timerId = null
  }
})
</script>

<style scoped>
.is-text-clipped {
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.mini-progress-track {
  position: absolute;
  top: 0;
  left: 0;
  right: 0;
  height: 2px;
  background: rgba(255, 255, 255, 0.12);
  pointer-events: none;
  z-index: 2;
}

.mini-progress-fill {
  height: 100%;
  background: #31c27c;
  transition: width 0.25s linear;
}

.mini-track-link {
  width: auto !important;
  min-width: 0;
}

.mini-cover {
  width: 2.1rem;
  height: 2.1rem;
  border-radius: 0.3rem;
  object-fit: cover;
  flex-shrink: 0;
}

.mini-lyric-active {
  color: #31c27c;
  font-weight: 600;
}

.queue-entry {
  position: relative;
}

.queue-badge {
  position: absolute;
  top: 0.45rem;
  right: 0.25rem;
  background: #31c27c;
  color: #fff;
  font-size: 0.6rem;
  line-height: 1;
  padding: 0.12rem 0.28rem;
  border-radius: 999px;
  font-weight: 700;
}
</style>
