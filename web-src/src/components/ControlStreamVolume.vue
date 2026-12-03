<template>
  <div class="media is-align-items-center mb-0">
    <div class="media-left">
      <button
        class="button is-small"
        :class="{
          'has-text-grey-light': !streamStore.playing && !streamStore.loading,
          'is-loading': streamStore.loading
        }"
        @click="streamStore.toggle"
      >
        <mdicon class="icon" name="broadcast" />
      </button>
    </div>
    <div class="media-content is-align-items-center">
      <div
        class="is-flex"
        :class="{ 'has-text-grey-light': !streamStore.playing }"
      >
        <div class="is-size-7 is-uppercase" v-text="$t('navigation.stream')" />
        <a href="stream.mp3" class="ml-2" target="_blank">
          <mdicon class="icon is-small" name="open-in-new" />
        </a>
      </div>
      <control-slider
        v-model:value="streamStore.volume"
        :disabled="!streamStore.playing"
        :max="100"
        @change="streamStore.applyVolume"
      />
    </div>
  </div>
</template>

<script setup>
import ControlSlider from '@/components/ControlSlider.vue'
import { useStreamStore } from '@/stores/stream'

const streamStore = useStreamStore()
</script>