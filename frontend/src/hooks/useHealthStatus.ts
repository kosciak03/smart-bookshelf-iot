/**
 * @packageDocumentation
 * React hook that polls the backend health endpoint. It is a TanStack Query,
 * so every component using it shares one request, and polling pauses while
 * the browser tab is hidden.
 */
import { useQuery } from '@tanstack/react-query'
import { fetchHealth, type HealthResponse } from '../api/health'

/** Overall connection state shown in the UI. */
export type ConnectionState = 'loading' | 'ok' | 'degraded' | 'offline'

/** Value returned by {@link useHealthStatus}. */
export interface HealthStatus {
  state: ConnectionState
  /** Last successful report, `null` until the first response arrives. */
  report: HealthResponse | null
}

/** Query key of the health check. */
export const HEALTH_KEY = ['health'] as const

/**
 * Polls `GET /api/health` every 10 seconds.
 *
 * @returns Current connection state and the latest health report.
 */
export function useHealthStatus(): HealthStatus {
  const query = useQuery({
    queryKey: HEALTH_KEY,
    queryFn: ({ signal }) => fetchHealth(signal),
    refetchInterval: 10_000,
    // An unreachable backend is a state to show, not an error to retry.
    retry: false,
  })
  if (query.isError) return { state: 'offline', report: null }
  return { state: query.data?.status ?? 'loading', report: query.data ?? null }
}
