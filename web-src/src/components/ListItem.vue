<template>
  <div v-if="!isItem" class="py-5">
    <div class="media-content">
      <span
        :id="`index_${index}`"
        class="tag is-small has-text-weight-bold"
        v-text="index"
      />
    </div>
  </div>
  <div
    v-else
    class="media is-align-items-center mb-0"
    :class="{
      'is-clickable': isPlayable,
      'is-current-track': isCurrent,
      'is-not-allowed': !isPlayable
    }"
    @click="open"
  >
    <mdicon
      v-if="icon"
      class="media-left icon"
      :class="{ 'has-text-success': isCurrent }"
      :name="icon"
    />
    <control-image
      v-if="image"
      :url="image.url"
      :caption="image.caption"
      class="media-left is-small"
    />
    <div class="media-content">
      <div
        v-for="(line, position) in lines"
        :key="position"
        :class="{
          'has-text-grey': !isCurrent && (position !== 0 || isRead) && isPlayable,
          'has-text-grey-light': !isPlayable,
          'has-text-success': isCurrent && position === 0,
          'has-text-weight-bold': position !== 2,
          'is-size-6': position === 0,
          'is-size-7': position !== 0
        }"
        v-text="line"
      />
      <div v-if="!isPlayable" class="is-size-7 has-text-grey">
        <slot name="reason" />
      </div>
    </div>
    <div v-if="progress" class="media-right">
      <control-progress :value="progress" />
    </div>
    <div class="media-right is-flex is-align-items-center actions-group">
      <slot name="actions" />
      <a @click.prevent.stop="openDetails">
        <mdicon class="icon has-text-grey" name="dots-vertical" size="16" />
      </a>
    </div>
  </div>
</template>

<script setup>
import ControlImage from '@/components/ControlImage.vue'
import ControlProgress from '@/components/ControlProgress.vue'

defineProps({
  icon: { default: null, type: String },
  image: { default: null, type: Object },
  index: { default: null, type: [String, Number] },
  isCurrent: { default: false, type: Boolean },
  isItem: { default: true, type: Boolean },
  isPlayable: { default: true, type: Boolean },
  isRead: { default: false, type: Boolean },
  lines: { default: null, type: Array },
  progress: { default: null, type: Number }
})

const emit = defineEmits(['open', 'openDetails'])

const open = () => emit('open')
const openDetails = () => emit('openDetails')
</script>

<style scoped>
.is-not-allowed {
  cursor: not-allowed;
}
.is-current-track {
  background: rgba(49, 194, 124, 0.08);
  border-radius: 0.4rem;
}
.actions-group {
  gap: 0.5rem;
}
</style>
