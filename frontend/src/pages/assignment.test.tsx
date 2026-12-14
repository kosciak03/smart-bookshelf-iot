/**
 * @packageDocumentation
 * Tests of the shelf assignment on the book page: choosing a slot, linking
 * the RFID sticker scanned at the shelf, typing a code by hand and removing it.
 */
import { screen, waitFor, within } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { beforeEach, describe, expect, it } from 'vitest'
import type { Book } from '../api/books'
import type { ShelfState } from '../api/shelf'
import { makeBook, makeShelf, makeSlot, mockApi, renderApp } from '../test/utils'

/** A book without slot and sticker. */
const BOOK = makeBook({ id: 'solaris', title: 'Solaris' })

/** Slot 1 belongs to another book; slots 2 and 3 are free. */
const SLOTS = [
  makeSlot(1, { book: { id: 'other', title: 'Clean Code', author: 'Robert C. Martin', coverUrl: null, locationStatus: 'ON_SHELF' } }),
  makeSlot(2),
  makeSlot(3),
]

/**
 * Mocks the book, the shelf and the assignment endpoints. The book returned
 * by `PUT` reflects the request, like the backend.
 *
 * @param shelf - Shelf state overrides (pending tag, device).
 * @param book - Initial book.
 */
function mockAssignmentApi(shelf: Partial<ShelfState> = {}, book: Book = BOOK) {
  let current = book
  return mockApi(({ method, url, body }) => {
    if (url === '/api/shelf') return [200, { data: { ...makeShelf(SLOTS), ...shelf } }]
    if (method === 'GET' && url === `/api/books/${book.id}`) return [200, { data: current }]
    if (method === 'PUT' && url === `/api/books/${book.id}/slot`) {
      const { slotId } = body as { slotId: string | null }
      const slot = SLOTS.find((candidate) => candidate.id === slotId)
      current = { ...current, slotId, slot: slot ? { id: slot.id, shelfNumber: 1, slotNumber: slot.slotNumber } : null }
      return [200, { data: current }]
    }
    if (method === 'PUT' && url === `/api/books/${book.id}/rfid`) {
      const { uid } = body as { uid: string | null }
      if (uid === '04AAAAAAAAAAAA') {
        return [409, { error: { code: 'RFID_CONFLICT', message: 'This RFID tag is already linked to another book' } }]
      }
      current = { ...current, rfidUid: uid }
      return [200, { data: current }]
    }
    return undefined
  })
}

/** Opens the assignment panel and returns the shelf card. */
async function openPanel() {
  const card = await screen.findByRole('region', { name: 'On the shelf' })
  await userEvent.click(within(card).getByRole('button', { name: 'Assign slot and RFID sticker' }))
  return card
}

beforeEach(() => localStorage.clear())

describe('shelf assignment', () => {
  it('assigns a free slot; slots of other books cannot be chosen', async () => {
    const requests = mockAssignmentApi()
    renderApp(`/books/${BOOK.id}`)
    const card = await openPanel()

    const select = within(card).getByRole('combobox', { name: 'Shelf slot' })
    expect(within(select).getByRole('option', { name: 'Slot 01 – Clean Code' })).toBeDisabled()
    await userEvent.selectOptions(select, 'Slot 02 – free')

    await waitFor(() => expect(within(card).getByText('SLOT 02')).toBeInTheDocument())
    expect(requests).toContainEqual({ method: 'PUT', url: `/api/books/${BOOK.id}/slot`, body: { slotId: SLOTS[1]!.id } })
  })

  it('links the sticker just scanned at the shelf with one click', async () => {
    const requests = mockAssignmentApi({ pendingTag: { uid: '04A1B2C3D4E599', shelfNumber: 1, scannedAt: new Date().toISOString() } })
    renderApp(`/books/${BOOK.id}`)
    const card = await openPanel()

    expect(await within(card).findByText('04A1B2C3D4E599')).toBeInTheDocument()
    await userEvent.click(within(card).getByRole('button', { name: 'Link this sticker' }))

    await waitFor(() => expect(within(card).getByRole('button', { name: 'Remove' })).toBeInTheDocument())
    expect(requests).toContainEqual({ method: 'PUT', url: `/api/books/${BOOK.id}/rfid`, body: { uid: '04A1B2C3D4E599' } })
  })

  it('asks to scan a sticker and accepts a typed code', async () => {
    const requests = mockAssignmentApi()
    renderApp(`/books/${BOOK.id}`)
    const card = await openPanel()

    expect(await within(card).findByText(/Hold the new sticker to the reader/)).toBeInTheDocument()
    const input = within(card).getByRole('textbox', { name: 'Or type the code (hex)' })

    await userEvent.type(input, '04-A1-B2')
    await userEvent.click(within(card).getByRole('button', { name: 'Link' }))
    expect(within(card).getByText('Enter 8, 14 or 20 hex characters (0–9, A–F).')).toBeInTheDocument()
    expect(requests.some((request) => request.method === 'PUT')).toBe(false)

    await userEvent.clear(input)
    await userEvent.type(input, '04:a1:b2:c3')
    await userEvent.click(within(card).getByRole('button', { name: 'Link' }))
    await waitFor(() =>
      expect(requests).toContainEqual({ method: 'PUT', url: `/api/books/${BOOK.id}/rfid`, body: { uid: '04A1B2C3' } }),
    )
  })

  it('shows a conflict and removes a linked sticker', async () => {
    const requests = mockAssignmentApi()
    renderApp(`/books/${BOOK.id}`)
    const card = await openPanel()

    await userEvent.type(within(card).getByRole('textbox', { name: 'Or type the code (hex)' }), '04AAAAAAAAAAAA')
    await userEvent.click(within(card).getByRole('button', { name: 'Link' }))
    expect(await within(card).findByRole('alert')).toHaveTextContent('already linked to another book')

    await userEvent.clear(within(card).getByRole('textbox', { name: 'Or type the code (hex)' }))
    await userEvent.type(within(card).getByRole('textbox', { name: 'Or type the code (hex)' }), '04A1B2C3')
    await userEvent.click(within(card).getByRole('button', { name: 'Link' }))
    await userEvent.click(await within(card).findByRole('button', { name: 'Remove' }))

    await waitFor(() => expect(within(card).getByRole('textbox', { name: 'Or type the code (hex)' })).toBeInTheDocument())
    expect(requests.at(-1)).toEqual({ method: 'PUT', url: `/api/books/${BOOK.id}/rfid`, body: { uid: null } })
  })

  it('tells the user to type the code when the shelf is offline (Polish)', async () => {
    mockAssignmentApi({ device: { online: false, lastSeen: null } })
    renderApp(`/books/${BOOK.id}`, 'pl')
    const card = await screen.findByRole('region', { name: 'Na półce' })
    await userEvent.click(within(card).getByRole('button', { name: 'Przypisz slot i naklejkę RFID' }))
    expect(await within(card).findByText('Półka jest offline. Wpisz kod naklejki poniżej.')).toBeInTheDocument()
  })
})
