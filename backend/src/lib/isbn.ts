/**
 * @packageDocumentation
 * ISBN helpers. Books are stored with a normalized ISBN-13 (digits only).
 */

/**
 * Validates an ISBN-13: 13 digits, modulo-10 checksum with weights 1 and 3.
 *
 * @param isbn - Digits only (normalize first).
 */
export function isValidIsbn13(isbn: string): boolean {
  if (!/^\d{13}$/.test(isbn)) return false;
  return isbn13CheckDigit(isbn.slice(0, 12)) === isbn[12];
}

/**
 * Validates an ISBN-10: 9 digits plus a digit or `X`, modulo-11 checksum with
 * weights 10..1.
 *
 * @param isbn - Digits and an optional upper-case trailing `X` only.
 */
export function isValidIsbn10(isbn: string): boolean {
  if (!/^\d{9}[\dX]$/.test(isbn)) return false;
  const sum = [...isbn].reduce((acc, char, index) => acc + (char === "X" ? 10 : Number(char)) * (10 - index), 0);
  return sum % 11 === 0;
}

/**
 * Normalizes typed or scanned input to an ISBN-13. Hyphens and spaces are
 * ignored; a valid ISBN-10 is converted with the `978` prefix.
 *
 * @returns The ISBN-13, or `null` when the input is not a valid ISBN.
 */
export function normalizeIsbn(input: string): string | null {
  const compact = input.replace(/[\s-]/g, "").toUpperCase();
  if (isValidIsbn13(compact)) return compact;
  if (isValidIsbn10(compact)) {
    const body = `978${compact.slice(0, 9)}`;
    return body + isbn13CheckDigit(body);
  }
  return null;
}

/** ISBN-13 check digit (as a one-character string) for the first 12 digits. */
function isbn13CheckDigit(first12: string): string {
  const sum = [...first12].reduce((acc, digit, index) => acc + Number(digit) * (index % 2 === 0 ? 1 : 3), 0);
  return String((10 - (sum % 10)) % 10);
}
