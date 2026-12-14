/**
 * @packageDocumentation
 * Route table of the web application.
 *
 * The library (start page) is part of the main bundle; every other page is a
 * separate chunk loaded on first visit, so the first page load downloads less
 * JavaScript (statistics charts, the book form, the book page).
 */
import type { RouteObject } from 'react-router'
import { Layout } from './components/Layout'
import { LibraryPage } from './pages/LibraryPage'

/** Shown while the chunk of the first page is loading (an empty frame, no flash of text). */
function PageLoading() {
  return null
}

/** Application routes (shared by the browser router and the tests). */
export const routes: RouteObject[] = [
  {
    element: <Layout />,
    HydrateFallback: PageLoading,
    children: [
      { index: true, element: <LibraryPage /> },
      { path: 'books/new', lazy: async () => ({ Component: (await import('./pages/AddBookPage')).AddBookPage }) },
      { path: 'books/:id', lazy: async () => ({ Component: (await import('./pages/BookDetailsPage')).BookDetailsPage }) },
      { path: 'books/:id/edit', lazy: async () => ({ Component: (await import('./pages/EditBookPage')).EditBookPage }) },
      { path: 'stats', lazy: async () => ({ Component: (await import('./pages/StatsPage')).StatsPage }) },
      { path: '*', lazy: async () => ({ Component: (await import('./pages/NotFoundPage')).NotFoundPage }) },
    ],
  },
]
