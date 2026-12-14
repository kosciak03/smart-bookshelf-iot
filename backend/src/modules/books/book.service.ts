/**
 * @packageDocumentation
 * Data access and business rules for books.
 */
import type { Prisma } from "@prisma/client";
import { NotFoundError, ValidationError } from "../../lib/http-errors.js";
import { prisma } from "../../lib/prisma.js";
import { searchBooks } from "./book-search.js";
import { applyReadingRules, type ReadingIssue, type ReadingPatch, type ReadingState } from "./book-rules.js";
import {
  type BookSortField,
  type CreateBookInput,
  type ListBooksQuery,
  type UpdateBookInput,
} from "./book.schemas.js";

/** Relations included in every book returned by the API. */
export const bookInclude = {
  slot: { select: { id: true, shelfNumber: true, slotNumber: true } },
} satisfies Prisma.BookInclude;

/** Book as returned by the API (with a summary of its shelf slot). */
export type BookDto = Prisma.BookGetPayload<{ include: typeof bookInclude }>;

/** Pagination metadata of a collection response. */
export interface PageMeta {
  page: number;
  pageSize: number;
  total: number;
  totalPages: number;
}

/** A page of books together with pagination metadata. */
export interface BookPage {
  data: BookDto[];
  meta: PageMeta;
}

/** Sort fields that are nullable and should keep `null` values at the end. */
const NULLABLE_SORT_FIELDS: ReadonlySet<BookSortField> = new Set(["rating", "publishedYear"]);

/** Column sort fields (everything except the computed `relevance`). */
type ColumnSortField = Exclude<BookSortField, "relevance">;

/** Prisma `orderBy` with `id` as a tie-breaker, so pages stay stable. */
function buildOrderBy(sort: ColumnSortField, order: Prisma.SortOrder): Prisma.BookOrderByWithRelationInput[] {
  const primary: Prisma.BookOrderByWithRelationInput = NULLABLE_SORT_FIELDS.has(sort)
    ? { [sort]: { sort: order, nulls: "last" } }
    : { [sort]: order };
  return [primary, { id: "asc" }];
}

/** Prisma `where` for the structured filters (everything except the `q` search). */
export function buildBookFilter(query: ListBooksQuery): Prisma.BookWhereInput {
  const conditions: Prisma.BookWhereInput[] = [];
  if (query.status !== undefined) conditions.push({ status: { in: query.status } });
  if (query.location !== undefined) conditions.push({ locationStatus: { in: query.location } });
  if (query.minRating !== undefined) conditions.push({ rating: { gte: query.minRating } });
  if (query.tag !== undefined) conditions.push({ tags: { hasEvery: query.tag } });
  return { AND: conditions };
}

/** Pagination metadata for a 1-based `page`. */
function pageMeta(page: number, pageSize: number, total: number): PageMeta {
  return { page, pageSize, total, totalPages: Math.ceil(total / pageSize) };
}

/**
 * Returns one page of books for the given filters, search phrase and sort.
 *
 * `sort=relevance` ranks the matching ids by search score in memory (ties by
 * title). That is cheap because a single user's catalogue is small; every
 * other sort is done by the database.
 */
export async function listBooks(query: ListBooksQuery): Promise<BookPage> {
  const { page, pageSize, sort, order } = query;
  const where = buildBookFilter(query);

  let scores: Map<string, number> | undefined;
  if (query.q !== undefined) {
    const matches = await searchBooks(query.q);
    scores = new Map(matches.map((match) => [match.id, match.score]));
    where.id = { in: [...scores.keys()] };
  }

  if (sort === "relevance" && scores !== undefined) {
    const candidates = await prisma.book.findMany({ where, select: { id: true, title: true } });
    const direction = order === "asc" ? -1 : 1;
    candidates.sort(
      (a, b) =>
        direction * ((scores.get(b.id) ?? 0) - (scores.get(a.id) ?? 0)) ||
        a.title.localeCompare(b.title) ||
        a.id.localeCompare(b.id),
    );
    const pageIds = candidates.slice((page - 1) * pageSize, page * pageSize).map((book) => book.id);
    const books = await prisma.book.findMany({ where: { id: { in: pageIds } }, include: bookInclude });
    const byId = new Map(books.map((book) => [book.id, book]));
    const data = pageIds.flatMap((id) => byId.get(id) ?? []);
    return { data, meta: pageMeta(page, pageSize, candidates.length) };
  }

  const [data, total] = await prisma.$transaction([
    prisma.book.findMany({
      where,
      include: bookInclude,
      orderBy: buildOrderBy(sort === "relevance" ? "createdAt" : sort, order),
      skip: (page - 1) * pageSize,
      take: pageSize,
    }),
    prisma.book.count({ where }),
  ]);
  return { data, meta: pageMeta(page, pageSize, total) };
}

/**
 * Finds a book by id.
 *
 * @throws {@link NotFoundError} when no book has this id.
 */
export async function getBook(id: string): Promise<BookDto> {
  const book = await prisma.book.findUnique({ where: { id }, include: bookInclude });
  if (book === null) throw new NotFoundError("Book", id);
  return book;
}

/** Picks the reading fields of an input; missing fields stay `undefined`. */
function readingPatch(input: CreateBookInput | UpdateBookInput): ReadingPatch {
  const { status, pageCount, pagesRead, rating, startedAt, finishedAt } = input;
  return { status, pageCount, pagesRead, rating, startedAt, finishedAt };
}

/** Wraps reading-rule violations in a 400 error with `body.<field>` paths. */
function readingRulesError(message: string, issues: ReadingIssue[]): ValidationError {
  return new ValidationError(
    message,
    issues.map(([field, message]) => ({ path: `body.${field}`, message })),
  );
}

/**
 * Applies the reading rules (`book-rules.ts`) to a new book.
 *
 * @returns The input with derived reading fields (status, pagesRead, ...).
 * @throws {@link ValidationError} when the reading fields are inconsistent.
 */
export function resolveNewBook<T extends CreateBookInput>(input: T, now: Date = new Date()): T & ReadingState {
  const { state, issues } = applyReadingRules(null, readingPatch(input), now);
  if (issues.length > 0) throw readingRulesError("Invalid request body", issues);
  return { ...input, ...state };
}

/**
 * Creates a book. A duplicate ISBN surfaces as Prisma P2002, which the error
 * handler maps to 409.
 *
 * @throws {@link ValidationError} when the reading fields are inconsistent.
 */
export async function createBook(input: CreateBookInput): Promise<BookDto> {
  return prisma.book.create({ data: resolveNewBook(input), include: bookInclude });
}

/**
 * Partially updates a book. The reading rules see the merged state (stored
 * values plus patch), so e.g. lowering `pageCount` below the stored
 * `pagesRead` fails.
 *
 * @throws {@link NotFoundError} when no book has this id.
 * @throws {@link ValidationError} when the merged state is inconsistent.
 */
export async function updateBook(id: string, patch: UpdateBookInput): Promise<BookDto> {
  const current = await getBook(id);
  const { state, issues } = applyReadingRules(current, readingPatch(patch), new Date());
  if (issues.length > 0) throw readingRulesError("Update would leave the book in an inconsistent state", issues);
  return prisma.book.update({ where: { id }, data: { ...patch, ...state }, include: bookInclude });
}

/**
 * Deletes a book. Its slot becomes free; its shelf events stay, with `bookId`
 * set to `null` by the foreign key.
 *
 * @throws {@link NotFoundError} when no book has this id.
 */
export async function deleteBook(id: string): Promise<void> {
  const { count } = await prisma.book.deleteMany({ where: { id } });
  if (count === 0) throw new NotFoundError("Book", id);
}
