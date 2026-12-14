/**
 * @packageDocumentation
 * Zod schemas and inferred types for `/api/books`.
 *
 * `rfidUid`, `slotId` and `locationStatus` belong to the shelf module; the
 * strict objects here reject them with 400.
 */
import { BookStatus, LocationStatus } from "@prisma/client";
import { z } from "zod";
import { normalizeIsbn } from "../../lib/isbn.js";

/** ISBN input: hyphens/spaces allowed, ISBN-10 accepted; output is a normalized ISBN-13. */
export const isbnSchema = z.string().transform((value, ctx) => {
  const normalized = normalizeIsbn(value);
  if (normalized === null) {
    ctx.addIssue({ code: "custom", message: "Invalid ISBN (expected a valid ISBN-13 or ISBN-10)" });
    return z.NEVER;
  }
  return normalized;
});

/** Date input: ISO date (`2026-11-23`) or ISO date-time with offset; output is a `Date`. */
const dateSchema = z
  .union([z.iso.datetime({ offset: true }), z.iso.date()])
  .transform((value) => new Date(value));

/** Lower-cases and de-duplicates tags (book body and `tag` filter). */
function normalizeTags(tags: readonly string[]): string[] {
  return [...new Set(tags.map((tag) => tag.toLowerCase()))];
}

/** Tags: trimmed, lower-cased and de-duplicated. */
const tagsSchema = z.array(z.string().trim().min(1).max(50)).max(20).transform(normalizeTags);

/** Field definitions shared by the create and update schemas. */
const bookFields = {
  title: z.string().trim().min(1).max(500),
  author: z.string().trim().min(1).max(500),
  isbn: isbnSchema.nullable(),
  description: z.string().trim().max(10_000).nullable(),
  coverUrl: z.url({ protocol: /^https?$/ }).max(2048).nullable(),
  publisher: z.string().trim().min(1).max(200).nullable(),
  publishedYear: z.int().min(1450).max(2100).nullable(),
  tags: tagsSchema,
  pageCount: z.int().positive().max(100_000).nullable(),
  pagesRead: z.int().min(0),
  rating: z.int().min(1).max(5).nullable(),
  status: z.enum(BookStatus),
  startedAt: dateSchema.nullable(),
  finishedAt: dateSchema.nullable(),
} as const;

/** Values needed to check cross-field invariants of a book. */
export interface BookInvariantFields {
  pageCount?: number | null;
  pagesRead?: number;
  startedAt?: Date | null;
  finishedAt?: Date | null;
}

/**
 * Cross-field checks mirroring the database CHECK constraints. Missing values
 * are skipped.
 *
 * @returns `[path, message]` pairs; empty when consistent.
 */
export function bookInvariantIssues(book: BookInvariantFields): Array<[field: string, message: string]> {
  const issues: Array<[string, string]> = [];
  if (book.pageCount != null && book.pagesRead != null && book.pagesRead > book.pageCount) {
    issues.push(["pagesRead", `pagesRead (${book.pagesRead}) cannot exceed pageCount (${book.pageCount})`]);
  }
  if (book.startedAt != null && book.finishedAt != null && book.finishedAt < book.startedAt) {
    issues.push(["finishedAt", "finishedAt cannot be earlier than startedAt"]);
  }
  return issues;
}

/** Optional (non-key) fields accepted when creating a book. */
const optionalCreateFields = {
  description: bookFields.description.exactOptional(),
  coverUrl: bookFields.coverUrl.exactOptional(),
  publisher: bookFields.publisher.exactOptional(),
  publishedYear: bookFields.publishedYear.exactOptional(),
  tags: bookFields.tags.exactOptional(),
  pageCount: bookFields.pageCount.exactOptional(),
  pagesRead: bookFields.pagesRead.exactOptional(),
  rating: bookFields.rating.exactOptional(),
  status: bookFields.status.exactOptional(),
  startedAt: bookFields.startedAt.exactOptional(),
  finishedAt: bookFields.finishedAt.exactOptional(),
} as const;

/** Body of `POST /api/books`. Only `title` and `author` are required. */
export const createBookSchema = z
  .strictObject({
    title: bookFields.title,
    author: bookFields.author,
    isbn: bookFields.isbn.exactOptional(),
    ...optionalCreateFields,
  })
  .superRefine((book, ctx) => {
    for (const [path, message] of bookInvariantIssues(book)) {
      ctx.addIssue({ code: "custom", path: [path], message });
    }
  });

/**
 * Body of `POST /api/books/import`: the ISBN, optional overrides of fetched
 * fields and an optional slot. Overrides are only format-checked here; the
 * merged book is validated again with {@link createBookSchema}.
 */
export const importBookSchema = z.strictObject({
  isbn: isbnSchema,
  title: bookFields.title.exactOptional(),
  author: bookFields.author.exactOptional(),
  ...optionalCreateFields,
  /** Shelf slot to assign; the book starts as OFF_SHELF until the FSR confirms it. */
  slotId: z.uuid({ message: "slotId must be a valid UUID" }).nullable().exactOptional(),
});

/** Validated body of `POST /api/books/import`. */
export type ImportBookInput = z.output<typeof importBookSchema>;

/** Body of `PATCH /api/books/:id`. Every field is optional; `null` clears a nullable field. */
export const updateBookSchema = z
  .strictObject({
    title: bookFields.title.exactOptional(),
    author: bookFields.author.exactOptional(),
    isbn: bookFields.isbn.exactOptional(),
    description: bookFields.description.exactOptional(),
    coverUrl: bookFields.coverUrl.exactOptional(),
    publisher: bookFields.publisher.exactOptional(),
    publishedYear: bookFields.publishedYear.exactOptional(),
    tags: bookFields.tags.exactOptional(),
    pageCount: bookFields.pageCount.exactOptional(),
    pagesRead: bookFields.pagesRead.exactOptional(),
    rating: bookFields.rating.exactOptional(),
    status: bookFields.status.exactOptional(),
    startedAt: bookFields.startedAt.exactOptional(),
    finishedAt: bookFields.finishedAt.exactOptional(),
  })
  .refine((patch) => Object.keys(patch).length > 0, { message: "At least one field must be provided" });

/**
 * Fields the book list can be sorted by. `relevance` ranks search matches and
 * is only allowed together with `q`.
 */
export const BOOK_SORT_FIELDS = [
  "relevance",
  "title",
  "author",
  "createdAt",
  "updatedAt",
  "rating",
  "publishedYear",
] as const;

/** Sort fields whose natural default direction is ascending (A→Z). */
const ASCENDING_BY_DEFAULT: ReadonlySet<string> = new Set(["title", "author"]);

/** Maximum length of the `q` search phrase. */
export const SEARCH_QUERY_MAX_LENGTH = 200;
/** Maximum number of whitespace-separated terms in `q`. */
export const SEARCH_MAX_TERMS = 10;

/**
 * Turns a multi-value query parameter into a list. Accepts `status=READ,READING`
 * as well as `status=READ&status=READING`; empty items are dropped and an
 * empty list becomes `undefined` (no filter). Non-string input is returned
 * unchanged so the schema reports it.
 */
function splitListParam(value: unknown): unknown {
  if (value === undefined) return undefined;
  const parts = Array.isArray(value) ? value : [value];
  if (!parts.every((part) => typeof part === "string")) return value;
  const items = parts.flatMap((part) => part.split(",")).map((item) => item.trim()).filter((item) => item !== "");
  return items.length > 0 ? items : undefined;
}

/** Multi-value enum query parameter; yields a de-duplicated list or `undefined`. */
function enumListParam<const T extends readonly [string, ...string[]]>(values: T) {
  return z.preprocess(
    splitListParam,
    z
      .array(z.enum(values))
      .max(values.length * 2)
      .transform((items) => [...new Set(items)])
      .optional(),
  );
}

/** Query string of `GET /api/books`: pagination, filters, search and sorting. */
export const listBooksQuerySchema = z
  .strictObject({
    page: z.coerce.number().int().min(1).default(1),
    pageSize: z.coerce.number().int().min(1).max(100).default(20),
    /** Search phrase: every term must match the title, author, publisher, ISBN or a tag (typos tolerated). */
    q: z
      .string()
      .trim()
      .max(SEARCH_QUERY_MAX_LENGTH)
      .transform((value) => (value === "" ? undefined : value))
      .optional(),
    /** Reading status filter (any of the given values). */
    status: enumListParam(Object.values(BookStatus) as [BookStatus, ...BookStatus[]]),
    /** Shelf location filter (any of the given values). */
    location: enumListParam(Object.values(LocationStatus) as [LocationStatus, ...LocationStatus[]]),
    /** Minimum rating 1–5; unrated books are excluded. */
    minRating: z.coerce.number().int().min(1).max(5).optional(),
    /** Tag filter: the book must have every given tag (case-insensitive). */
    tag: z.preprocess(
      splitListParam,
      z
        .array(z.string().max(50))
        .max(20)
        .transform(normalizeTags)
        .optional(),
    ),
    /** Defaults to `relevance` when `q` is given, otherwise `createdAt`. */
    sort: z.enum(BOOK_SORT_FIELDS).optional(),
    /** Defaults to `asc` for `title` and `author`, otherwise `desc`. */
    order: z.enum(["asc", "desc"]).optional(),
  })
  .superRefine((query, ctx) => {
    if (query.sort === "relevance" && query.q === undefined) {
      ctx.addIssue({ code: "custom", path: ["sort"], message: "sort=relevance requires a search phrase (q)" });
    }
    if (query.q !== undefined && query.q.split(/\s+/).length > SEARCH_MAX_TERMS) {
      ctx.addIssue({ code: "custom", path: ["q"], message: `q can contain at most ${SEARCH_MAX_TERMS} words` });
    }
  })
  .transform((query) => {
    const sort = query.sort ?? (query.q !== undefined ? "relevance" : "createdAt");
    const order = query.order ?? (ASCENDING_BY_DEFAULT.has(sort) ? "asc" : "desc");
    return { ...query, sort, order };
  });

/** Route parameters of `/api/books/:id`. */
export const bookIdParamsSchema = z.object({
  id: z.uuid({ message: "Book id must be a valid UUID" }),
});

/** Validated body of `POST /api/books`. */
export type CreateBookInput = z.output<typeof createBookSchema>;
/** Validated body of `PATCH /api/books/:id`. */
export type UpdateBookInput = z.output<typeof updateBookSchema>;
/** Validated query of `GET /api/books`. */
export type ListBooksQuery = z.output<typeof listBooksQuerySchema>;
/** Sortable field name. */
export type BookSortField = (typeof BOOK_SORT_FIELDS)[number];
