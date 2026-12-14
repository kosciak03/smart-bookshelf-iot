/**
 * @packageDocumentation
 * Assignment of a book to the physical shelf, shown in the shelf card of the
 * book page: the slot it lives in and the RFID sticker that identifies it.
 *
 * Linking a sticker works without typing: the user holds a new sticker to the
 * shelf reader, the backend keeps the unknown UID as the *pending tag* and
 * announces it over the live stream, and the panel offers it with one button.
 * Typing the code by hand remains possible (shelf offline, no reader).
 */
import { Nfc, X } from 'lucide-react'
import { useState, type FormEvent } from 'react'
import type { Book } from '../api/books'
import { normalizeUid, type ShelfSlot } from '../api/shelf'
import { useAssignRfid, useAssignSlot, useShelf } from '../hooks/useShelf'
import { useI18n } from '../i18n/core'
import { BUTTON_PRIMARY, BUTTON_SECONDARY, FIELD } from '../lib/ui'
import { InlineError } from './Feedback'

/** Slot picker: every slot of the shelf, with those of other books disabled. */
function SlotPicker({ book, slots }: { book: Book; slots: ShelfSlot[] }) {
  const { t } = useI18n()
  const assign = useAssignSlot(book.id)
  const code = (slot: ShelfSlot) => String(slot.slotNumber).padStart(2, '0')

  return (
    <div className="space-y-1.5">
      <label htmlFor="assign-slot" className="text-[13px] text-muted">
        {t('assign.slotLabel')}
      </label>
      <select
        id="assign-slot"
        value={book.slot?.id ?? ''}
        disabled={assign.isPending || slots.length === 0}
        onChange={(event) => assign.mutate(event.target.value === '' ? null : event.target.value)}
        className={FIELD}
      >
        <option value="">{t('assign.noSlot')}</option>
        {slots.map((slot) => {
          const otherBook = slot.book !== null && slot.book.id !== book.id ? slot.book : null
          return (
            <option key={slot.id} value={slot.id} disabled={otherBook !== null}>
              {otherBook
                ? t('assign.slotTaken', { number: code(slot), title: otherBook.title })
                : t('assign.slotFree', { number: code(slot) })}
            </option>
          )
        })}
      </select>
      {slots.length === 0 && <p className="text-[13px] text-muted">{t('assign.noSlots')}</p>}
      <InlineError error={assign.error} />
    </div>
  )
}

/** RFID sticker: the linked code with "Remove", or the linking flow. */
function TagLinker({ book }: { book: Book }) {
  const { t, locale } = useI18n()
  const { data: shelf } = useShelf()
  const assign = useAssignRfid(book.id)
  const [typed, setTyped] = useState('')
  const [invalid, setInvalid] = useState(false)

  const pending = shelf?.pendingTag ?? null
  const online = shelf?.device.online ?? false

  const handleManual = (event: FormEvent) => {
    event.preventDefault()
    const uid = normalizeUid(typed)
    setInvalid(uid === null)
    if (uid !== null) assign.mutate(uid, { onSuccess: () => setTyped('') })
  }

  if (book.rfidUid !== null) {
    return (
      <div className="space-y-1.5">
        <p className="text-[13px] text-muted">{t('assign.tagLabel')}</p>
        <div className="flex items-center gap-2">
          <code className="min-w-0 flex-1 break-all rounded-ui bg-raised px-2.5 py-2 text-[14px]">{book.rfidUid}</code>
          <button type="button" className={BUTTON_SECONDARY} disabled={assign.isPending} onClick={() => assign.mutate(null)}>
            <X className="h-4 w-4" aria-hidden="true" />
            {t('assign.unlink')}
          </button>
        </div>
        <InlineError error={assign.error} />
      </div>
    )
  }

  return (
    <div className="space-y-2">
      <p className="text-[13px] text-muted">{t('assign.tagLabel')}</p>
      {pending ? (
        <div className="space-y-2 rounded-ui border border-accent bg-accent-soft p-2.5" role="status">
          <p className="text-[14px]">
            {t('assign.scanned', { time: new Date(pending.scannedAt).toLocaleTimeString(locale) })}
          </p>
          <code className="block break-all text-[15px] font-bold">{pending.uid}</code>
          <button type="button" className={`${BUTTON_PRIMARY} w-full`} disabled={assign.isPending} onClick={() => assign.mutate(pending.uid)}>
            <Nfc className="h-4 w-4" aria-hidden="true" />
            {t('assign.linkScanned')}
          </button>
        </div>
      ) : (
        <p className="flex items-start gap-2 text-[14px]" role="status">
          <Nfc className="mt-0.5 h-4 w-4 shrink-0 text-muted" aria-hidden="true" />
          {online ? t('assign.scanPrompt') : t('assign.shelfOffline')}
        </p>
      )}
      <form onSubmit={handleManual} noValidate className="space-y-1.5">
        <label htmlFor="assign-uid" className="text-[13px] text-muted">
          {t('assign.manualLabel')}
        </label>
        <div className="flex gap-2">
          <input
            id="assign-uid"
            value={typed}
            onChange={(event) => setTyped(event.target.value)}
            placeholder="04A1B2C3D4E501"
            autoComplete="off"
            spellCheck={false}
            aria-invalid={invalid}
            className={`${FIELD} font-mono`}
          />
          <button type="submit" className={BUTTON_SECONDARY} disabled={assign.isPending || typed.trim() === ''}>
            {t('assign.link')}
          </button>
        </div>
        {invalid && <p className="text-[13px] text-danger">{t('assign.invalidUid')}</p>}
      </form>
      <InlineError error={assign.error} />
    </div>
  )
}

/** Collapsible panel with the slot picker and the RFID sticker. */
export function ShelfAssignment({ book }: { book: Book }) {
  const { t } = useI18n()
  const { data: shelf } = useShelf()
  const [open, setOpen] = useState(false)

  if (!open) {
    return (
      <button type="button" className={`${BUTTON_SECONDARY} w-full`} aria-expanded={false} onClick={() => setOpen(true)}>
        {book.slot === null || book.rfidUid === null ? t('assign.open') : t('assign.change')}
      </button>
    )
  }

  return (
    <div className="space-y-3 border-t border-line pt-3">
      <SlotPicker book={book} slots={shelf?.slots ?? []} />
      <TagLinker book={book} />
      <button type="button" className={`${BUTTON_SECONDARY} w-full`} aria-expanded onClick={() => setOpen(false)}>
        {t('assign.done')}
      </button>
    </div>
  )
}
