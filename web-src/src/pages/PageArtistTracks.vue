<template>
  <content-with-heading>
    <template #heading>
      <div class="artist-hero">
        <artist-avatar
          :artwork-url="artist.artwork_url || ''"
          :name="displayArtistName"
          size="md"
        />
        <div class="artist-hero-meta">
          <pane-title :content="heading" />
        </div>
      </div>
    </template>
    <template #actions>
      <control-button
        :button="{
          handler: uiStore.toggleClickPlayMode,
          icon: 'swap-horizontal',
          key: clickModeKey
        }"
        :class="{ 'is-success is-light': uiStore.clickPlayMode === 'insert' }"
      />
      <control-button
        :button="{
          disabled: rawTracks.length === 0,
          handler: addAllToSonglist,
          icon: 'playlist-plus',
          key: 'songlists.add-to-button'
        }"
      />
      <control-button
        :button="{
          disabled: rawTracks.length === 0,
          handler: () => playAll(true),
          icon: 'shuffle',
          key: 'actions.shuffle'
        }"
      />
      <control-button
        :button="{
          disabled: rawTracks.length === 0,
          handler: () => playAll(false),
          icon: 'play',
          key: 'actions.play-all'
        }"
      />
    </template>
    <template #content>
      <div v-if="rawTracks.length > 8" class="field mb-4" style="max-width: 360px">
        <div class="control has-icons-left">
          <input
            v-model="filterText"
            class="input is-small is-rounded"
            type="text"
            :placeholder="$t('page.artists.filter-tracks')"
          />
          <mdicon class="icon is-small is-left" name="magnify" size="15" />
        </div>
      </div>

      <div
        v-if="loading"
        class="has-text-centered has-text-grey py-6"
        v-text="$t('page.artists.loading')"
      />
      <div
        v-else-if="filteredTracks.length === 0"
        class="has-text-centered has-text-grey py-6"
        v-text="$t('page.artists.no-tracks')"
      />
      <list-tracks
        v-else
        :items="groupedTracks"
        :uris="trackUris"
        icon="music-note"
      />
    </template>
  </content-with-heading>
</template>

<script setup>
import { computed, onMounted, ref, watch } from 'vue'
import ArtistAvatar from '@/components/ArtistAvatar.vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import { GroupedList } from '@/lib/GroupedList'
import ListTracks from '@/components/ListTracks.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import library from '@/api/library'
import { normalizeArtistName } from '@/lib/ArtistIndex'
import queue from '@/api/queue'
import { useI18n } from 'vue-i18n'
import { useRoute } from 'vue-router'
import { useSonglistsStore } from '@/stores/songlists'
import { useUIStore } from '@/stores/ui'

const route = useRoute()
const songlistsStore = useSonglistsStore()
const uiStore = useUIStore()
const { t } = useI18n()

const artist = ref({})
const rawTracks = ref([])
const loading = ref(true)
const filterText = ref('')

const clickModeKey = computed(() => {
  if (uiStore.clickPlayMode === 'insert') {
    return 'actions.mode-insert'
  }
  return 'actions.mode-replace'
})

const filteredTracks = computed(() => {
  const kw = filterText.value.trim().toLowerCase()
  if (!kw) {
    return rawTracks.value
  }
  return rawTracks.value.filter(
    (item) =>
      String(item.title || '')
        .toLowerCase()
        .includes(kw) ||
      String(item.album || '')
        .toLowerCase()
        .includes(kw) ||
      String(item.artist || '')
        .toLowerCase()
        .includes(kw)
  )
})

const groupedTracks = computed(
  () =>
    new GroupedList({
      items: filteredTracks.value,
      total: filteredTracks.value.length
    })
)

const trackUris = computed(() =>
  filteredTracks.value.map((item) => item.uri).join(',')
)

const displayArtistName = computed(() => {
  const queryName = String(route.query.name || '').trim()
  if (queryName) {
    return queryName
  }
  return normalizeArtistName(artist.value.name) || t('page.artists.title')
})

const albumCount = computed(() => {
  const uniqueAlbums = new Set(
    rawTracks.value
      .map((item) => item.album_id || item.album)
      .filter(Boolean)
  )
  if (uniqueAlbums.size > 0) {
    return uniqueAlbums.size
  }
  return artist.value.album_count || 0
})

const heading = computed(() => ({
  subtitle: [
    { count: rawTracks.value.length, key: 'data.tracks' },
    { count: albumCount.value, key: 'data.albums' }
  ],
  title: displayArtistName.value
}))

const addAllToSonglist = () => {
  songlistsStore.openAddModal({
    title: displayArtistName.value,
    trackIds: rawTracks.value.map((item) => item.id)
  })
}

const playAll = (shuffle) => {
  if (trackUris.value) {
    queue.playUri(trackUris.value, shuffle, 0)
  }
}

const fetchArtistBundle = async (artistId) => {
  const info = (await library.artist(artistId)) || {}
  const targetName = String(route.query.name || info.name || '')
  const tracksData = await library.artistTracks(artistId, targetName)
  return { info, items: tracksData?.items || [] }
}

const loadArtist = async () => {
  if (!route.params.id) {
    return
  }
  loading.value = true
  filterText.value = ''
  try {
    const bundle = await fetchArtistBundle(route.params.id)
    artist.value = bundle.info
    rawTracks.value = bundle.items
  } catch {
    rawTracks.value = []
  } finally {
    loading.value = false
  }
}

watch(() => route.params.id, loadArtist)
onMounted(loadArtist)
</script>

<style scoped>
.artist-hero {
  display: flex;
  align-items: center;
  gap: 1rem;
}
.artist-hero-meta {
  min-width: 0;
}
</style>
