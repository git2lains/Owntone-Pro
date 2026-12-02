<template>
  <modal-dialog-playable
    :buttons="buttons"
    :item="playable"
    :show="show"
    @close="$emit('close')"
  />
</template>

<script setup>
import ModalDialogPlayable from '@/components/ModalDialogPlayable.vue'
import { computed } from 'vue'
import formatters from '@/lib/Formatters'
import queue from '@/api/queue'
import { useI18n } from 'vue-i18n'
import { useSonglistsStore } from '@/stores/songlists'

const songlistsStore = useSonglistsStore()
const { t } = useI18n()

defineOptions({ name: 'ModalDialogTrack' })

const props = defineProps({
  item: { required: true, type: Object },
  show: Boolean
})

const emit = defineEmits(['close'])

const addToSonglist = () => {
  emit('close')
  songlistsStore.openAddModal({
    title: props.item.title,
    trackIds: [props.item.id]
  })
}

const insertPlay = () => {
  emit('close')
  queue.playTrackSmart(props.item)
}

const buttons = computed(() => [
  { handler: insertPlay, icon: 'play', key: 'actions.insert-play' },
  {
    handler: addToSonglist,
    icon: 'playlist-plus',
    key: 'songlists.add-to-button'
  }
])

const playable = computed(() => ({
  name: props.item.title,
  properties: [
    { key: 'property.album', value: props.item.album },
    { key: 'property.album-artist', value: props.item.album_artist },
    { key: 'property.artist', value: props.item.artist },
    {
      key: 'property.duration',
      value:
        props.item.length_ms > 0 && formatters.toTimecode(props.item.length_ms)
    },
    {
      key: 'property.quality',
      value: t('dialog.track.quality', {
        bitrate: props.item.bitrate,
        count: props.item.channels,
        format: props.item.type,
        samplerate: props.item.samplerate
      })
    },
    {
      key: 'property.added-on',
      value: formatters.toDateTime(props.item.time_added)
    },
    { key: 'property.path', value: props.item.path }
  ],
  uri: props.item.uri
}))
</script>
