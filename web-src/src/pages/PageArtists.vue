<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="heading" />
    </template>
    <template #actions>
      <control-button
        :button="{
          handler: toggleSort,
          icon: 'sort-alphabetical-variant',
          key: sortButtonKey
        }"
      />
    </template>
    <template #content>
      <artist-search
        v-model:query="query"
        :suggestions="suggestions"
        @select="openArtist"
      />

      <div class="artist-alpha-bar mb-5">
        <button
          v-for="letter in ARTIST_ALPHABET"
          :key="letter"
          type="button"
          class="alpha-btn"
          :class="{
            'is-active': selectedLetter === letter,
            'is-empty': letter !== 'ALL' && !availableLetters.has(letter)
          }"
          @click="selectedLetter = letter"
        >
          <span v-text="letterLabel(letter)" />
        </button>
      </div>

      <div
        v-if="loading"
        class="has-text-centered has-text-grey py-6"
        v-text="$t('page.artists.loading')"
      />
      <div
        v-else-if="filteredArtists.length === 0"
        class="has-text-centered has-text-grey py-6"
        v-text="$t('page.artists.empty')"
      />
      <div v-else class="artist-grid">
        <div
          v-for="artist in filteredArtists"
          :key="artist.id"
          class="artist-card"
          @click="openArtist(artist)"
        >
          <artist-avatar
            :artwork-url="artist.artwork_url"
            :name="artist.name"
            size="lg"
          />
          <p class="artist-name mt-3" v-text="artist.name" />
          <p
            class="artist-count is-size-7 has-text-grey"
            v-text="$t('data.tracks', { count: artist.track_count }, artist.track_count)"
          />
        </div>
      </div>
    </template>
  </content-with-heading>
</template>

<script setup>
import {
  ARTIST_ALPHABET,
  getArtistInitial,
  mergeArtistCatalog
} from '@/lib/ArtistIndex'
import { computed, onMounted, ref } from 'vue'
import ArtistAvatar from '@/components/ArtistAvatar.vue'
import ArtistSearch from '@/components/ArtistSearch.vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import library from '@/api/library'
import { useI18n } from 'vue-i18n'
import { useRouter } from 'vue-router'

const router = useRouter()
const { t } = useI18n()

const artists = ref([])
const loading = ref(true)
const query = ref('')
const selectedLetter = ref('ALL')
const sortByCount = ref(true)

const sortButtonKey = computed(() => {
  if (sortByCount.value) {
    return 'page.artists.sort-popular'
  }
  return 'page.artists.sort-name'
})

const artistsWithInitial = computed(() =>
  artists.value.map((item) => ({
    ...item,
    initial: getArtistInitial(item.name)
  }))
)

const availableLetters = computed(
  () => new Set(artistsWithInitial.value.map((item) => item.initial))
)

const matchesQuery = (item, kw) => {
  if (!kw) {
    return true
  }
  return String(item.name || '')
    .toLowerCase()
    .includes(kw)
}

const compareArtists = (a, b) => {
  if (sortByCount.value && b.track_count !== a.track_count) {
    return b.track_count - a.track_count
  }
  return String(a.name || '').localeCompare(String(b.name || ''), 'zh-CN')
}

const filteredArtists = computed(() => {
  const kw = query.value.trim().toLowerCase()
  return artistsWithInitial.value
    .filter((item) => {
      if (selectedLetter.value !== 'ALL' && item.initial !== selectedLetter.value) {
        return false
      }
      return matchesQuery(item, kw)
    })
    .sort(compareArtists)
})

const suggestions = computed(() => {
  const kw = query.value.trim().toLowerCase()
  if (!kw) {
    return []
  }
  return artistsWithInitial.value
    .filter((item) => matchesQuery(item, kw))
    .sort(compareArtists)
    .slice(0, 8)
})

const heading = computed(() => ({
  subtitle: [{ count: filteredArtists.value.length, key: 'data.artists' }],
  title: t('page.artists.title')
}))

const letterLabel = (letter) => {
  if (letter === 'ALL') {
    return t('page.artists.all')
  }
  return letter
}

const openArtist = (artist) => {
  router.push({
    name: 'artist-tracks',
    params: { id: artist.id },
    query: { name: artist.name }
  })
}

const toggleSort = () => {
  sortByCount.value = !sortByCount.value
}

onMounted(async () => {
  loading.value = true
  try {
    const data = await library.artists('music')
    artists.value = mergeArtistCatalog(data?.items || [])
  } catch {
    artists.value = []
  } finally {
    loading.value = false
  }
})
</script>

<style scoped>
.artist-alpha-bar {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 0.25rem 0.45rem;
}
.alpha-btn {
  background: transparent;
  border: 0;
  padding: 0.2rem 0.4rem;
  font-size: 0.85rem;
  color: var(--bulma-text);
  cursor: pointer;
  border-radius: 4px;
  transition: color 0.15s ease, background 0.15s ease;
}
.alpha-btn:hover {
  color: #31c27c;
}
.alpha-btn.is-active {
  color: #31c27c;
  font-weight: 700;
}
.alpha-btn.is-empty {
  opacity: 0.35;
}
.artist-grid {
  display: grid;
  grid-template-columns: repeat(4, minmax(0, 1fr));
  gap: 1.75rem 1.4rem;
}
.artist-card {
  cursor: pointer;
  text-align: center;
  padding: 0.25rem;
}
.artist-card:hover :deep(.artist-avatar-img) {
  transform: scale(1.06);
}
.artist-card:hover .artist-name {
  color: #31c27c;
}
.artist-name {
  font-size: 0.95rem;
  font-weight: 500;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  transition: color 0.15s ease;
}
@media screen and (max-width: 768px) {
  .artist-grid {
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 1.25rem 0.9rem;
  }
}
@media screen and (max-width: 480px) {
  .artist-grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}
</style>
