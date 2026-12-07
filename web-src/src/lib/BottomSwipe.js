import player from '@/api/player'
import { ref } from 'vue'

const SWIPE_THRESHOLD_PX = 44
const SWIPE_MAX_DURATION_MS = 900
const SWIPE_FEEDBACK_LIMIT_PX = 36

const clampOffset = (value) =>
  Math.max(-SWIPE_FEEDBACK_LIMIT_PX, Math.min(SWIPE_FEEDBACK_LIMIT_PX, value))

const isHorizontalGesture = (gesture) => {
  const elapsed = Date.now() - gesture.startTime
  return (
    Math.abs(gesture.dx) >= SWIPE_THRESHOLD_PX &&
    Math.abs(gesture.dx) > Math.abs(gesture.dy) * 1.3 &&
    elapsed < SWIPE_MAX_DURATION_MS
  )
}

const triggerSwipeTrack = (direction) => {
  if (direction < 0) {
    player.next()
  } else {
    player.previous()
  }
}

const createGestureState = () => ({
  blockNextClick: false,
  dx: 0,
  dy: 0,
  resetTimer: 0,
  startTime: 0,
  startX: 0,
  startY: 0
})

export const useBottomSwipe = (queueStore, uiStore) => {
  const swipeOffsetX = ref(0)
  const tracking = ref(false)
  const gesture = createGestureState()

  const resetSwipe = () => {
    tracking.value = false
    swipeOffsetX.value = 0
    gesture.dx = 0
    gesture.dy = 0
  }

  const onTouchStart = (event) => {
    if (
      queueStore.isEmpty ||
      uiStore.showPlayerMenu ||
      event.touches.length !== 1 ||
      event.target?.closest('.dropdown')
    ) {
      resetSwipe()
      return
    }
    const [touch] = event.touches
    Object.assign(gesture, {
      dx: 0,
      dy: 0,
      startTime: Date.now(),
      startX: touch.clientX,
      startY: touch.clientY
    })
    tracking.value = true
  }

  const onTouchMove = (event) => {
    if (!tracking.value || event.touches.length !== 1) {
      return
    }
    const [touch] = event.touches
    gesture.dx = touch.clientX - gesture.startX
    gesture.dy = touch.clientY - gesture.startY
    if (
      Math.abs(gesture.dx) > 12 &&
      Math.abs(gesture.dx) > Math.abs(gesture.dy) * 1.2
    ) {
      swipeOffsetX.value = clampOffset(gesture.dx * 0.45)
    }
  }

  const blockClickBriefly = () => {
    gesture.blockNextClick = true
    window.clearTimeout(gesture.resetTimer)
    gesture.resetTimer = window.setTimeout(() => {
      gesture.blockNextClick = false
    }, 350)
  }

  const onTouchEnd = () => {
    if (!tracking.value) {
      return
    }
    const horizontal = isHorizontalGesture(gesture)
    const direction = gesture.dx
    resetSwipe()
    if (!horizontal) {
      return
    }
    blockClickBriefly()
    triggerSwipeTrack(direction)
  }

  const onClickCapture = (event) => {
    if (gesture.blockNextClick) {
      event.preventDefault()
      event.stopPropagation()
      gesture.blockNextClick = false
    }
  }

  return {
    onClickCapture,
    onTouchCancel: resetSwipe,
    onTouchEnd,
    onTouchMove,
    onTouchStart,
    swipeOffsetX,
    tracking
  }
}
