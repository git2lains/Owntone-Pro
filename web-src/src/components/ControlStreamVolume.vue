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
        class="is-flex is-align-items-center"
        :class="{ 'has-text-grey-light': !streamStore.playing }"
      >
        <div class="is-size-7 is-uppercase" v-text="$t('navigation.stream')" />
        <span
          class="tag is-rounded is-light is-small ml-2"
          v-text="streamSpec.label"
        />
        <a :href="streamHref" class="ml-2" target="_blank">
          <mdicon class="icon is-small" name="open-in-new" />
        </a>
      </div>
      <control-slider
        :value="streamStore.volume"
        :disabled="!streamStore.playing"
        :max="100"
        @update:value="streamStore.setVolume"
      />
    </div>
  </div>
</template>

<script setup>
import ControlSlider from '@/components/ControlSlider.vue'
import { computed } from 'vue'
import { resolveStreamSpec } from '@/lib/AudioQuality'
import { useStreamStore } from '@/stores/stream'
import { useUIStore } from '@/stores/ui'

const streamStore = useStreamStore()
const uiStore = useUIStore()

const streamSpec = computed(() => resolveStreamSpec(uiStore.streamQuality))
const streamHref = computed(() => streamSpec.value.url.replace(/^\//u, ''))
</script>
