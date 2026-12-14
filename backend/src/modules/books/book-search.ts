/**
 * @packageDocumentation
 * Text search over books with the PostgreSQL `pg_trgm` extension.
 *
 * Every whitespace-separated term of the phrase must match at least one of:
 * title, author or publisher (substring or trigram word similarity, ignoring
 * case and diacritics, so small typos and missing Polish letters still match),
 * the ISBN (hyphens ignored, ISBN-10 converted) or a tag (exact, any case).
 *
 * Relevance: a substring match beats a fuzzy one and title outweighs author
 * and publisher; the per-term scores are summed.
 *
 * Each branch of the condition has an index, so PostgreSQL can use a bitmap
 * OR instead of a sequential scan:
 * - text columns go through `immutable_unaccent()` and have trigram GIN
 *   expression indexes (migration `add_search_trigram_indexes`) serving both
 *   `ILIKE` and the `<%` operator
 * - `isbn` has a trigram GIN index for partial `LIKE '%…%'` matches
 * - `tags` has a GIN array index for `@>`
 */
import { Prisma } from "@prisma/client";
import { normalizeIsbn } from "../../lib/isbn.js";
import { prisma } from "../../lib/prisma.js";

/** Search match: book id and its relevance score (higher is better). */
export interface SearchMatch {
  id: string;
  score: number;
}

/** Field weights used in the relevance score. */
const WEIGHT = { title: 1, author: 0.8, publisher: 0.4 } as const;
/** Score bonus for a substring match (on top of the word similarity, which is then 1). */
const SUBSTRING_BONUS = 1;
/** Score of an ISBN or tag match (below a title substring match, which scores 2). */
const EXACT_MATCH_SCORE = 1.5;
/** Minimum number of digits for a partial ISBN match. */
const MIN_ISBN_DIGITS = 3;

/** Escapes `%`, `_` and the backslash so user input matches literally in a `LIKE` pattern. */
export function escapeLikePattern(value: string): string {
  return value.replace(/[\\%_]/g, "\\$&");
}

/** Splits a search phrase into lower-cased, unique terms. */
export function splitSearchTerms(phrase: string): string[] {
  return [...new Set(phrase.toLowerCase().split(/\s+/).filter((term) => term !== ""))];
}

/**
 * ISBN fragment a term can match.
 *
 * @returns The ISBN-13 for a valid ISBN-10/13, the digits of a partial ISBN
 *   (at least {@link MIN_ISBN_DIGITS}), or `null`.
 */
export function isbnSearchFragment(term: string): string | null {
  const full = normalizeIsbn(term);
  if (full !== null) return full;
  const digits = term.replace(/[-\s]/g, "");
  return /^\d+$/.test(digits) && digits.length >= MIN_ISBN_DIGITS ? digits : null;
}

/** SQL match condition (boolean) and score (float) for one lower-cased term. */
function termSql(term: string): { condition: Prisma.Sql; score: Prisma.Sql } {
  const pattern = Prisma.sql`immutable_unaccent(${`%${escapeLikePattern(term)}%`})`;
  const folded = Prisma.sql`immutable_unaccent(${term})`;
  const isbn = isbnSearchFragment(term);

  const title = Prisma.sql`immutable_unaccent("title")`;
  const author = Prisma.sql`immutable_unaccent("author")`;
  const publisher = Prisma.sql`immutable_unaccent("publisher")`;
  // `@>` rather than `= ANY`: only containment can use the GIN index on "tags".
  const tagMatch = Prisma.sql`"tags" @> ARRAY[${term}]::text[]`;
  const isbnMatch = isbn === null ? Prisma.sql`FALSE` : Prisma.sql`"isbn" LIKE ${`%${isbn}%`}`;

  const fieldScore = (column: Prisma.Sql, weight: number): Prisma.Sql =>
    Prisma.sql`${weight}::float8 * (word_similarity(${folded}, ${column})
      + CASE WHEN ${column} ILIKE ${pattern} THEN ${SUBSTRING_BONUS} ELSE 0 END)`;

  const condition = Prisma.sql`(
    ${title} ILIKE ${pattern} OR ${author} ILIKE ${pattern} OR ${publisher} ILIKE ${pattern}
    OR ${folded} <% ${title} OR ${folded} <% ${author} OR ${folded} <% ${publisher}
    OR ${tagMatch} OR ${isbnMatch}
  )`;

  const score = Prisma.sql`GREATEST(
    ${fieldScore(title, WEIGHT.title)},
    ${fieldScore(author, WEIGHT.author)},
    ${fieldScore(publisher, WEIGHT.publisher)},
    CASE WHEN ${tagMatch} THEN ${EXACT_MATCH_SCORE} ELSE 0 END,
    CASE WHEN ${isbnMatch} THEN ${EXACT_MATCH_SCORE} ELSE 0 END
  )`;

  return { condition, score };
}

/**
 * Finds all books matching a search phrase.
 *
 * @param phrase - Trimmed and non-empty (the query schema guarantees it).
 * @returns Book ids with scores, best match first.
 */
export async function searchBooks(phrase: string): Promise<SearchMatch[]> {
  const terms = splitSearchTerms(phrase).map(termSql);
  if (terms.length === 0) return [];

  const where = Prisma.join(
    terms.map((term) => term.condition),
    " AND ",
  );
  const score = Prisma.join(
    terms.map((term) => term.score),
    " + ",
  );

  return prisma.$queryRaw<SearchMatch[]>`
    SELECT "id", (${score})::float8 AS "score"
    FROM "Book"
    WHERE ${where}
    ORDER BY "score" DESC, "id" ASC
  `;
}
