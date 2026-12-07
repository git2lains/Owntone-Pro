import { createRouter, createWebHashHistory } from 'vue-router'
import PageAbout from '@/pages/PageAbout.vue'
import PageArtistTracks from '@/pages/PageArtistTracks.vue'
import PageArtists from '@/pages/PageArtists.vue'
import PageEqualizer from '@/pages/PageEqualizer.vue'
import PageFiles from '@/pages/PageFiles.vue'
import PageOutputs from '@/pages/PageOutputs.vue'
import PagePlayer from '@/pages/PagePlayer.vue'
import PageQueue from '@/pages/PageQueue.vue'
import PageSearchLibrary from '@/pages/PageSearchLibrary.vue'
import PageSettingsArtwork from '@/pages/PageSettingsArtwork.vue'
import PageSettingsDevices from '@/pages/PageSettingsDevices.vue'
import PageSettingsWebinterface from '@/pages/PageSettingsWebinterface.vue'
import PageSonglistTracks from '@/pages/PageSonglistTracks.vue'
import PageSonglists from '@/pages/PageSonglists.vue'

export const router = createRouter({
  history: createWebHashHistory(),
  routes: [
    { path: '/', redirect: { name: 'files' } },
    { component: PageAbout, name: 'about', path: '/about' },
    { component: PageArtists, name: 'artists', path: '/artists' },
    {
      component: PageArtistTracks,
      name: 'artist-tracks',
      path: '/artists/:id'
    },
    { component: PageEqualizer, name: 'equalizer', path: '/equalizer' },
    { component: PageFiles, name: 'files', path: '/files' },
    { component: PageOutputs, name: 'outputs', path: '/outputs' },
    { component: PagePlayer, name: 'player', path: '/player' },
    { component: PageQueue, name: 'queue', path: '/queue' },
    {
      component: PageSearchLibrary,
      name: 'search-library',
      path: '/search'
    },
    {
      component: PageSettingsArtwork,
      name: 'settings-artwork',
      path: '/settings/artwork'
    },
    {
      component: PageSettingsDevices,
      name: 'settings-devices',
      path: '/settings/devices'
    },
    {
      component: PageSettingsWebinterface,
      name: 'settings-webinterface',
      path: '/settings/webinterface'
    },
    { component: PageSonglists, name: 'songlists', path: '/songlists' },
    {
      component: PageSonglistTracks,
      name: 'songlist-tracks',
      path: '/songlists/:id'
    },
    { path: '/:all(.*)*', redirect: { name: 'files' } }
  ],
  scrollBehavior(to, from, savedPosition) {
    if (savedPosition) {
      return savedPosition
    }
    if (to.path === from.path && to.hash) {
      return { behavior: 'smooth', el: to.hash }
    }
    return { left: 0, top: 0 }
  }
})
