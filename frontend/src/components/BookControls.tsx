/**
 * @packageDocumentation
 * Reading controls under the cover on the book page: rating, progress
 * ("I'm on page …"), reading status and the smart shelf card.
 *
 * The backend applies the reading rules (progress → status, status → dates),
 * so the controls only send the user's intent and show the returned state.
 */
import { useEffect, useState, type FormEvent, type ReactNode } from 'react'
import { BOOK_STATUSES, type Book } from '../api/books'
import { useUpdateBook } from '../hooks/useBooks'
import { locateSecondsLeft, useNow, useShelf } from '../hooks/useShelf'
import { useI18n } from '../i18n/core'
import { ProgressBar } from './BookBadges'
import { InlineError } from './Feedback'
import { findSlot, LocateButton } from './LocateButton'
import { RatingStars } from './RatingStars'
import { ShelfAssignment } from './ShelfAssignment'
import { slotStateText } from './ShelfStrip'

/**
 * Card with a small uppercase label.
 *
 * @param props.aside - Optional element on the right of the label.
 */
function Card({ label, aside, children }: { label: string; aside?: ReactNode; children: ReactNode }) {
  return (
    <section aria-label={label} className="space-y-2.5 rounded-ui border border-line bg-surface p-3.5">
      <div className="flex items-center justify-between gap-2">
        <h2 className="text-[13px] font-medium uppercase tracking-[0.08em] text-muted">{label}</h2>
        {aside}
      </div>
      {children}
    </section>
  )
}

/** Star rating, offered only for books being read or already read. */
export function RatingCard({ book }: { book: Book }) {
  const { t } = useI18n()
  const update = useUpdateBook(book.id)
  const disabled = book.status === 'WANT_TO_READ'
  return (
    <Card label={t('controls.rating')}>
      <RatingStars size="md" value={book.rating} disabled={disabled || update.isPending} onChange={(rating) => update.mutate({ rating })} />
      {disabled && <p className="text-[13px] text-muted">{t('controls.rateHint')}</p>}
      <InlineError error={update.error} />
    </Card>
  )
}

/**
 * Reading progress: the page the reader has reached, saved on demand. The last
 * page marks the book as read (backend rule).
 */
export function ProgressCard({ book }: { book: Book }) {
  const { t } = useI18n()
  const update = useUpdateBook(book.id)
  const [page, setPage] = useState(String(book.pagesRead))
  const [invalid, setInvalid] = useState<string | null>(null)

  // Show the value derived by the server (e.g. pagesRead = pageCount after "Read").
  useEffect(() => setPage(String(book.pagesRead)), [book.pagesRead])

  const handleSave = (event: FormEvent) => {
    event.preventDefault()
    const value = Number(page)
    if (!Number.isInteger(value) || value < 0 || (book.pageCount !== null && value > book.pageCount)) {
      setInvalid(book.pageCount === null ? t('controls.pageNumber') : t('controls.pageRange', { max: book.pageCount }))
      return
    }
    setInvalid(null)
    if (value !== book.pagesRead) update.mutate({ pagesRead: value })
  }

  return (
    <Card label={t('controls.progress')}>
      {book.pageCount !== null ? (
        <ProgressBar pagesRead={book.pagesRead} pageCount={book.pageCount} size="md" />
      ) : (
        <p className="text-[13px] text-muted">{t('controls.addPagesHint')}</p>
      )}
      <form onSubmit={handleSave} noValidate className="flex flex-wrap items-center gap-2">
        <label htmlFor="current-page" className="text-muted">
          {t('controls.onPage')}
        </label>
        <input
          id="current-page"
          type="number"
          inputMode="numeric"
          min={0}
          max={book.pageCount ?? undefined}
          value={page}
          onChange={(event) => setPage(event.target.value)}
          aria-invalid={invalid !== null}
          className="h-10 w-20 rounded-ui border border-line bg-canvas px-2 text-ink outline-none focus:border-accent focus:ring-2 focus:ring-accent/25 aria-[invalid=true]:border-danger"
        />
        {book.pageCount !== null && <span className="text-muted">{t('controls.ofTotal', { total: book.pageCount })}</span>}
        <button
          type="submit"
          disabled={update.isPending}
          className="ml-auto h-10 rounded-ui border border-accent px-4 font-bold text-ink hover:bg-raised disabled:opacity-60"
        >
          {t('controls.save')}
        </button>
      </form>
      {invalid && <p className="text-[13px] text-danger">{invalid}</p>}
      <InlineError error={update.error} />
    </Card>
  )
}

/** Segmented control of the reading status. */
export function StatusControl({ book }: { book: Book }) {
  const { t, formatDate } = useI18n()
  const update = useUpdateBook(book.id)
  const started = formatDate(book.startedAt)
  const finished = formatDate(book.finishedAt)
  return (
    <div className="space-y-2">
      <div className="grid grid-cols-3 overflow-hidden rounded-ui border border-line bg-surface" role="group" aria-label={t('controls.statusGroup')}>
        {BOOK_STATUSES.map((status, index) => {
          const active = book.status === status
          return (
            <button
              key={status}
              type="button"
              aria-pressed={active}
              disabled={update.isPending}
              onClick={() => !active && update.mutate({ status })}
              className={`h-11 px-1 text-[14px] transition-colors ${index > 0 ? 'border-l border-line' : ''} ${
                active ? 'bg-accent font-bold text-on-accent' : 'text-ink hover:bg-raised'
              } disabled:opacity-70`}
            >
              {t(`status.${status}`)}
            </button>
          )
        })}
      </div>
      {(started || finished) && (
        <p className="text-[13px] text-muted">
          {started && t('controls.started', { date: started })}
          {started && finished && ' · '}
          {finished && t('controls.finished', { date: finished })}
        </p>
      )}
      {book.status === 'READ' && <p className="text-[13px] text-muted">{t('controls.reread')}</p>}
      {book.status !== 'WANT_TO_READ' && <p className="text-[13px] text-muted">{t('controls.backToWant')}</p>}
      <InlineError error={update.error} />
    </div>
  )
}

/**
 * Smart shelf card: slot, live state, RFID tag, "Find on shelf" and the
 * assignment of the slot and the sticker.
 */
export function ShelfCard({ book }: { book: Book }) {
  const { t } = useI18n()
  const { data: shelf } = useShelf()
  const slot = book.slot ? findSlot(shelf?.slots, book.slot.id) : undefined
  const now = useNow(slot?.highlight === 'LOCATE')
  const state = slot ? slotStateText(slot, locateSecondsLeft(slot, now), t) : t(`location.${book.locationStatus}`)

  return (
    <Card
      label={t('controls.onShelf')}
      aside={
        book.slot && (
          <span className="rounded-ui bg-accent-soft px-2 py-0.5 text-[13px] font-medium">
            {t('shelf.slotCode', { number: String(book.slot.slotNumber).padStart(2, '0') })}
          </span>
        )
      }
    >
      {book.slot ? (
        <>
          <dl className="grid grid-cols-[auto_1fr] gap-x-3 gap-y-1 text-[15px]">
            <dt className="text-muted">{t('controls.state')}</dt>
            <dd>{state}</dd>
            <dt className="text-muted">{t('controls.rfid')}</dt>
            <dd className="break-all">{book.rfidUid ?? t('controls.noTag')}</dd>
          </dl>
          <LocateButton bookId={book.id} slotId={book.slot.id} variant="panel" />
          <p className="text-[13px] text-muted">{t('controls.ledNote')}</p>
        </>
      ) : (
        <p className="text-[15px] text-muted">
          {t('controls.noSlot')} {book.rfidUid ? t('controls.noSlotWithTag') : t('controls.noSlotWithoutTag')}
        </p>
      )}
      <ShelfAssignment book={book} />
    </Card>
  )
}
