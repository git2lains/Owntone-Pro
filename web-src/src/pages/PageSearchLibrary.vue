<template>
  <section class="section pb-0">
    <div class="container">
      <div class="columns is-centered">
        <div class="column is-four-fifths">
          <form @submit.prevent="search()">
            <div class="field">
              <div class="control has-icons-left">
                <input
                  v-model="searchStore.query"
                  class="input is-rounded"
                  type="search"
                  :placeholder="$t('page.search.placeholder')"
                  autocomplete="off"
                />
                <mdicon class="icon is-left" name="magnify" size="16" />
              </div>
              <p class="help has-text-centered" v-text="$t('page.search.help')" />
            </div>
          </form>
          <div class="field is-grouped is-grouped-multiline mt-4">
            <div v-for="item in searchStore.history" :key="item" class="control">
              <div class="tags has-addons">
                <a class="tag" @click="openSearch(item)" v-text="item" />
                <a class="tag is-delete" @click="searchStore.remove(item)" />
              </div>
            </div>
          </div>
        </div>
      </div>
    </div>
  </section>

  <content-with-heading v-if="hasSearched">
    <template #heading>
      <pane-title :content="{ title: $t('page.search.tracks') }" />
    </template>
    <template #actions>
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
    </template>
    <template #content>
      <list-tracks :items="tracks" :uris="trackUris" icon="music-note" />
      <div
        v-if="tracks.total === 0 && !loading"
        class="has-text-centered-mobile has-text-grey py-3"
      >
        <i v-text="$t('page.search.no-results')" />
      </div>
    </template>
    <template v-if="tracks.total > tracks.items.length" #footer>
      <control-button
        :button="{
          handler: loadAll,
          title: $t('page.search.show-tracks', { count: $n(tracks.total) }, tracks.total)
        }"
      />
    </template>
  </content-with-heading>
</template>

<script setup>
import { computed, onMounted, ref } from 'vue'
import ContentWithHeading from '@/templates/ContentWithHeading.vue'
import ControlButton from '@/components/ControlButton.vue'
import { GroupedList } from '@/lib/GroupedList'
import ListTracks from '@/components/ListTracks.vue'
import PaneTitle from '@/components/PaneTitle.vue'
import library from '@/api/library'
import { useSearchStore } from '@/stores/search'
import { useUIStore } from '@/stores/ui'

const DEFAULT_LIMIT = 100

const searchStore = useSearchStore()
const uiStore = useUIStore()

const hasSearched = ref(false)
const loading = ref(false)
const tracks = ref(new GroupedList())

const trackUris = computed(() => {
  if (tracks.value.items.length === 0 || tracks.value.items.length > 250) {
    return ''
  }
  return tracks.value.items.map((item) => item.uri).join(',')
})

const buildSearchParams = (limitArg) => {
  const params = { limit: limitArg, type: 'track' }
  if (searchStore.query.startsWith('query:')) {
    params.expression = searchStore.query.replace(/^query:/u, '').trim()
  } else {
    params.query = searchStore.query
  }
  return params
}

const runQuery = async (q, limitArg) => {
  const data = await library.search(buildSearchParams(limitArg))
  tracks.value = new GroupedList(data.tracks)
  searchStore.add(q)
}

const finishLoading = () => {
  loading.value = false
}

const search = async (limitArg = DEFAULT_LIMIT) => {
  const q = searchStore.query.trim()
  if (!q) {
    return
  }
  searchStore.query = q
  hasSearched.value = true
  loading.value = true
  try {
    await runQuery(q, limitArg)
  } finally {
    finishLoading()
  }
}

const loadAll = () => {
  search(-1)
}

const openSearch = (query) => {
  searchStore.query = query
  search()
}

onMounted(() => {
  if (searchStore.query) {
    search()
  }
})
</script>
