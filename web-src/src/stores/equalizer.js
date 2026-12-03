import { defineStore } from 'pinia'
import equalizer from '@/api/equalizer'

const DEFAULT_FREQS = [31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]
const SAVE_DEBOUNCE_MS = 100

// Preset keys sorted alphabetically to comply with ESLint sort-keys; UI order is defined separately.
export const EQ_PRESETS = {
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

export const EQ_PRESET_ORDER = [
  'flat',
  'pop',
  'dance',
  'blues',
  'classical',
  'jazz',
  'ballad',
  'electronic',
  'rock',
  'country',
  'vocal',
  'custom'
]

export const EQ_EFFECT_ITEMS = [
  {
    bipolar: false,
    key: 'clarity',
    labelKey: 'page.equalizer.effects.clarity',
    max: 100,
    min: 0,
    resettable: false,
    step: 1
  },
  {
    bipolar: false,
    key: 'bass_boost',
    labelKey: 'page.equalizer.effects.bass-boost',
    max: 100,
    min: 0,
    resettable: false,
    step: 1
  },
  {
    bipolar: false,
    key: 'reverb',
    labelKey: 'page.equalizer.effects.reverb',
    max: 100,
    min: 0,
    resettable: false,
    step: 1
  },
  {
    bipolar: false,
    key: 'dynamic_boost',
    labelKey: 'page.equalizer.effects.dynamic-boost',
    max: 100,
    min: 0,
    resettable: false,
    step: 1
  },
  {
    bipolar: false,
    key: 'surround',
    labelKey: 'page.equalizer.effects.surround',
    max: 100,
    min: 0,
    resettable: false,
    step: 1
  },
  {
    bipolar: true,
    key: 'balance',
    labelKey: 'page.equalizer.effects.balance',
    max: 100,
    min: -100,
    resettable: true,
    step: 1
  }
]

let saveTimer = 0

const buildPayload = (state) => ({
  balance: state.balance,
  bands: state.bands,
  bass_boost: state.bass_boost,
  clarity: state.clarity,
  dynamic_boost: state.dynamic_boost,
  enabled: state.enabled,
  preamp: state.preamp,
  reverb: state.reverb,
  surround: state.surround
})

const pickArray = (value, fallback) => {
  if (Array.isArray(value)) {
    return value
  }
  return fallback
}

const applyStateFromResponse = (store, res) => {
  if (!res || typeof res !== 'object') {
    return
  }
  store.$patch({
    balance: Number(res.balance) || 0,
    bands: pickArray(res.bands, Array(10).fill(0)),
    bass_boost: Number(res.bass_boost) || 0,
    clarity: Number(res.clarity) || 0,
    dynamic_boost: Number(res.dynamic_boost) || 0,
    enabled: Boolean(res.enabled),
    frequencies: pickArray(res.frequencies, [...DEFAULT_FREQS]),
    loaded: true,
    preamp: Number(res.preamp) || 0,
    reverb: Number(res.reverb) || 0,
    surround: Number(res.surround) || 0
  })
}

export const useEqualizerStore = defineStore('EqualizerStore', {
  actions: {
    applyPreset(name) {
      if (name === 'flat') {
        this.enabled = false
        this.bands = [...EQ_PRESETS.flat]
      } else if (name !== 'custom' && EQ_PRESETS[name]) {
        this.enabled = true
        this.bands = [...EQ_PRESETS[name]]
      }
      this.scheduleSave()
    },
    async load() {
      try {
        // Response interceptor in @/api already unwraps response.data
        const res = await equalizer.get()
        applyStateFromResponse(this, res)
      } catch {
        this.loaded = true
      }
    },
    resetAll() {
      this.$patch({
        balance: 0,
        bands: [...EQ_PRESETS.flat],
        bass_boost: 0,
        clarity: 0,
        dynamic_boost: 0,
        preamp: 0,
        reverb: 0,
        surround: 0
      })
      this.scheduleSave()
    },
    scheduleSave() {
      window.clearTimeout(saveTimer)
      saveTimer = window.setTimeout(() => {
        equalizer.update(buildPayload(this)).catch(() => null)
      }, SAVE_DEBOUNCE_MS)
    },
    setBand(index, value) {
      const next = [...this.bands]
      next[index] = value
      this.bands = next
      this.enabled = true
      this.scheduleSave()
    },
    setEffect(key, value) {
      this[key] = value
      this.enabled = true
      this.scheduleSave()
    },
    setEnabled(value) {
      this.enabled = Boolean(value)
      this.scheduleSave()
    },
    setPreamp(value) {
      this.preamp = value
      this.scheduleSave()
    }
  },
  getters: {
    currentPreset(state) {
      if (!state.enabled) {
        return 'flat'
      }
      const found = Object.entries(EQ_PRESETS).find(([, gains]) =>
        gains.every((gain, idx) => Math.abs(gain - state.bands[idx]) < 0.01)
      )
      return found?.[0] ?? 'custom'
    }
  },
  state: () => ({
    balance: 0,
    bands: Array(10).fill(0),
    bass_boost: 0,
    clarity: 0,
    dynamic_boost: 0,
    enabled: false,
    frequencies: [...DEFAULT_FREQS],
    loaded: false,
    preamp: 0,
    reverb: 0,
    surround: 0
  })
})
