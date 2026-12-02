<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="heading" />
    </template>
    <template #actions>
      <control-button
        :button="{
          handler: uiStore.toggleClickPlayMode,
          icon: 'swap-horizontal',
          key:
            uiStore.clickPlayMode === 'insert'
              ? 'actions.mode-insert'
              : 'actions.mode-replace'
        }"
        :class="{ 'is-success is-light': uiStore.clickPlayMode === 'insert' }"
      />
      <control-button
        :button="{
          disabled: trackCount === 0,
          handler: toggleEdit,
          icon: 'pencil',
          key: 'actions.edit'
        }"
        :class="{ 'is-dark': editing }"
      />
      <control-button
        :button="{
          disabled: trackCount === 0,
          handler: () => playAll(true),
          icon: 'shuffle',
          key: 'actions.shuffle'
        }"
      />
      <control-button
        :button="{
          disabled: trackCount === 0,
          handler: () => playAll(false),
          icon: 'play',
          key: 'actions.play-all'
        }"
      />
    </template>
    <template #content>
      <div v-if="trackCount === 0 && !loading" class="has-text-centered has-text-grey py-6">
        {{ $t('songlists.empty-tracks') }}
      </div>
      <template v-else-if="editing">
        <div
          v-for="(element, index) in rawTracks"
          :key="element.path"
          :data-drag-index="index"
          draggable="true"
          class="media is-align-items-center"
          :class="{
            'is-dragging': isDragged(index),
            'is-drag-over': isDraggedOver(index)
          }"
          @touchstart="onTouchStart($event)"
          @touchmove="onTouchMove($event)"
          @touchend="onTouchEnd"
          @dragstart="onDragStart(index)"
          @dragover="onDragOver($event, index)"
          @drop="onDrop(index)"
        >
          <div class="media-left" data-drag-handle>
            <mdicon
              class="icon has-text-grey is-movable"
              name="drag-horizontal"
              size="18"
            />
          </div>
          <div class="media-content">
            <div class="has-text-weight-semibold is-size-6" v-text="element.title" />
            <div class="is-size-7 has-text-grey" v-text="element.artist" />
          </div>
          <div class="media-right">
            <a
              :title="$t('actions.remove')"
              @click.prevent.stop="removeTrack(element)"
            >
              <mdicon class="icon has-text-grey" name="trash-can-outline" size="18" />
            </a>
          </div>
        </div>
      </template>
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
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import { GroupedList } from '@/lib/GroupedList'
import ListTracks from '@/components/ListTracks.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import queue from '@/api/queue'
import songlists from '@/api/songlists'
import { useDraggableList } from '@/lib/DraggableList'
import { useI18n } from 'vue-i18n'
import { useRoute } from 'vue-router'
import { useUIStore } from '@/stores/ui'

const route = useRoute()
const uiStore = useUIStore()
const { t } = useI18n()

const editing = ref(false)
const loading = ref(false)
const songlist = ref({ description: '', name: '', tracks: { items: [], total: 0 }, uri: '' })

const rawTracks = computed(() => songlist.value.tracks?.items || [])
const groupedTracks = computed(() => new GroupedList(songlist.value.tracks))
const trackCount = computed(() => rawTracks.value.length)

const trackUris = computed(() => {
  if (rawTracks.value.length === 0) {
    return ''
  }
  return rawTracks.value.map((item) => item.uri).join(',')
})

const heading = computed(() => ({
  subtitle: [{ count: trackCount.value, key: 'data.tracks' }],
  title: songlist.value.name || t('songlists.title')
}))

const fetchSonglist = async () => {
  loading.value = true
  try {
    songlist.value = await songlists.get(route.params.id)
  } finally {
    loading.value = false
  }
}

const moveTrack = async ({ from, to }) => {
  const paths = rawTracks.value.map((item) => item.path)
  const [moved] = paths.splice(from, 1)
  if (!moved) {
    return
  }
  paths.splice(to, 0, moved)
  await songlists.update(route.params.id, { paths })
  await fetchSonglist()
}

const {
  isDragged,
  isDraggedOver,
  onDragOver,
  onDragStart,
  onDrop,
  onTouchEnd,
  onTouchMove,
  onTouchStart
} = useDraggableList(moveTrack)

const playAll = (shuffle) => {
  if (songlist.value.uri) {
    queue.playUri(songlist.value.uri, shuffle, 0)
  }
}

const removeTrack = async (track) => {
  await songlists.removeTracks(route.params.id, { path: track.path })
  await fetchSonglist()
}

const toggleEdit = () => {
  editing.value = !editing.value
}

watch(() => route.params.id, fetchSonglist)
onMounted(fetchSonglist)
</script>

<style scoped>
.is-dragging {
  opacity: 0.4;
}
.is-drag-over {
  border-top: 2px solid var(--bulma-text);
}
.is-movable {
  cursor: move;
}
</style>
