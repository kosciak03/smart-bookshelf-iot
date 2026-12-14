/**
 * @packageDocumentation
 * Shared check that a shelf slot exists and can take a book (used when a
 * book is imported with a slot and when a slot is assigned later).
 */
import { ConflictError, ValidationError } from "../../lib/http-errors.js";
import { prisma } from "../../lib/prisma.js";

/** Slot fields the callers need after the check. */
export interface AvailableSlot {
  id: string;
  slotNumber: number;
  isOccupied: boolean;
}

/**
 * Ensures the slot exists and is not assigned to another book.
 *
 * @param bookId - Book that will get the slot; its own current slot counts as free.
 * @throws {@link ValidationError} (400) when the slot does not exist.
 * @throws {@link ConflictError} (409, `SLOT_CONFLICT`) when another book holds the slot.
 */
export async function assertSlotAvailable(slotId: string, bookId?: string): Promise<AvailableSlot> {
  const slot = await prisma.shelfSlot.findUnique({
    where: { id: slotId },
    select: { id: true, slotNumber: true, isOccupied: true, book: { select: { id: true } } },
  });
  if (slot === null) {
    throw new ValidationError("Invalid request body", [{ path: "body.slotId", message: `Shelf slot '${slotId}' does not exist` }]);
  }
  if (slot.book !== null && slot.book.id !== bookId) {
    throw new ConflictError("SLOT_CONFLICT", `Shelf slot ${slot.slotNumber} is already assigned to another book`);
  }
  return { id: slot.id, slotNumber: slot.slotNumber, isOccupied: slot.isOccupied };
}
