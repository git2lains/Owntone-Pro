<template>
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: $t('page.about.library') }" />
    </template>
    <template #actions>
      <control-button
        :button="{
          handler: openUpdateDialog,
          icon: 'refresh',
          key: 'page.about.update'
        }"
        :class="{ 'is-loading': libraryStore.updating }"
        :disabled="libraryStore.updating"
      />
    </template>
    <template #content>
      <div
        v-for="property in properties"
        :key="property.key"
        class="media is-align-items-center mb-0"
      >
        <div
          class="media-content has-text-weight-bold"
          v-text="$t(property.key)"
        />
        <div class="media-right">
          <span v-text="property.value" />
          <span
            v-if="property.alternate"
            class="has-text-grey"
            v-text="` (${property.alternate})`"
          />
        </div>
      </div>
      <div
        class="is-size-7 mt-6"
        v-text="
          $t('page.about.version', {
            version: configurationStore.version
          })
        "
      />
      <div
        class="is-size-7"
        v-text="
          $t('page.about.compiled-with', {
            options: configurationStore.buildoptions.join(', ')
          })
        "
      />
      <div class="is-size-7 mt-2 has-text-grey">
        <span>by </span>
        <a
          href="https://git2lains.github.io/personal-site"
          target="_blank"
          rel="noopener noreferrer"
          class="has-text-link"
        >
          lains
        </a>
      </div>
    </template>
  </content-with-heading>
</template>

<script setup>
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import { computed } from 'vue'
import formatters from '@/lib/Formatters'
import { useConfigurationStore } from '@/stores/configuration'
import { useI18n } from 'vue-i18n'
import { useLibraryStore } from '@/stores/library'
import { useUIStore } from '@/stores/ui'

const configurationStore = useConfigurationStore()
const libraryStore = useLibraryStore()
const { n } = useI18n()
const uiStore = useUIStore()

const properties = computed(() => [
  { key: 'property.name', value: configurationStore.library_name },
  { key: 'property.tracks', value: n(libraryStore.songs) },
  {
    key: 'property.playtime',
    value: formatters.toDuration(libraryStore.db_playtime * 1000)
  },
  {
    alternate: formatters.toDateTime(libraryStore.updated_at),
    key: 'property.updated',
    value: formatters.toRelativeDuration(libraryStore.updated_at)
  },
  {
    alternate: formatters.toDateTime(libraryStore.started_at),
    key: 'property.uptime',
    value: formatters.toDurationSince(libraryStore.started_at)
  }
])

const openUpdateDialog = () => {
  uiStore.showUpdateDialog = true
}
</script>
