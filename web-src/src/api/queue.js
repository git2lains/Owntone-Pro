import api from '@/api'
import i18n from '@/i18n'
import player from '@/api/player'
import { useNotificationsStore } from '@/stores/notifications'
import { usePlayerStore } from '@/stores/player'
import { useQueueStore } from '@/stores/queue'
import { useUIStore } from '@/stores/ui'

const { t } = i18n.global
const BASE_URL = './api/queue'

const findExistingQueueItem = (items, item) =>
  items.find(
    (q) =>
      (item.uri && q.uri === item.uri) ||
      (item.id && q.track_id && q.track_id === item.id)
  )

const computeMoveTarget = (existingPos, curPos) => {
  if (curPos < 0) {
    return 0
  }
  if (existingPos < curPos) {
    return curPos
  }
  return curPos + 1
}

const getInsertPosition = (curPos) => {
  if (curPos >= 0) {
    return curPos + 1
  }
  return 0
}

const isCurrentItem = (current, playerStore, item) => {
  if (!current?.id || current.id !== playerStore.item_id) {
    return false
  }
  return Boolean(
    (item.uri && current.uri === item.uri) ||
      (item.id && current.track_id === item.id)
  )
}

const notifyMessage = (key, title, timeout = 2500) => {
  useNotificationsStore().add({
    text: t(key, { title }),
    timeout,
    type: 'info'
  })
}

const playWithContext = (queueApi, item, context) => {
  if (context.uris) {
    return queueApi.playUri(context.uris, false, context.position ?? 0)
  }
  if (context.expression) {
    return queueApi.playExpression(
      context.expression,
      false,
      context.position ?? 0
    )
  }
  if (context.items?.length) {
    const joined = context.items.map((entry) => entry.uri).join(',')
    return queueApi.playUri(joined, false, context.position ?? 0)
  }
  return queueApi.playUri(item.uri, false)
}

const insertNewAfterCurrent = async (item, curPos, playNow) => {
  const data = await api.post(`${BASE_URL}/items/add`, null, {
    params: { position: getInsertPosition(curPos), uris: item.uri }
  })
  const inserted =
    data.items?.find((entry) => entry.uri === item.uri) || data.items?.[0]
  if (playNow && inserted?.id) {
    await player.play({ item_id: inserted.id })
  }
  return inserted
}

const moveExistingAfterCurrent = async (queueApi, existing, opts) => {
  const targetPos = computeMoveTarget(existing.position, opts.curPos)
  if (existing.position !== targetPos) {
    await queueApi.move(existing.id, targetPos)
  }
  if (opts.playNow) {
    await player.play({ item_id: existing.id })
  }
  return existing
}

const upsertItemAfterCurrent = (queueApi, item, playNow) => {
  const queueStore = useQueueStore()
  const curPos = queueStore.current?.position ?? -1
  const existing = findExistingQueueItem(queueStore.items, item)
  if (!existing) {
    return insertNewAfterCurrent(item, curPos, playNow)
  }
  return moveExistingAfterCurrent(queueApi, existing, { curPos, playNow })
}

const insertAndPlayTrack = async (queueApi, item) => {
  const queueStore = useQueueStore()
  const target = await upsertItemAfterCurrent(queueApi, item, true)
  if (!target?.id) {
    return queueApi.playUri(item.uri, false)
  }
  notifyMessage('server.inserted-now-playing', item.title || item.name || '')
  await queueStore.initialise()
  return target
}

export default {
  async add(params, next = false) {
    if (next) {
      const { current } = useQueueStore()
      if (current?.id) {
        params.position = current.position + 1
      }
    }
    const data = await api.post(`${BASE_URL}/items/add`, null, { params })
    useNotificationsStore().add({
      text: t('server.appended-tracks', { count: data.count }),
      timeout: 2000,
      type: 'info'
    })
    return data
  },
  addExpression(expression, next = false) {
    return this.add({ expression }, next)
  },
  addUri(uris, next = false) {
    return this.add({ uris }, next)
  },
  clear() {
    return api.put(`${BASE_URL}/clear`)
  },
  move(id, position) {
    return api.put(`${BASE_URL}/items/${id}`, null, {
      params: { new_position: position }
    })
  },
  playExpression(expression, shuffle, position) {
    const params = {
      clear: 'true',
      expression,
      playback: 'start',
      playback_from_position: position,
      shuffle
    }
    return api.post(`${BASE_URL}/items/add`, null, { params })
  },
  async playNext(item) {
    const queueStore = useQueueStore()
    if (queueStore.isEmpty) {
      await this.playUri(item.uri, false)
      return
    }
    const existing = findExistingQueueItem(queueStore.items, item)
    if (existing && existing.id === queueStore.current?.id) {
      return
    }
    await upsertItemAfterCurrent(this, item, false)
    notifyMessage('server.added-next-track', item.title || item.name || '', 2200)
    await queueStore.initialise()
  },
  playTrackSmart(item, context = {}) {
    const queueStore = useQueueStore()
    const playerStore = usePlayerStore()
    if (queueStore.isEmpty || useUIStore().clickPlayMode === 'replace') {
      return playWithContext(this, item, context)
    }
    if (isCurrentItem(queueStore.current, playerStore, item)) {
      if (playerStore.isPlaying) {
        return null
      }
      return player.play({ item_id: queueStore.current.id })
    }
    return insertAndPlayTrack(this, item)
  },
  playUri(uris, shuffle, position) {
    const params = {
      clear: 'true',
      playback: 'start',
      playback_from_position: position,
      shuffle,
      uris
    }
    return api.post(`${BASE_URL}/items/add`, null, { params })
  },
  remove(id) {
    return api.delete(`${BASE_URL}/items/${id}`)
  },
  async saveToPlaylist(name) {
    const { data } = await api.post(`${BASE_URL}/save`, null, {
      params: { name }
    })
    useNotificationsStore().add({
      text: t('server.queue-saved', { name }),
      timeout: 2000,
      type: 'info'
    })
    return data
  },
  state() {
    return api.get(BASE_URL)
  }
}
