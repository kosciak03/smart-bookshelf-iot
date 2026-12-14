/**
 * @packageDocumentation
 * Shared Prisma Client. One instance per process, so we never open more than
 * one connection pool.
 */
import { PrismaClient } from "@prisma/client";
import { env } from "../config/env.js";

/** Application-wide Prisma Client. */
export const prisma = new PrismaClient({
  log: env.NODE_ENV === "development" ? ["warn", "error"] : ["error"],
});
