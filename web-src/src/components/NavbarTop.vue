<template>
  <nav class="navbar is-fixed-top is-top">
    <div class="navbar-brand is-fullwidth">
      <div class="is-flex is-clipped">
        <control-link
          v-for="menu in topMenus"
          :key="menu.name"
          :to="{ name: menu.name }"
          :title="$t(menu.key)"
          class="navbar-item"
        >
          <mdicon class="icon" :name="menu.icon" size="16" />
          <span class="is-hidden-mobile ml-1 is-size-7" v-text="$t(menu.key)" />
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
import { useUIStore } from '@/stores/ui'

const uiStore = useUIStore()

const openUpdateDialog = () => {
  uiStore.showUpdateDialog = true
  uiStore.hideMenus()
}

const topMenus = [
  { icon: 'folder-open', key: 'navigation.files', name: 'files' },
  { icon: 'playlist-music', key: 'navigation.songlists', name: 'songlists' },
  { icon: 'magnify', key: 'navigation.search', name: 'search-library' },
  { icon: 'playlist-play', key: 'navigation.queue', name: 'queue' },
  { icon: 'speaker', key: 'navigation.outputs', name: 'outputs' }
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
</style>
