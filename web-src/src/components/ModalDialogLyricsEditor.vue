<template>
  <modal-dialog
    :actions="editorActions"
    :show="show"
    :title="$t('lyrics.editor-title')"
    @close="$emit('close')"
  >
    <template #content>
      <div class="field">
        <div class="is-flex is-justify-content-space-between mb-2">
          <label
            class="label is-small mb-0"
            v-text="$t('lyrics.lrc-content')"
          />
          <label class="button is-small is-rounded is-light">
            <mdicon class="icon" name="upload" size="15" />
            <span v-text="$t('lyrics.upload-file')" />
            <input
              type="file"
              accept=".lrc,.txt"
              class="is-hidden"
              @change="handleFileUpload"
            />
          </label>
        </div>
        <textarea
          v-model="draftLyrics"
          class="textarea is-small lyrics-textarea"
          rows="12"
          :placeholder="$t('lyrics.editor-placeholder')"
        />
        <p class="help" v-text="$t('lyrics.editor-help')" />
      </div>
    </template>
  </modal-dialog>
</template>

<script setup>
import { computed, ref, watch } from 'vue'
import ModalDialog from '@/components/ModalDialog.vue'
import { useI18n } from 'vue-i18n'
import { useNotificationsStore } from '@/stores/notifications'
import { usePlayerStore } from '@/stores/player'

const props = defineProps({
  show: Boolean,
  trackId: { default: 0, type: Number }
})

const emit = defineEmits(['close'])

const playerStore = usePlayerStore()
const notificationsStore = useNotificationsStore()
const { t } = useI18n()

const draftLyrics = ref('')

const handleFileUpload = (event) => {
  const [file] = event.target.files || []
  if (!file) {
    return
  }
  const reader = new FileReader()
  reader.onload = () => {
    if (!(reader.result instanceof ArrayBuffer)) {
      return
    }
    const bytes = new Uint8Array(reader.result)
    try {
      draftLyrics.value = new TextDecoder('utf-8', { fatal: true }).decode(
        bytes
      )
    } catch {
      draftLyrics.value = new TextDecoder('gb18030').decode(bytes)
    }
  }
  reader.readAsArrayBuffer(file)
  event.target.value = ''
}

const saveCustom = async () => {
  if (!props.trackId) {
    return
  }
  await playerStore.saveCustomLyrics(props.trackId, draftLyrics.value)
  emit('close')
  notificationsStore.add({
    text: t('lyrics.saved'),
    timeout: 2000,
    type: 'info'
  })
}

const resetCustom = async () => {
  if (!props.trackId) {
    return
  }
  await playerStore.saveCustomLyrics(props.trackId, '')
  emit('close')
  notificationsStore.add({
    text: t('lyrics.reset-done'),
    timeout: 2000,
    type: 'info'
  })
}

const editorActions = computed(() => [
  { handler: resetCustom, icon: 'restore', key: 'lyrics.reset-custom' },
  { handler: saveCustom, icon: 'check', key: 'actions.save' }
])

watch(
  () => props.show,
  (visible) => {
    if (visible) {
      draftLyrics.value = playerStore.lyricsContent || ''
    }
  }
)
</script>

<style scoped>
.lyrics-textarea {
  font-family: monospace;
}
</style>
