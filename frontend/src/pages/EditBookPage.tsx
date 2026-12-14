/**
 * @packageDocumentation
 * Edit view (`/books/:id/edit`) for the descriptive fields of a book.
 */
import { Link, useNavigate, useParams } from 'react-router'
import { BookForm } from '../components/BookForm'
import { BackLink } from '../components/BackLink'
import { ErrorMessage, Spinner } from '../components/Feedback'
import { useBook, useUpdateBook } from '../hooks/useBooks'
import { useI18n } from '../i18n/core'
import { bookToFormValues, formValuesToPatch, type BookFormValues } from '../lib/book-form'

/** Edit form; only changed fields are sent to the API. */
export function EditBookPage() {
  const { t } = useI18n()
  const { id = '' } = useParams()
  const navigate = useNavigate()
  const { data: book, error, isPending } = useBook(id)
  const update = useUpdateBook(id)

  if (isPending) return <Spinner label={t('edit.loading')} />
  if (error || !book) return <ErrorMessage error={error} />

  const handleSubmit = (values: BookFormValues) => {
    const patch = formValuesToPatch(values, book)
    if (Object.keys(patch).length === 0) {
      navigate(`/books/${id}`)
      return
    }
    update.mutate(patch, { onSuccess: () => navigate(`/books/${id}`) })
  }

  return (
    <div className="mx-auto max-w-3xl space-y-6">
      <BackLink to={`/books/${id}`} label={t('edit.back')} />
      <h1 className="em text-3xl">{t('edit.title', { title: book.title })}</h1>
      {update.error && update.error.details.length === 0 && <ErrorMessage error={update.error} />}
      <div className="rounded-ui border border-line bg-surface p-6 ">
        <BookForm
          initialValues={bookToFormValues(book)}
          onSubmit={handleSubmit}
          submitLabel={t('edit.save')}
          submitting={update.isPending}
          serverErrors={update.error?.fieldErrors()}
          actions={
            <Link to={`/books/${id}`} className="text-[15px] text-muted hover:underline">
              {t('common.cancel')}
            </Link>
          }
        />
      </div>
    </div>
  )
}
