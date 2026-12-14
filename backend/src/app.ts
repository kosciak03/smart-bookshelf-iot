/**
 * @packageDocumentation
 * Express application factory. Kept apart from `index.ts` so integration
 * tests can build the app without binding a port.
 */
import cors from "cors";
import express, { type Express } from "express";
import { env } from "./config/env.js";
import { errorHandler, notFoundHandler } from "./middleware/error-handler.js";
import { booksRouter } from "./modules/books/book.routes.js";
import { isbnRouter } from "./modules/isbn/isbn.routes.js";
import { bookShelfRouter, shelfRouter } from "./modules/shelf/shelf.routes.js";
import { statsRouter } from "./modules/stats/stats.routes.js";
import { apiIndexRouter } from "./routes/api-index.routes.js";
import { healthRouter } from "./routes/health.routes.js";

/** Builds the Express app with all routers and error handlers mounted. */
export function createApp(): Express {
  const app = express();

  app.disable("x-powered-by");
  app.use(cors({ origin: env.CORS_ORIGIN.split(",").map((origin) => origin.trim()) }));
  app.use(express.json({ limit: "1mb" }));

  app.use("/api", apiIndexRouter);
  app.use("/api", healthRouter);
  app.use("/api/books", booksRouter);
  app.use("/api/books", bookShelfRouter);
  app.use("/api/shelf", shelfRouter);
  app.use("/api/isbn", isbnRouter);
  app.use("/api/stats", statsRouter);

  app.use(notFoundHandler);
  // Express 5 forwards rejected promises from async handlers to this middleware.
  app.use(errorHandler);

  return app;
}
