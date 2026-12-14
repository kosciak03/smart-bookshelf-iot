/**
 * @packageDocumentation
 * Request validation with `zod`.
 */
import type { z } from "zod";
import { ValidationError, type ErrorDetail } from "./http-errors.js";

/** Part of the HTTP request being validated (used as the error path prefix). */
export type RequestLocation = "body" | "query" | "params";

/**
 * Converts zod issues into API error details. Paths get the request location
 * as a prefix (`body.pagesRead`); an empty path becomes `(root)`.
 */
export function zodIssuesToDetails(issues: readonly z.core.$ZodIssue[], location?: RequestLocation): ErrorDetail[] {
  return issues.map((issue) => ({
    path: [...(location ? [location] : []), ...issue.path.map(String)].join(".") || "(root)",
    message: issue.message,
  }));
}

/**
 * Parses `req.body`, `req.query` or `req.params` with a zod schema.
 *
 * @returns The parsed (and transformed) data.
 * @throws {@link ValidationError} (400) when the data is invalid.
 */
export function parseRequest<S extends z.ZodType>(schema: S, data: unknown, location: RequestLocation): z.output<S> {
  const result = schema.safeParse(data);
  if (!result.success) {
    throw new ValidationError(`Invalid request ${location}`, zodIssuesToDetails(result.error.issues, location));
  }
  return result.data;
}
