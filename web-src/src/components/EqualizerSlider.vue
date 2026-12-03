<template>
  <div
    class="eq-slider"
    :class="{ 'is-vertical': vertical, 'is-horizontal': !vertical }"
    @dblclick="$emit('reset')"
  >
    <div class="eq-track-bg" />
    <div class="eq-track-fill" :style="fillStyle" />
    <div class="eq-thumb" :style="thumbStyle" />
    <input
      class="eq-input"
      type="range"
      :min="min"
      :max="max"
      :step="step"
      :value="value"
      :aria-label="label"
      @input="$emit('update:value', $event.target.valueAsNumber)"
    />
  </div>
</template>

<script setup>
import { computed } from 'vue'

const props = defineProps({
  label: { default: '', type: String },
  max: { required: true, type: Number },
  min: { required: true, type: Number },
  step: { default: 1, type: Number },
  value: { required: true, type: Number },
  vertical: { default: false, type: Boolean }
})

defineEmits(['reset', 'update:value'])

const ratio = computed(() => {
  const span = props.max - props.min
  if (span <= 0) {
    return 0
  }
  return Math.max(0, Math.min(1, (props.value - props.min) / span))
})

const fillStyle = computed(() => {
  const expr = `calc(8px + (100% - 16px) * ${ratio.value})`
  if (props.vertical) {
    return { height: expr }
  }
  return { width: expr }
})

const thumbStyle = computed(() => {
  const expr = `calc(8px + (100% - 16px) * ${ratio.value})`
  if (props.vertical) {
    return { bottom: expr }
  }
  return { left: expr }
})
</script>

<style scoped>
.eq-slider {
  position: relative;
  display: flex;
  cursor: pointer;
}
.eq-slider.is-vertical {
  width: 28px;
  height: 170px;
  justify-content: center;
}
.eq-slider.is-horizontal {
  flex: 1;
  height: 22px;
  align-items: center;
}
.eq-track-bg,
.eq-track-fill {
  position: absolute;
  border-radius: 2px;
}
.eq-track-bg {
  background: var(--bulma-border);
}
.eq-track-fill {
  background: #1ed760;
}
.is-vertical .eq-track-bg {
  top: 0;
  bottom: 0;
  width: 4px;
}
.is-vertical .eq-track-fill {
  bottom: 0;
  width: 4px;
}
.is-horizontal .eq-track-bg {
  left: 0;
  right: 0;
  height: 4px;
}
.is-horizontal .eq-track-fill {
  left: 0;
  height: 4px;
}
.eq-thumb {
  position: absolute;
  width: 16px;
  height: 16px;
  border-radius: 50%;
  background: #ffffff;
  border: 1px solid rgba(0, 0, 0, 0.16);
  box-shadow: 0 1px 4px rgba(0, 0, 0, 0.22);
  pointer-events: none;
}
.is-vertical .eq-thumb {
  margin-bottom: -8px;
}
.is-horizontal .eq-thumb {
  margin-left: -8px;
}
.eq-input {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  margin: 0;
  opacity: 0;
  cursor: pointer;
}
.is-vertical .eq-input {
  writing-mode: vertical-lr;
  direction: rtl;
}
</style>
