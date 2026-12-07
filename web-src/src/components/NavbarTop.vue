<template>
  <nav class="navbar is-fixed-top is-top">
    <div class="navbar-brand is-fullwidth">
      <div class="is-flex is-clipped top-nav-list">
        <control-link
          v-for="menu in topMenus"
          :key="menu.name"
          :to="{ name: menu.name }"
          :title="$t(menu.key)"
          class="navbar-item top-nav-item"
          :class="{ 'is-active-tab': isActiveTab(menu.name) }"
        >
          <mdicon class="icon" :name="menu.icon" size="16" />
          <span class="is-hidden-mobile is-size-7" v-text="$t(menu.key)" />
        </control-link>
      </div>
      <a class="navbar-item ml-auto" @click="uiStore.toggleBurgerMenu">
        <mdicon
          class="icon"
          :name="uiStore.showBurgerMenu ? 'close' : 'menu'"
        />
      </a>
      <div
        class="dropdown is-right"
        :class="{ 'is-active': uiStore.showBurgerMenu }"
      >
        <div class="dropdown-menu is-mobile">
          <div class="dropdown-content">
            <template v-for="menu in burgerMenus" :key="menu.key || 'sep'">
              <hr v-if="menu.separator" class="my-3" />
              <a
                v-else-if="menu.action"
                class="dropdown-item"
                @click.stop.prevent="menu.action"
                v-text="$t(menu.key)"
              />
              <control-link
                v-else
                :to="{ name: menu.name }"
                class="dropdown-item"
              >
                <span v-if="menu.icon" class="icon-text">
                  <mdicon class="icon" :name="menu.icon" size="16" />
                </span>
                <span
                  :class="{ 'has-text-weight-semibold': menu.icon }"
                  v-text="$t(menu.key)"
                />
              </control-link>
            </template>
          </div>
        </div>
      </div>
    </div>
  </nav>
</template>

<script setup>
import ControlLink from '@/components/ControlLink.vue'
import { computed } from 'vue'
import { useRoute } from 'vue-router'
import { useUIStore } from '@/stores/ui'

const route = useRoute()
const uiStore = useUIStore()

const isActiveTab = (name) => {
  if (name === 'artists') {
    return route.name === 'artists' || route.name === 'artist-tracks'
  }
  if (name === 'songlists') {
    return route.name === 'songlists' || route.name === 'songlist-tracks'
  }
  return route.name === name
}

const openUpdateDialog = () => {
  uiStore.showUpdateDialog = true
  uiStore.hideMenus()
}

const topMenus = [
  { icon: 'folder-open', key: 'navigation.files', name: 'files' },
  { icon: 'account-music', key: 'navigation.artists', name: 'artists' },
  { icon: 'playlist-music', key: 'navigation.songlists', name: 'songlists' },
  { icon: 'magnify', key: 'navigation.search', name: 'search-library' },
  { icon: 'playlist-play', key: 'navigation.queue', name: 'queue' },
  { icon: 'speaker', key: 'navigation.outputs', name: 'outputs' },
  { icon: 'tune-vertical', key: 'navigation.equalizer', name: 'equalizer' }
]

const burgerMenus = computed(() => [
  ...topMenus,
  { separator: true },
  { key: 'navigation.settings', name: 'settings-webinterface' },
  { action: openUpdateDialog, key: 'navigation.update-library' },
  { key: 'navigation.about', name: 'about' }
])
</script>

<style scoped>
.is-fullwidth {
  width: 100%;
}
.top-nav-list {
  gap: 0.2rem;
  padding-left: 0.35rem;
}
.top-nav-item {
  width: auto !important;
  padding: 0 0.85rem !important;
  display: inline-flex;
  align-items: center;
  gap: 0.4rem;
  white-space: nowrap;
  flex-shrink: 0;
  border-bottom: 2px solid transparent;
}
.top-nav-item.is-active-tab {
  color: #31c27c !important;
  border-bottom-color: #31c27c;
  font-weight: 600;
}
@media screen and (max-width: 768px) {
  .top-nav-item {
    padding: 0 0.65rem !important;
  }
}
</style>
