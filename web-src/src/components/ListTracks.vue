<template>
  <list-item
    v-for="item in items"
    :key="item.itemId"
    :icon="isCurrent(item.item) ? 'music-note' : icon"
    :is-current="isCurrent(item.item)"
    :is-item="item.isItem"
    :is-read="false"
    :index="item.index"
    :lines="[item.item.title, item.item.artist, item.item.album]"
    :progress="progress(item.item)"
    @open="open(item.item)"
    @open-details="openDetails(item.item)"
  >
    <template #actions>
      <a
        :title="$t('songlists.add-to-button')"
        class="mr-2"
        @click.prevent.stop="addToSonglist(item.item)"
      >
        <mdicon class="icon has-text-grey" name="plus" size="18" />
      </a>
      <a
        :title="$t('actions.add-next')"
        @click.prevent.stop="playNext(item.item)"
      >
        <mdicon class="icon has-text-grey" name="playlist-plus" size="18" />
      </a>
    </template>
  </list-item>
  <modal-dialog-track
    :item="selectedItem"
    :show="showDetailsModal"
    @close="showDetailsModal = false"
    @play-count-changed="$emit('play-count-changed')"
  />
</template>

<script setup>
import ListItem from '@/components/ListItem.vue'
import ModalDialogTrack from '@/components/ModalDialogTrack.vue'
import queue from '@/api/queue'
import { ref } from 'vue'
import { useQueueStore } from '@/stores/queue'
import { useSonglistsStore } from '@/stores/songlists'

const props = defineProps({
  expression: { default: '', type: String },
  icon: { default: null, type: String },
  items: { default: null, type: Object },
  load: { default: null, type: Function },
  showProgress: { default: false, type: Boolean },
  uris: { default: '', type: String }
})

defineEmits(['play-count-changed'])

const queueStore = useQueueStore()
const songlistsStore = useSonglistsStore()
const selectedItem = ref({})
const showDetailsModal = ref(false)

const addToSonglist = (item) => {
  songlistsStore.openAddModal({
    title: item.title,
    trackIds: [item.id]
  })
}

const isCurrent = (item) => {
  const cur = queueStore.current
  if (!cur?.id || !item) {
    return false
  }
  return (
    (item.uri && cur.uri === item.uri) ||
    (item.id && cur.track_id === item.id)
  )
}

const open = (item) => {
  const listItems = props.items?.items || []
  const position = Math.max(0, listItems.indexOf(item))
  queue.playTrackSmart(item, {
    expression: props.expression,
    items: listItems,
    position,
    uris: props.uris
  })
}

const playNext = (item) => {
  queue.playNext(item)
}

const openDetails = (item) => {
  selectedItem.value = item
  showDetailsModal.value = true
}

const progress = (item) => {
  if (props.showProgress && item.seek_ms > 0) {
    return item.seek_ms / item.length_ms
  }
  return null
}
</script>
