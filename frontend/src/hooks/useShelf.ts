/**
 * @packageDocumentation
 * Live smart shelf state: a cached query of `GET /api/shelf`, refreshed when
 * the backend announces a change over Server-Sent Events, plus the locate
 * actions (blink a book's or a slot's LED, switch it off) and the assignment
 * of a book to a slot and an RFID sticker.
 */
import { useMutation, useQuery, useQueryClient } from '@tanstack/react-query'
import { useEffect, useState, useSyncExternalStore } from 'react'
import type { Book } from '../api/books'
import type { ApiError } from '../api/client'
import {
  assignRfid,
  assignSlot,
  fetchShelf,
  locateBook,
  locateSlot,
  SHELF_STREAM_URL,
  stopLocateSlot,
  type LocatedSlot,
  type ShelfSlot,
} from '../api/shelf'
import { bookKeys } from './useBooks'

/** Query key of the shelf state. */
export const SHELF_KEY = ['shelf'] as const

/** Whether the live stream is connected; while it is, polling is not needed. */
let streamOpen = false
/** Components waiting for changes of {@link streamOpen}. */
const streamListeners = new Set<() => void>()

/** Updates the stream state and notifies subscribers. */
function setStreamOpen(open: boolean): void {
  if (streamOpen === open) return
  streamOpen = open
  streamListeners.forEach((listener) => listener())
}

/** Subscribes to stream state changes (for `useSyncExternalStore`). */
function subscribeStream(listener: () => void): () => void {
  streamListeners.add(listener)
  return () => streamListeners.delete(listener)
}

/**
 * Loads the shelf state. It is refreshed by the live stream; only while the
 * stream is down (e.g. a proxy that buffers it) is it polled every 30 s.
 */
export function useShelf() {
  const live = useSyncExternalStore(subscribeStream, () => streamOpen)
  return useQuery({ queryKey: SHELF_KEY, queryFn: ({ signal }) => fetchShelf(signal), refetchInterval: live ? false : 30_000 })
}

/** Change kinds announced by the backend (`ShelfChange.reason`). */
type ShelfChangeReason = 'device' | 'slot' | 'rfid' | 'highlight' | 'assignment'

/**
 * Whether a shelf change can alter book data (location status, slot, tag)
 * and therefore the book lists and statistics. LED highlights and device
 * status only change the shelf itself.
 *
 * @param reason - Reason sent with the event, if it could be read.
 */
export function affectsBooks(reason: ShelfChangeReason | undefined): boolean {
  return reason !== 'highlight' && reason !== 'device'
}

/**
 * Subscribes to `/api/shelf/stream` and refreshes the shelf whenever the
 * backend reports a change. Book lists and statistics are refreshed only for
 * changes that can affect books (a book placed or taken, an RFID scan, a new
 * assignment), not for every LED blink. Mount once, in the layout.
 */
export function useShelfStream(): void {
  const queryClient = useQueryClient()
  useEffect(() => {
    if (typeof EventSource === 'undefined') return
    const source = new EventSource(SHELF_STREAM_URL)
    const onChange = (event: MessageEvent<string>) => {
      let reason: ShelfChangeReason | undefined
      try {
        reason = (JSON.parse(event.data) as { reason?: ShelfChangeReason }).reason
      } catch {
        reason = undefined
      }
      void queryClient.invalidateQueries({ queryKey: SHELF_KEY })
      if (affectsBooks(reason)) {
        void queryClient.invalidateQueries({ queryKey: bookKeys.all })
        void queryClient.invalidateQueries({ queryKey: ['stats'] })
      }
    }
    source.addEventListener('shelf', onChange)
    source.addEventListener('open', () => setStreamOpen(true))
    source.addEventListener('error', () => setStreamOpen(false))
    return () => {
      source.close()
      setStreamOpen(false)
    }
  }, [queryClient])
}

/** Refreshes the shelf state after a locate action. */
function useRefreshShelf() {
  const queryClient = useQueryClient()
  return () => queryClient.invalidateQueries({ queryKey: SHELF_KEY })
}

/** Blinks the slot of a book (`POST /api/books/:id/locate`). */
export function useLocateBook() {
  const onSuccess = useRefreshShelf()
  return useMutation<LocatedSlot, ApiError, string>({ mutationFn: locateBook, onSuccess })
}

/** Blinks a slot (`POST /api/shelf/slots/:id/locate`). */
export function useLocateSlot() {
  const onSuccess = useRefreshShelf()
  return useMutation<LocatedSlot, ApiError, string>({ mutationFn: locateSlot, onSuccess })
}

/** Switches a slot's blinking off (`DELETE /api/shelf/slots/:id/locate`). */
export function useStopLocate() {
  const onSuccess = useRefreshShelf()
  return useMutation<void, ApiError, string>({ mutationFn: stopLocateSlot, onSuccess })
}

/** Stores an updated book and refreshes everything that shows shelf assignments. */
function useAfterAssignment() {
  const queryClient = useQueryClient()
  return (book: Book) => {
    queryClient.setQueryData(bookKeys.detail(book.id), book)
    void queryClient.invalidateQueries({ queryKey: ['books', 'list'] })
    return queryClient.invalidateQueries({ queryKey: SHELF_KEY })
  }
}

/**
 * Assigns a book to a slot, or removes it from the shelf plan (`PUT /api/books/:id/slot`).
 */
export function useAssignSlot(bookId: string) {
  const onSuccess = useAfterAssignment()
  return useMutation<Book, ApiError, string | null>({ mutationFn: (slotId) => assignSlot(bookId, slotId), onSuccess })
}

/**
 * Links an RFID sticker to a book, or removes the link (`PUT /api/books/:id/rfid`).
 */
export function useAssignRfid(bookId: string) {
  const onSuccess = useAfterAssignment()
  return useMutation<Book, ApiError, string | null>({ mutationFn: (uid) => assignRfid(bookId, uid), onSuccess })
}

/**
 * Current time, re-rendered every second while `active` (for countdowns).
 *
 * @param active - Whether a countdown is visible.
 */
export function useNow(active: boolean): number {
  const [now, setNow] = useState(() => Date.now())
  useEffect(() => {
    if (!active) return
    setNow(Date.now())
    const timer = setInterval(() => setNow(Date.now()), 1000)
    return () => clearInterval(timer)
  }, [active])
  return now
}

/**
 * Seconds until a highlight switches itself off.
 *
 * @param now - Current time (ms).
 * @returns Whole seconds left, or `null` when the slot is not blinking for LOCATE.
 */
export function locateSecondsLeft(slot: ShelfSlot | undefined, now: number): number | null {
  if (!slot || slot.highlight !== 'LOCATE' || slot.highlightUntil === null) return null
  return Math.max(0, Math.ceil((Date.parse(slot.highlightUntil) - now) / 1000))
}
