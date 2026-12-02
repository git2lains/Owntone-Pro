<template>
  <modal-dialog
    :actions="actions"
    :show="show"
    :title="$t('dialog.update.title')"
    @close="$emit('close')"
  >
    <template #content>
      <div v-if="!libraryStore.updating">
        <p class="is-size-7 has-text-grey mb-3" v-text="$t('dialog.update.info')" />
        <control-switch v-model="rescanMetadata">
          <template #label>
            <span v-text="$t('dialog.update.rescan-metadata')" />
          </template>
        </control-switch>
      </div>
      <div v-else>
        <div class="mb-3" v-text="$t('dialog.update.progress')" />
      </div>
    </template>
  </modal-dialog>
</template>

<script setup>
import { computed, ref } from 'vue'
import ControlSwitch from '@/components/ControlSwitch.vue'
import ModalDialog from '@/components/ModalDialog.vue'
import library from '@/api/library'
import { useLibraryStore } from '@/stores/library'

defineProps({ show: Boolean })

const emit = defineEmits(['close'])

const libraryStore = useLibraryStore()
const rescanMetadata = ref(false)

const analyse = () => {
  if (rescanMetadata.value) {
    library.rescan('files')
  } else {
    library.update('files')
  }
}

const cancel = () => {
  emit('close')
}

const actions = computed(() => {
  const items = [{ handler: cancel, icon: 'cancel', key: 'actions.cancel' }]
  if (!libraryStore.updating) {
    items.push({ handler: analyse, icon: 'check', key: 'actions.rescan' })
  }
  return items
})
</script>
