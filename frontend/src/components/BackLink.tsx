/**
 * @packageDocumentation
 * "Back" link at the top of a sub-page.
 */
import { ArrowLeft } from 'lucide-react'
import { Link } from 'react-router'

/** Muted link with a left arrow (44 px tall touch target). */
export function BackLink({ to, label }: { to: string; label: string }) {
  return (
    <Link to={to} className="inline-flex min-h-11 items-center gap-1 text-[15px] text-muted hover:text-ink">
      <ArrowLeft className="h-4 w-4" aria-hidden="true" />
      {label}
    </Link>
  )
}
