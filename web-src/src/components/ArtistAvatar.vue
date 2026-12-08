<template>
  <div class="artist-avatar" :class="`is-${size}`">
    <img
      v-if="showImage"
      :src="artworkUrl"
      :alt="name"
      class="artist-avatar-img"
      decoding="async"
      loading="lazy"
      @error="failed = true"
    />
    <div v-else class="artist-avatar-fallback" :style="fallbackStyle">
      <span v-text="initialChar" />
    </div>
  </div>
</template>

<script setup>
import { computed, ref, watch } from 'vue'

const PALETTE = [
  ['#2b5876', '#4e4376'],
  ['#134e5e', '#71b280'],
  ['#3a1c71', '#d76d77'],
  ['#0f2027', '#2c5364'],
  ['#1d4350', '#a43931'],
  ['#42275a', '#734b6d']
]

const props = defineProps({
  artworkUrl: { default: '', type: String },
  name: { default: '', type: String },
  size: { default: 'lg', type: String }
})

const failed = ref(false)

watch(
  () => props.artworkUrl,
  () => {
    failed.value = false
  }
)

const showImage = computed(() => Boolean(props.artworkUrl) && !failed.value)

const initialChar = computed(() => {
  const trimmed = String(props.name || '').trim()
  if (!trimmed) {
    return '♪'
  }
  return trimmed.charAt(0).toUpperCase()
})

const fallbackStyle = computed(() => {
  const text = String(props.name || '')
  let hash = 0
  for (let i = 0; i < text.length; i += 1) {
    hash = (hash * 31 + text.charCodeAt(i)) % PALETTE.length
  }
  const [from, to] = PALETTE[Math.abs(hash) % PALETTE.length]
  return {
    background: `linear-gradient(135deg, ${from} 0%, ${to} 100%)`
  }
})
</script>

<style scoped>
.artist-avatar {
  position: relative;
  border-radius: 50%;
  overflow: hidden;
  background: var(--bulma-scheme-main-ter);
  flex-shrink: 0;
}
.artist-avatar.is-lg {
  width: 100%;
  max-width: 164px;
  aspect-ratio: 1 / 1;
  margin: 0 auto;
  box-shadow: 0 6px 18px rgba(0, 0, 0, 0.14);
}
.artist-avatar.is-md {
  width: 88px;
  height: 88px;
  box-shadow: 0 6px 18px rgba(0, 0, 0, 0.16);
}
.artist-avatar.is-sm {
  width: 32px;
  height: 32px;
}
.artist-avatar-img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
  transition: transform 0.25s ease;
}
.artist-avatar-fallback {
  width: 100%;
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: center;
  color: #ffffff;
  font-weight: 700;
}
.is-lg .artist-avatar-fallback {
  font-size: 2.5rem;
}
.is-md .artist-avatar-fallback {
  font-size: 1.75rem;
}
.is-sm .artist-avatar-fallback {
  font-size: 0.85rem;
}
</style>
