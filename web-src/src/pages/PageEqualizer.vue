<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: $t('page.equalizer.title') }" />
    </template>
    <template #content>
      <div class="eq-page">
        <div class="is-flex is-align-items-center mb-3">
          <label class="switch-row">
            <input v-model="enabled" type="checkbox" @change="push" />
            <span class="ml-2" v-text="$t('page.equalizer.enabled')" />
          </label>
          <button class="button is-small ml-auto" @click="reset">
            <span v-text="$t('page.equalizer.reset')" />
          </button>
        </div>
        <p class="is-size-7 has-text-grey mb-3" v-text="$t('page.equalizer.info')" />

        <div class="presets mb-4">
          <button
            v-for="name in presetNames"
            :key="name"
            class="button is-small preset-btn"
            :class="{ 'is-active-preset': currentPreset === name }"
            @click="applyPreset(name)"
          >
            <span v-text="$t(`page.equalizer.presets.${name}`)" />
          </button>
        </div>

        <div class="bands" :class="{ 'is-disabled': !enabled }">
          <div v-for="(freq, i) in frequencies" :key="freq" class="band">
            <span class="gain" v-text="formatGain(bands[i])" />
            <input
              class="vslider"
              type="range"
              :min="-MAX"
              :max="MAX"
              step="0.5"
              :value="bands[i]"
              @input="setBand(i, $event.target.valueAsNumber)"
              @dblclick="setBand(i, 0)"
            />
            <span class="freq" v-text="formatFreq(freq)" />
          </div>
        </div>

        <div class="preamp mt-5">
          <span class="is-size-7 mr-3" v-text="$t('page.equalizer.preamp')" />
          <input
            class="hslider"
            type="range"
            :min="-MAX"
            :max="MAX"
            step="0.5"
            :value="preamp"
            @input="setPreamp($event.target.valueAsNumber)"
          />
          <span class="is-size-7 ml-3 gain" v-text="formatGain(preamp)" />
        </div>
      </div>
    </template>
  </content-with-heading>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import equalizer from '@/api/equalizer'

const MAX = 12
const DEFAULT_FREQS = [31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]

// Gains in dB for 31, 62, 125, 250, 500, 1k, 2k, 4k, 8k, 16k
const PRESETS = {
  ballad: [2, 3, 1, 0, -1, 0, 1, 2, 3, 2],
  blues: [3, 2, 0, -2, -1, 1, 3, 3, 4, 5],
  classical: [0, 0, 0, 0, 0, 0, -4, -4, -4, -6],
  country: [-1, 0, 0, 2, 3, 3, 2, 1, 2, 2],
  dance: [6, 4, 2, 0, 0, -3, -4, -4, 0, 0],
  electronic: [4, 4, 1, 0, -2, 2, 1, 1, 4, 5],
  flat: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
  jazz: [4, 3, 1, 2, -2, -2, 0, 1, 3, 4],
  pop: [-1.5, -1, 0, 2, 4, 4, 2, 0, -1, -1.5],
  rock: [5, 4, 2, -1, -2, -1, 2, 4, 5, 5],
  vocal: [-3, -3, -2, 1, 4, 4, 3, 1, 0, -1]
}
const presetNames = [
  'flat',
  ...Object.keys(PRESETS).filter((name) => name !== 'flat'),
  'custom'
]

const enabled = ref(false)
const preamp = ref(0)
const bands = ref(Array(10).fill(0))
const frequencies = ref(DEFAULT_FREQS)
let timer = null

const currentPreset = computed(() => {
  if (!enabled.value) {
    return 'flat'
  }
  const found = Object.entries(PRESETS).find(([, gains]) =>
    gains.every((g, i) => Math.abs(g - bands.value[i]) < 0.01)
  )
  return found?.[0] ?? 'custom'
})

const formatFreq = (f) => (f >= 1000 && `${f / 1000}k`) || String(f)
const formatGain = (g) => `${(g > 0 && '+') || ''}${Number(g).toFixed(1)}`

const push = () => {
  clearTimeout(timer)
  timer = setTimeout(() => {
    equalizer
      .update({
        bands: bands.value,
        enabled: enabled.value,
        preamp: preamp.value
      })
      .catch(() => null)
  }, 120)
}

const setBand = (i, value) => {
  const next = [...bands.value]
  next[i] = value
  bands.value = next
  // Adjusting any band implicitly turns the equalizer on
  enabled.value = true
  push()
}

const setPreamp = (value) => {
  preamp.value = value
  push()
}

const applyPreset = (name) => {
  if (name === 'flat') {
    enabled.value = false
    bands.value = [...PRESETS.flat]
  } else if (name !== 'custom') {
    enabled.value = true
    bands.value = [...PRESETS[name]]
  }
  push()
}

const reset = () => {
  bands.value = [...PRESETS.flat]
  preamp.value = 0
  push()
}

onMounted(async () => {
  try {
    const { data } = await equalizer.get()
    enabled.value = Boolean(data.enabled)
    preamp.value = Number(data.preamp) || 0
    bands.value = data.bands
    frequencies.value = data.frequencies || DEFAULT_FREQS
  } catch {
    // Keep defaults when the backend does not support the equalizer
  }
})

onBeforeUnmount(() => clearTimeout(timer))
</script>

<style scoped>
.eq-page {
  max-width: 640px;
}
.switch-row {
  display: inline-flex;
  align-items: center;
  cursor: pointer;
}
.presets {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 0.5rem;
}
.preset-btn.is-active-preset {
  border-color: #31c27c;
  color: #31c27c;
}
.bands {
  display: flex;
  justify-content: space-between;
  gap: 0.25rem;
}
.bands.is-disabled {
  opacity: 0.5;
}
.band {
  display: flex;
  flex: 1;
  flex-direction: column;
  align-items: center;
  gap: 0.5rem;
}
.gain {
  font-size: 0.7rem;
  font-variant-numeric: tabular-nums;
  min-height: 1rem;
}
.freq {
  font-size: 0.8rem;
}
.vslider {
  writing-mode: vertical-lr;
  direction: rtl;
  width: 1.5rem;
  height: 180px;
  accent-color: #31c27c;
}
.preamp {
  display: flex;
  align-items: center;
}
.hslider {
  flex: 1;
  accent-color: #31c27c;
}
</style>