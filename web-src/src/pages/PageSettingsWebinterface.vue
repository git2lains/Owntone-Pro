<template>
  <tabs-settings />
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: $t('settings.playback.title') }" />
    </template>
    <template #content>
      <div class="field">
        <label class="label is-small" v-text="$t('settings.playback.click-mode')" />
        <control-dropdown
          v-model:value="clickPlayMode"
          :options="clickPlayModeOptions"
        />
        <p class="help" v-text="$t('settings.playback.click-mode-help')" />
      </div>
      <div class="field mt-4">
        <label
          class="label is-small"
          v-text="$t('settings.playback.stream-quality')"
        />
        <control-dropdown
          v-model:value="streamQuality"
          :options="streamQualityOptions"
        />
        <p class="help" v-text="streamQualityHelp" />
      </div>
      <div class="field mt-4">
        <label class="checkbox is-size-6">
          <input v-model="miniBarLyrics" type="checkbox" class="mr-2" />
          <span v-text="$t('settings.playback.mini-bar-lyrics')" />
        </label>
      </div>
      <div class="field">
        <label class="checkbox is-size-6">
          <input v-model="autoOnlineLyrics" type="checkbox" class="mr-2" />
          <span v-text="$t('settings.playback.auto-online-lyrics')" />
        </label>
      </div>
    </template>
  </content-with-heading>
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: $t('settings.webinterface.language') }" />
    </template>
    <template #content>
      <control-dropdown
        v-model:value="locale"
        :options="settingsStore.locales"
      />
    </template>
  </content-with-heading>
  <content-with-heading>
    <template #heading>
      <pane-title :content="{ title: $t('settings.appearance.title') }" />
    </template>
    <template #content>
      <control-dropdown
        v-model:value="appearance"
        :options="settingsStore.appearances"
      />
    </template>
  </content-with-heading>
  <content-with-heading>
    <template #heading>
      <pane-title
        :content="{ title: $t('settings.webinterface.player-page') }"
      />
    </template>
    <template #content>
      <control-setting-switch
        :setting="
          settingsStore.get('webinterface', 'show_filepath_now_playing')
        "
      />
    </template>
  </content-with-heading>
</template>

<script setup>
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlDropdown from '@/components/ControlDropdown.vue'
import ControlSettingSwitch from '@/components/ControlSettingSwitch.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import TabsSettings from '@/components/TabsSettings.vue'
import { computed } from 'vue'
import { supportsOpusStream } from '@/lib/AudioQuality'
import { useI18n } from 'vue-i18n'
import { useSettingsStore } from '@/stores/settings'
import { useStreamStore } from '@/stores/stream'
import { useUIStore } from '@/stores/ui'

const settingsStore = useSettingsStore()
const streamStore = useStreamStore()
const uiStore = useUIStore()
const { t } = useI18n()

const appearance = computed({
  get: () => settingsStore.currentAppearance(),
  set: (value) => settingsStore.setAppearance(value)
})
const autoOnlineLyrics = computed({
  get: () => uiStore.autoOnlineLyrics,
  set: (value) => uiStore.setAutoOnlineLyrics(value)
})
const clickPlayMode = computed({
  get: () => uiStore.clickPlayMode,
  set: (value) => uiStore.setClickPlayMode(value)
})
const clickPlayModeOptions = computed(() => [
  { id: 'insert', name: t('settings.playback.click-mode-insert') },
  { id: 'replace', name: t('settings.playback.click-mode-replace') }
])
const locale = computed({
  get: () => settingsStore.currentLocale(),
  set: (value) => settingsStore.setLocale(value)
})
const miniBarLyrics = computed({
  get: () => uiStore.miniBarLyrics,
  set: (value) => uiStore.setMiniBarLyrics(value)
})
const streamQuality = computed({
  get: () => uiStore.streamQuality,
  set: (value) => {
    uiStore.setStreamQuality(value)
    streamStore.restart()
  }
})
const streamQualityHelp = computed(() => {
  if (uiStore.streamQuality === 'lossless') {
    return t('settings.playback.stream-quality-help-lossless')
  }
  if (supportsOpusStream()) {
    return t('settings.playback.stream-quality-help-opus')
  }
  return t('settings.playback.stream-quality-help-mp3')
})
const streamQualityOptions = computed(() => [
  { id: 'lossy', name: t('settings.playback.stream-quality-lossy') },
  { id: 'lossless', name: t('settings.playback.stream-quality-lossless') }
])
</script>
