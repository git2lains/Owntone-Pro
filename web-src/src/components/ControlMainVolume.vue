<template>
  <div class="media is-align-items-center mb-0">
    <div class="media-left">
      <button class="button is-small" @click="toggle">
        <mdicon class="icon" :name="icon" />
      </button>
    </div>
    <div class="media-content">
      <div class="is-size-7 is-uppercase" v-text="$t('navigation.volume')" />
      <control-slider
        v-model:value="playerStore.volume"
        :max="100"
        @change="changeVolume"
      />
    </div>
  </div>
</template>

<script setup>
import { computed, ref, watch } from 'vue'
import ControlSlider from '@/components/ControlSlider.vue'
import player from '@/api/player'
import { usePlayerStore } from '@/stores/player'

const DEFAULT_UNMUTE_VOLUME = 50

const playerStore = usePlayerStore()
const lastVolume = ref(playerStore.volume || DEFAULT_UNMUTE_VOLUME)

const icon = computed(
  () => (playerStore.isMuted && 'volume-off') || 'volume-high'
)

watch(
  () => playerStore.volume,
  (newVolume) => {
    if (newVolume > 0) {
      lastVolume.value = newVolume
    }
  },
  { immediate: true }
)

const changeVolume = () => {
  player.setVolume(playerStore.volume)
}

const toggle = () => {
  let targetVolume = 0
  if (playerStore.isMuted) {
    targetVolume = lastVolume.value || DEFAULT_UNMUTE_VOLUME
  }
  playerStore.volume = targetVolume
  changeVolume()
}
</script>
