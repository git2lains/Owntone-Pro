<template>
  <modal-dialog
    :actions="actions"
    :show="show"
    :title="item.title"
    @close="$emit('close')"
  >
    <template #content>
      <list-properties :item="playable" />
    </template>
  </modal-dialog>
</template>

<script setup>
import ListProperties from '@/components/ListProperties.vue'
import ModalDialog from '@/components/ModalDialog.vue'
import { computed } from 'vue'
import formatters from '@/lib/Formatters'
import player from '@/api/player'
import queue from '@/api/queue'
import { useI18n } from 'vue-i18n'
import { useSonglistsStore } from '@/stores/songlists'

const props = defineProps({
  item: { required: true, type: Object },
  show: Boolean
})

const emit = defineEmits(['close'])

const songlistsStore = useSonglistsStore()
const { t } = useI18n()

const addToSonglist = () => {
  emit('close')
  if (props.item.track_id) {
    songlistsStore.openAddModal({
      title: props.item.title,
      trackIds: [props.item.track_id]
    })
  }
}

const play = () => {
  emit('close')
  player.play({ item_id: props.item.id })
}

const remove = () => {
  emit('close')
  queue.remove(props.item.id)
}

const actions = computed(() => {
  const list = [
    { handler: remove, icon: 'trash-can-outline', key: 'actions.remove' },
    { handler: play, icon: 'play', key: 'actions.play' }
  ]
  if (props.item.track_id) {
    list.push({
      handler: addToSonglist,
      icon: 'playlist-plus',
      key: 'songlists.add-to-button'
    })
  }
  return list
})

const playable = computed(() => ({
  name: props.item.title,
  properties: [
    { key: 'property.album', value: props.item.album },
    { key: 'property.album-artist', value: props.item.album_artist },
    { key: 'property.artist', value: props.item.artist },
    {
      key: 'property.duration',
      value: formatters.toTimecode(props.item.length_ms)
    },
    { key: 'property.path', value: props.item.path },
    {
      key: 'property.quality',
      value: t('dialog.track.quality', {
        bitrate: props.item.bitrate,
        count: props.item.channels,
        format: props.item.type,
        samplerate: props.item.samplerate
      })
    }
  ],
  uri: props.item.uri
}))
</script>
