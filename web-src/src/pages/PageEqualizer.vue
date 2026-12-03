<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: $t('page.equalizer.title') }" />
    </template>
    <template #content>
      <div class="eq-card">
        <div class="eq-topbar mb-3">
          <label class="eq-toggle">
            <input
              :checked="eqStore.enabled"
              type="checkbox"
              class="is-hidden"
              @change="eqStore.setEnabled($event.target.checked)"
            />
            <span class="eq-toggle-track">
              <span class="eq-toggle-knob" />
            </span>
            <span class="eq-toggle-text" v-text="statusLabel" />
          </label>
          <button
            class="button is-small is-rounded eq-reset-btn"
            @click="eqStore.resetAll()"
          >
            <span v-text="$t('page.equalizer.reset')" />
          </button>
        </div>

        <p
          class="is-size-7 has-text-grey mb-4"
          v-text="$t('page.equalizer.info')"
        />

        <equalizer-presets
          :current="eqStore.currentPreset"
          @select="eqStore.applyPreset($event)"
        />

        <div class="eq-bands-wrap mb-5" :class="{ 'is-bypass': !eqStore.enabled }">
          <div class="eq-zero-line" />
          <div class="eq-bands">
            <div
              v-for="(freq, idx) in eqStore.frequencies"
              :key="freq"
              class="eq-band"
            >
              <span class="eq-band-gain" v-text="formatGain(eqStore.bands[idx])" />
              <equalizer-slider
                :label="formatFreq(freq)"
                :max="MAX_GAIN"
                :min="-MAX_GAIN"
                :step="0.5"
                :value="eqStore.bands[idx]"
                vertical
                @reset="eqStore.setBand(idx, 0)"
                @update:value="eqStore.setBand(idx, $event)"
              />
              <span class="eq-band-freq" v-text="formatFreq(freq)" />
            </div>
          </div>
        </div>

        <div
          class="eq-effects-grid"
          :class="{ 'is-bypass': !eqStore.enabled }"
        >
          <div
            v-for="eff in EQ_EFFECT_ITEMS"
            :key="eff.key"
            class="eq-effect-row"
          >
            <span class="eq-effect-label" v-text="$t(eff.labelKey)" />
            <equalizer-slider
              :label="$t(eff.labelKey)"
              :max="eff.max"
              :min="eff.min"
              :step="eff.step"
              :value="eqStore[eff.key]"
              @reset="eff.resettable && eqStore.setEffect(eff.key, 0)"
              @update:value="eqStore.setEffect(eff.key, $event)"
            />
            <span
              class="eq-effect-val"
              v-text="formatEffectVal(eqStore[eff.key], eff.bipolar)"
            />
          </div>
        </div>

        <div
          class="eq-preamp-row mt-4"
          :class="{ 'is-bypass': !eqStore.enabled }"
        >
          <span
            class="eq-effect-label"
            v-text="$t('page.equalizer.preamp')"
          />
          <equalizer-slider
            :label="$t('page.equalizer.preamp')"
            :max="MAX_GAIN"
            :min="-MAX_GAIN"
            :step="0.5"
            :value="eqStore.preamp"
            @reset="eqStore.setPreamp(0)"
            @update:value="eqStore.setPreamp($event)"
          />
          <span
            class="eq-effect-val"
            v-text="`${formatGain(eqStore.preamp)} dB`"
          />
        </div>
      </div>
    </template>
  </content-with-heading>
</template>

<script setup>
import { EQ_EFFECT_ITEMS, useEqualizerStore } from '@/stores/equalizer'
import { computed, onMounted } from 'vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import EqualizerPresets from '@/components/EqualizerPresets.vue'
import EqualizerSlider from '@/components/EqualizerSlider.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import { useI18n } from 'vue-i18n'

const MAX_GAIN = 12
const eqStore = useEqualizerStore()
const { t } = useI18n()

const statusLabel = computed(() => {
  if (eqStore.enabled) {
    return t('page.equalizer.enabled')
  }
  return t('page.equalizer.disabled')
})

const formatFreq = (freq) => {
  if (freq >= 1000) {
    return `${freq / 1000}k`
  }
  return String(freq)
}

const formatGain = (gain) => {
  const num = Number(gain) || 0
  let prefix = ''
  if (num > 0) {
    prefix = '+'
  }
  return `${prefix}${num.toFixed(1)}`
}

const formatEffectVal = (value, bipolar) => {
  const num = Math.round(Number(value) || 0)
  if (!bipolar) {
    return `${num}%`
  }
  if (num === 0) {
    return '0'
  }
  if (num < 0) {
    return `L${Math.abs(num)}`
  }
  return `R${num}`
}

onMounted(() => {
  eqStore.load()
})
</script>

<style scoped>
.eq-card {
  max-width: 680px;
}
.eq-topbar {
  display: flex;
  align-items: center;
  gap: 0.75rem;
}
.eq-toggle {
  display: inline-flex;
  align-items: center;
  gap: 0.6rem;
  cursor: pointer;
  user-select: none;
}
.eq-toggle-track {
  position: relative;
  display: inline-block;
  width: 2.5rem;
  height: 1.35rem;
  border-radius: 999px;
  background: var(--bulma-border);
  transition: background 0.2s ease;
}
.eq-toggle-knob {
  position: absolute;
  top: 2px;
  left: 2px;
  width: calc(1.35rem - 4px);
  height: calc(1.35rem - 4px);
  border-radius: 50%;
  background: #ffffff;
  box-shadow: 0 1px 3px rgba(0, 0, 0, 0.25);
  transition: transform 0.2s ease;
}
.eq-toggle input:checked + .eq-toggle-track {
  background: #1ed760;
}
.eq-toggle input:checked + .eq-toggle-track .eq-toggle-knob {
  transform: translateX(1.15rem);
}
.eq-toggle-text {
  font-size: 0.875rem;
  font-weight: 500;
}
.eq-reset-btn {
  margin-left: auto;
}
.eq-bands-wrap {
  position: relative;
  transition: opacity 0.2s ease;
}
.eq-zero-line {
  position: absolute;
  left: 0;
  right: 0;
  top: calc(1.25rem + 0.45rem + 85px);
  border-top: 1px dashed var(--bulma-border);
  opacity: 0.65;
  pointer-events: none;
}
.eq-bands {
  display: flex;
  justify-content: space-between;
  gap: 0.25rem;
}
.is-bypass {
  opacity: 0.48;
}
.eq-band {
  display: flex;
  flex: 1;
  flex-direction: column;
  align-items: center;
  gap: 0.45rem;
}
.eq-band-gain {
  font-size: 0.7rem;
  font-variant-numeric: tabular-nums;
  line-height: 1.25rem;
  height: 1.25rem;
  color: var(--bulma-text-weak);
}
.eq-band-freq {
  font-size: 0.8rem;
  color: var(--bulma-text);
}
.eq-effects-grid {
  display: grid;
  grid-template-columns: repeat(2, 1fr);
  column-gap: 2rem;
  row-gap: 0.9rem;
  transition: opacity 0.2s ease;
}
.eq-effect-row,
.eq-preamp-row {
  display: flex;
  align-items: center;
  gap: 0.75rem;
  transition: opacity 0.2s ease;
}
.eq-effect-label {
  width: 4.5rem;
  flex-shrink: 0;
  font-size: 0.82rem;
  color: var(--bulma-text);
}
.eq-effect-val {
  width: 3.1rem;
  flex-shrink: 0;
  text-align: right;
  font-size: 0.75rem;
  font-variant-numeric: tabular-nums;
  color: var(--bulma-text-weak);
}
@media screen and (max-width: 640px) {
  .eq-effects-grid {
    grid-template-columns: 1fr;
  }
}
</style>
