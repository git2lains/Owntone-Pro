<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: name }" />
    </template>
    <template #actions>
      <control-button
        v-if="current !== '/'"
        :button="{
          handler: addFolderToSonglist,
          icon: 'playlist-plus',
          key: 'songlists.add-folder'
        }"
      />
      <control-button
        :button="{ handler: openDetails, icon: 'dots-horizontal' }"
      />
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
        :button="{ handler: playAllShuffle, icon: 'shuffle', key: 'actions.shuffle' }"
      />
      <control-button
        :button="{ handler: play, icon: 'play', key: 'actions.play-all' }"
      />
    </template>
    <template #content>
      <list-directories :items="directories" />
      <list-tracks
        :items="tracks"
        :uris="trackUris"
        icon="file-music-outline"
      />
    </template>
  </content-with-heading>
  <modal-dialog-playable
    :item="playable"
    :show="showDetailsModal"
    @close="showDetailsModal = false"
  />
</template>

<script setup>
import { computed, ref, watchEffect } from 'vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import { GroupedList } from '@/lib/GroupedList'
import ListDirectories from '@/components/ListDirectories.vue'
import ListTracks from '@/components/ListTracks.vue'
import ModalDialogPlayable from '@/components/ModalDialogPlayable.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import library from '@/api/library'
import queue from '@/api/queue'
import { useConfigurationStore } from '@/stores/configuration'
import { useI18n } from 'vue-i18n'
import { useRoute } from 'vue-router'
import { useSonglistsStore } from '@/stores/songlists'
import { useUIStore } from '@/stores/ui'

const configurationStore = useConfigurationStore()
const songlistsStore = useSonglistsStore()
const uiStore = useUIStore()
const route = useRoute()
const { t } = useI18n()

const directories = ref([])
const showDetailsModal = ref(false)
const tracks = ref(new GroupedList())

const current = computed(() => route.query?.directory || '/')

const expression = computed(
  () =>
    `path starts with "${current.value.replace(/\/?$/u, '/')}" order by path asc`
)

const trackUris = computed(() => {
  if (tracks.value.items.length === 0 || tracks.value.items.length > 250) {
    return ''
  }
  return tracks.value.items.map((item) => item.uri).join(',')
})

const name = computed(() => {
  if (current.value !== '/') {
    return current.value?.slice(current.value.lastIndexOf('/') + 1)
  }
  return t('page.files.title')
})

const playable = computed(() => ({
  expression: expression.value,
  name: current.value,
  properties: [
    { key: 'property.folders', value: directories.value.length },
    { key: 'property.tracks', value: tracks.value.total }
  ]
}))

const addFolderToSonglist = () => {
  songlistsStore.openAddModal({
    directory: current.value,
    title: name.value
  })
}

const openDetails = () => {
  showDetailsModal.value = true
}

const play = () => {
  queue.playExpression(expression.value, false)
}

const playAllShuffle = () => {
  queue.playExpression(expression.value, true)
}

const transform = (path) => ({
  name: path.slice(path.lastIndexOf('/') + 1),
  path
})

const fetchData = async ({ directory }) => {
  if (directory) {
    const data = await library.files(directory)
    directories.value = data.directories.map((item) => transform(item.path))
    tracks.value = new GroupedList(data.tracks)
  } else {
    directories.value = configurationStore.directories.map(transform)
    tracks.value = new GroupedList()
  }
}

watchEffect(() => fetchData(route.query))
</script>
