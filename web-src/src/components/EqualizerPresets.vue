<template>
  <div class="eq-presets mb-5">
    <button
      v-for="name in EQ_PRESET_ORDER"
      :key="name"
      type="button"
      class="eq-preset-btn"
      :class="{ 'is-active': current === name }"
      @click="$emit('select', name)"
    >
      <span v-text="$t(`page.equalizer.presets.${name}`)" />
      <span
        v-if="current === name"
        class="eq-preset-check"
        aria-hidden="true"
      >
        ✓
      </span>
    </button>
  </div>
</template>

<script setup>
import { EQ_PRESET_ORDER } from '@/stores/equalizer'

defineProps({
  current: { required: true, type: String }
})

defineEmits(['select'])
</script>

<style scoped>
.eq-presets {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 0.6rem;
}
.eq-preset-btn {
  position: relative;
  overflow: hidden;
  height: 2.25rem;
  border: 1px solid var(--bulma-border);
  border-radius: 4px;
  background: var(--bulma-scheme-main-bis);
  color: var(--bulma-text);
  font-size: 0.85rem;
  cursor: pointer;
  transition: border-color 0.15s ease, color 0.15s ease, background 0.15s ease;
}
.eq-preset-btn:hover {
  border-color: #31c27c;
}
.eq-preset-btn.is-active {
  border-color: #31c27c;
  color: #31c27c;
  font-weight: 600;
  background: rgba(49, 194, 124, 0.08);
}
.eq-preset-check {
  position: absolute;
  right: 0;
  bottom: 0;
  width: 18px;
  height: 16px;
  background: #31c27c;
  color: #ffffff;
  font-size: 10px;
  line-height: 17px;
  text-align: center;
  border-top-left-radius: 4px;
}
@media screen and (max-width: 640px) {
  .eq-presets {
    grid-template-columns: repeat(3, 1fr);
  }
}
</style>
