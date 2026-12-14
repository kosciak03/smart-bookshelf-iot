/**
 * @packageDocumentation
 * Shared Tailwind class sets of interactive elements, so buttons and fields
 * look and behave the same on every page. Heights are at least 44 px (touch
 * targets on phones).
 */

/** Filled graphite button: the main action of a view. */
export const BUTTON_PRIMARY =
  'inline-flex min-h-11 items-center justify-center gap-2 rounded-ui bg-accent px-4 text-[15px] font-medium text-on-accent transition-colors hover:bg-accent-hover disabled:opacity-60'

/** Outlined button: secondary actions. */
export const BUTTON_SECONDARY =
  'inline-flex min-h-11 items-center justify-center gap-2 rounded-ui border border-line bg-surface px-4 text-[15px] font-medium text-ink transition-colors hover:bg-raised disabled:opacity-60'

/** Single-line text input or select. */
export const FIELD =
  'h-11 w-full rounded-ui border border-line bg-canvas px-2.5 text-ink outline-none focus:border-accent focus:ring-2 focus:ring-accent/25 aria-[invalid=true]:border-danger'
