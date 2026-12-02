<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="heading" />
    </template>
    <template #actions>
      <control-button
        :button="{
          handler: openCreateModal,
          icon: 'plus',
          key: 'songlists.create'
        }"
      />
    </template>
    <template #content>
      <div
        v-if="items.length === 0 && !songlistsStore.loading"
        class="has-text-centered has-text-grey py-6"
      >
        <p class="mb-3" v-text="$t('songlists.empty-page')" />
        <button
          class="button is-small is-success is-rounded"
          @click="openCreateModal"
        >
          <mdicon class="icon" name="plus" size="16" />
          <span v-text="$t('songlists.create')" />
        </button>
      </div>
      <div
        v-for="item in items"
        :key="item.id"
        class="media is-align-items-center songlist-row"
      >
        <div class="media-left is-clickable" @click="openSonglist(item)">
          <img
            v-if="item.artwork_url"
            :src="item.artwork_url"
            class="songlist-cover"
            alt=""
          />
          <div v-else class="songlist-cover-fallback">
            <mdicon class="icon has-text-grey" name="playlist-music" size="22" />
          </div>
        </div>
        <div
          class="media-content is-clickable"
          @click="openSonglist(item)"
        >
          <p class="title is-6 mb-1" v-text="item.name" />
          <p class="subtitle is-7 has-text-grey mb-0">
            <span
              v-text="$t('data.tracks', { count: item.track_count }, item.track_count)"
            />
            <span v-if="item.description" v-text="` · ${item.description}`" />
          </p>
        </div>
        <div class="media-right is-flex is-align-items-center row-actions">
          <a
            :title="$t('actions.play-all')"
            class="mr-3"
            @click.prevent.stop="playSonglist(item, false)"
          >
            <mdicon class="icon has-text-success" name="play" size="20" />
          </a>
          <a
            :title="$t('actions.shuffle')"
            class="mr-3"
            @click.prevent.stop="playSonglist(item, true)"
          >
            <mdicon class="icon has-text-grey" name="shuffle" size="18" />
          </a>
          <a
            :title="$t('songlists.rename')"
            class="mr-3"
            @click.prevent.stop="openEditModal(item)"
          >
            <mdicon class="icon has-text-grey" name="pencil" size="17" />
          </a>
          <a
            :title="$t('actions.remove')"
            @click.prevent.stop="confirmDelete(item)"
          >
            <mdicon class="icon has-text-grey" name="trash-can-outline" size="17" />
          </a>
        </div>
      </div>
    </template>
  </content-with-heading>

  <modal-dialog
    :actions="formActions"
    :show="showFormModal"
    :title="formTitle"
    @close="closeFormModal"
  >
    <template #content>
      <div class="field">
        <label class="label is-small" v-text="$t('songlists.name-label')" />
        <input
          v-model="formName"
          class="input is-small"
          type="text"
          maxlength="120"
          :placeholder="$t('songlists.name-placeholder')"
          @keyup.enter="submitForm"
        />
      </div>
      <div class="field mt-3">
        <label class="label is-small" v-text="$t('songlists.desc-label')" />
        <input
          v-model="formDesc"
          class="input is-small"
          type="text"
          maxlength="240"
          :placeholder="$t('songlists.desc-placeholder')"
          @keyup.enter="submitForm"
        />
      </div>
    </template>
  </modal-dialog>
</template>

<script setup>
import { computed, onMounted, ref } from 'vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import ModalDialog from '@/components/ModalDialog.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import queue from '@/api/queue'
import songlists from '@/api/songlists'
import { useI18n } from 'vue-i18n'
import { useNotificationsStore } from '@/stores/notifications'
import { useRouter } from 'vue-router'
import { useSonglistsStore } from '@/stores/songlists'

const notificationsStore = useNotificationsStore()
const router = useRouter()
const songlistsStore = useSonglistsStore()
const { t } = useI18n()

const editingId = ref('')
const formDesc = ref('')
const formName = ref('')
const showFormModal = ref(false)

const items = computed(() => songlistsStore.items)

const heading = computed(() => ({
  subtitle: [{ count: items.value.length, key: 'songlists.count' }],
  title: t('songlists.title')
}))

const formTitle = computed(() => {
  if (editingId.value) {
    return t('songlists.rename')
  }
  return t('songlists.create')
})

const closeFormModal = () => {
  showFormModal.value = false
  editingId.value = ''
  formName.value = ''
  formDesc.value = ''
}

const confirmDelete = async (item) => {
  await songlists.remove(item.id)
  notificationsStore.add({
    text: t('songlists.deleted-notice', { name: item.name }),
    timeout: 2200,
    type: 'info'
  })
  await songlistsStore.fetchAll()
}

const openCreateModal = () => {
  editingId.value = ''
  formName.value = ''
  formDesc.value = ''
  showFormModal.value = true
}

const openEditModal = (item) => {
  editingId.value = item.id
  formName.value = item.name
  formDesc.value = item.description || ''
  showFormModal.value = true
}

const openSonglist = (item) => {
  router.push({ name: 'songlist-tracks', params: { id: item.id } })
}

const playSonglist = (item, shuffle) => {
  if (!item.track_count) {
    notificationsStore.add({
      text: t('songlists.empty-play'),
      timeout: 2200,
      type: 'warning'
    })
    return
  }
  queue.playUri(item.uri, shuffle, 0)
}

const submitForm = async () => {
  const name = formName.value.trim()
  if (!name) {
    return
  }
  const description = formDesc.value.trim()
  if (editingId.value) {
    await songlists.update(editingId.value, { description, name })
  } else {
    await songlists.create({ description, name })
  }
  closeFormModal()
  await songlistsStore.fetchAll()
}

const formActions = computed(() => [
  { handler: closeFormModal, icon: 'cancel', key: 'actions.cancel' },
  {
    disabled: formName.value.trim().length === 0,
    handler: submitForm,
    icon: 'check',
    key: 'actions.save'
  }
])

onMounted(() => {
  songlistsStore.fetchAll()
})
</script>

<style scoped>
.songlist-row {
  padding: 0.45rem 0;
}
.songlist-cover {
  width: 3rem;
  height: 3rem;
  border-radius: 6px;
  object-fit: cover;
  display: block;
}
.songlist-cover-fallback {
  width: 3rem;
  height: 3rem;
  border-radius: 6px;
  background: var(--bulma-scheme-main-ter);
  display: flex;
  align-items: center;
  justify-content: center;
}
</style>
