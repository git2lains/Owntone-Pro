<template>
  <div class="artist-search-wrap mb-4">
    <div class="control has-icons-left has-icons-right">
      <input
        :value="query"
        class="input is-rounded"
        type="text"
        :placeholder="$t('page.artists.search-placeholder')"
        @input="$emit('update:query', $event.target.value)"
        @focus="showSuggestions = true"
        @blur="hideDelayed"
        @keyup.enter="openFirst"
      />
      <mdicon class="icon is-left" name="magnify" size="18" />
      <a
        v-if="query"
        class="icon is-right is-clickable"
        @mousedown.prevent="$emit('update:query', '')"
      >
        <mdicon name="close" size="16" />
      </a>
    </div>
    <div
      v-if="showSuggestions && query.trim() && suggestions.length > 0"
      class="artist-suggestions"
    >
      <a
        v-for="item in suggestions"
        :key="item.id"
        class="artist-suggestion-item"
        @mousedown.prevent="choose(item)"
      >
        <artist-avatar
          :artwork-url="item.artwork_url"
          :name="item.name"
          size="sm"
        />
        <span class="suggestion-name" v-text="item.name" />
        <span
          class="is-size-7 has-text-grey ml-auto"
          v-text="$t('data.tracks', { count: item.track_count }, item.track_count)"
        />
      </a>
    </div>
  </div>
</template>

<script setup>
import ArtistAvatar from '@/components/ArtistAvatar.vue'
import { ref } from 'vue'

const props = defineProps({
  query: { default: '', type: String },
  suggestions: { default: () => [], type: Array }
})

const emit = defineEmits(['select', 'update:query'])

const showSuggestions = ref(false)

const choose = (item) => {
  showSuggestions.value = false
  emit('select', item)
}

const openFirst = () => {
  if (props.suggestions.length > 0) {
    choose(props.suggestions[0])
  }
}

const hideDelayed = () => {
  window.setTimeout(() => {
    showSuggestions.value = false
  }, 150)
}
</script>

<style scoped>
.artist-search-wrap {
  position: relative;
  max-width: 420px;
}
.artist-suggestions {
  position: absolute;
  top: calc(100% + 4px);
  left: 0;
  right: 0;
  z-index: 20;
  background: var(--bulma-scheme-main);
  border: 1px solid var(--bulma-border);
  border-radius: 10px;
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.16);
  overflow: hidden;
}
.artist-suggestion-item {
  display: flex;
  align-items: center;
  gap: 0.65rem;
  padding: 0.5rem 0.85rem;
  color: var(--bulma-text);
  transition: background 0.15s ease;
}
.artist-suggestion-item:hover {
  background: rgba(49, 194, 124, 0.1);
}
.suggestion-name {
  font-weight: 500;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
</style>
