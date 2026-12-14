/**
 * @packageDocumentation
 * Environment configuration. Reads `backend/.env` if present and validates
 * everything with `zod` at startup, so a bad config fails immediately rather
 * than on first use.
 */
import dotenv from "dotenv";
import { z } from "zod";

dotenv.config({ quiet: true });

/** Whether `Intl` knows the IANA time zone (e.g. `Europe/Warsaw`). */
function isValidTimeZone(zone: string): boolean {
  try {
    new Intl.DateTimeFormat("en", { timeZone: zone });
    return true;
  } catch {
    return false;
  }
}

/** Every environment variable the backend reads. */
const envSchema = z.object({
  NODE_ENV: z.enum(["development", "production", "test"]).default("development"),
  /** TCP port the HTTP server listens on. */
  PORT: z.coerce.number().int().min(1).max(65535).default(3000),
  /** PostgreSQL connection string consumed by Prisma. */
  DATABASE_URL: z.url({ protocol: /^postgres(ql)?$/ }),
  /** Comma-separated list of origins allowed by CORS. */
  CORS_ORIGIN: z.string().default("http://localhost:5173"),
  /**
   * Optional Google Books API key. Without it requests share a global anonymous
   * quota that is often exhausted (HTTP 429), so Open Library is used instead.
   */
  GOOGLE_BOOKS_API_KEY: z
    .string()
    .trim()
    .optional()
    .transform((value) => (value ? value : undefined)),
  /** Timeout of a single request to an external metadata source (ms). */
  ISBN_LOOKUP_TIMEOUT_MS: z.coerce.number().int().positive().default(5000),
  /** How long found ISBN metadata stays cached in memory (seconds). */
  ISBN_CACHE_TTL_SECONDS: z.coerce.number().int().positive().default(86_400),
  /** How long a "not found" result stays cached in memory (seconds). */
  ISBN_NEGATIVE_CACHE_TTL_SECONDS: z.coerce.number().int().positive().default(600),
  /** Maximum number of cached ISBN lookups. */
  ISBN_CACHE_MAX_ENTRIES: z.coerce.number().int().positive().default(500),
  /**
   * IANA time zone of the library owner; reading statistics group finished
   * books by calendar month and year in this zone.
   */
  APP_TIMEZONE: z
    .string()
    .default("Europe/Warsaw")
    .refine(isValidTimeZone, { message: "Unknown IANA time zone (e.g. Europe/Warsaw)" }),
  /**
   * MQTT broker shared with the ESP32 shelf, e.g. `mqtt://mosquitto:1883`.
   * When empty, the shelf integration is disabled (the REST API still works).
   */
  MQTT_URL: z
    .string()
    .trim()
    .optional()
    .transform((value) => (value ? value : undefined))
    .pipe(z.url({ protocol: /^(mqtts?|wss?)$/ }).optional()),
  /** First segment of every shelf topic (`<prefix>/shelf/<number>/...`). */
  MQTT_TOPIC_PREFIX: z.string().regex(/^[a-z0-9_-]+$/i).default("smartbookshelf"),
  /**
   * How long a "locate" or "put back here" slot highlight blinks before it
   * switches itself off (seconds); short to save power.
   */
  SHELF_HIGHLIGHT_SECONDS: z.coerce.number().int().positive().default(15),
  /** After an RFID scan, how long the scanned book is expected in its slot (seconds). */
  SHELF_EXPECT_SECONDS: z.coerce.number().int().positive().default(60),
  /** Number of WS2812B LEDs on the strip (walls + slots). */
  SHELF_LED_COUNT: z.coerce.number().int().min(1).max(300).default(11),
});

/** Validated application configuration. */
export type Env = z.infer<typeof envSchema>;

/** Parses `process.env`; prints the problems and exits with code 1 when it is invalid. */
function loadEnv(): Env {
  const result = envSchema.safeParse(process.env);
  if (!result.success) {
    console.error("[config] Invalid environment variables:\n" + z.prettifyError(result.error));
    process.exit(1);
  }
  return result.data;
}

/** Application configuration, loaded once on import. */
export const env: Env = loadEnv();
