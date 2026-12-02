<template>
  <modal-dialog
    :actions="actions"
    :show="songlistsStore.addModalOpen"
    :title="$t('songlists.add-to-title')"
    @close="close"
  >
    <template #content>
      <p
        v-if="songlistsStore.addModalPayload.title"
        class="is-size-7 has-text-grey mb-3"
      >
        {{ $t('songlists.target-label') }}:
        <strong v-text="songlistsStore.addModalPayload.title" />
      </p>

      <div class="field has-addons mb-4">
        <div class="control is-expanded">
          <input
            v-model="newName"
            class="input is-small"
            type="text"
            maxlength="120"
            :placeholder="$t('songlists.create-placeholder')"
            @keyup.enter="createAndAdd"
          />
        </div>
        <div class="control">
          <button
            class="button is-small is-success"
            :disabled="!canCreate || busy"
            @click="createAndAdd"
            v-text="$t('songlists.create-and-add')"
          />
        </div>
      </div>

      <div v-if="songlistsStore.items.length === 0" class="has-text-grey is-size-7 py-2">
        {{ $t('songlists.empty') }}
      </div>
      <div v-else class="songlist-picker">
        <a
          v-for="item in songlistsStore.items"
          :key="item.id"
          class="media is-align-items-center picker-row px-2 py-2"
          @click.prevent="pickSonglist(item)"
        >
          <div class="media-left">
            <mdicon class="icon has-text-success" name="playlist-music" size="20" />
          </div>
          <div class="media-content">
            <div class="has-text-weight-semibold is-size-6" v-text="item.name" />
            <div
              class="is-size-7 has-text-grey"
              v-text="$t('data.tracks', { count: item.track_count }, item.track_count)"
            />
          </div>
          <div class="media-right">
            <mdicon class="icon has-text-grey" name="plus" size="18" />
          </div>
        </a>
      </div>
    </template>
  </modal-dialog>
</template>

<script setup>
import { computed, ref } from 'vue'
import ModalDialog from '@/components/ModalDialog.vue'
import { useI18n } from 'vue-i18n'
import { useNotificationsStore } from '@/stores/notifications'
import { useSonglistsStore } from '@/stores/songlists'

const notificationsStore = useNotificationsStore()
const songlistsStore = useSonglistsStore()
const { t } = useI18n()

const busy = ref(false)
const newName = ref('')

const canCreate = computed(() => newName.value.trim().length > 0)

const close = () => {
  newName.value = ''
  songlistsStore.closeAddModal()
}

const resetBusy = () => {
  busy.value = false
}

const createAndAdd = async () => {
  const trimmed = newName.value.trim()
  if (!trimmed || busy.value) {
    return
  }
  busy.value = true
  newName.value = ''
  try {
    const created = await songlistsStore.createAndMaybeAdd(trimmed)
    notificationsStore.add({
      text: t('songlists.added-notice', {
        count: created.added || 0,
        name: created.name
      }),
      timeout: 2400,
      type: 'info'
    })
  } finally {
    resetBusy()
  }
}

const pickSonglist = async (item) => {
  if (busy.value) {
    return
  }
  busy.value = true
  try {
    const res = await songlistsStore.addToSonglist(item.id)
    notificationsStore.add({
      text: t('songlists.added-notice', {
        count: res.added || 0,
        name: item.name
      }),
      timeout: 2400,
      type: 'info'
    })
  } finally {
    resetBusy()
  }
}

const actions = [{ handler: close, icon: 'cancel', key: 'actions.cancel' }]
</script>

<style scoped>
.songlist-picker {
  max-height: 45vh;
  overflow-y: auto;
}
.picker-row {
  border-radius: 6px;
  cursor: pointer;
}
.picker-row:hover {
  background-color: var(--bulma-scheme-main-ter);
}
</style>
