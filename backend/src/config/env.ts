// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import dotenv from "dotenv";
dotenv.config();

const maxTokenLifetimeDays = Number.parseInt(
  process.env.JWT_MAX_LIFETIME_DAYS || "7",
  10,
);
const accessTokenLifetimeMinutes = Number.parseInt(
  process.env.JWT_ACCESS_LIFETIME_MINUTES || "15",
  10,
);
const jwtSecret = process.env.JWT_SECRET || "dev-secret";
const integer = (name: string, fallback: string, minimum = 1): number => {
  const value = Number.parseInt(process.env[name] || fallback, 10);
  if (!Number.isInteger(value) || value < minimum) {
    throw new Error(`${name} must be an integer >= ${minimum}`);
  }
  return value;
};

if (
  !Number.isInteger(maxTokenLifetimeDays) ||
  maxTokenLifetimeDays < 1 ||
  !Number.isInteger(accessTokenLifetimeMinutes) ||
  accessTokenLifetimeMinutes < 1
) {
  throw new Error("JWT lifetime settings must be positive integers");
}
if (
  process.env.NODE_ENV === "production" &&
  (jwtSecret === "dev-secret" || jwtSecret.length < 32)
) {
  throw new Error("JWT_SECRET must be at least 32 characters in production");
}

export const port = process.env.PORT || 3000;
export const jsonBodyLimitBytes = integer("JSON_BODY_LIMIT_BYTES", "1048576");
export const avatarMaxBytes = integer("AVATAR_MAX_BYTES", "5242880");
export const multipartMaxFields = integer("MULTIPART_MAX_FIELDS", "8");
export const multipartMaxParts = integer("MULTIPART_MAX_PARTS", "10");
export const httpRateLimitWindowSeconds = integer(
  "HTTP_RATE_LIMIT_WINDOW_SECONDS",
  "60",
);
export const httpRateLimitMaxRequests = integer(
  "HTTP_RATE_LIMIT_MAX_REQUESTS",
  "120",
);
export const authRateLimitWindowSeconds = integer(
  "AUTH_RATE_LIMIT_WINDOW_SECONDS",
  "900",
);
export const authRateLimitMaxRequests = integer(
  "AUTH_RATE_LIMIT_MAX_REQUESTS",
  "10",
);
export const messageRateLimitWindowSeconds = integer(
  "MESSAGE_RATE_LIMIT_WINDOW_SECONDS",
  "60",
);
export const messageRateLimitMaxMessages = integer(
  "MESSAGE_RATE_LIMIT_MAX_MESSAGES",
  "30",
);
export const messageMaxLength = integer("MESSAGE_MAX_LENGTH", "4000");
export const messageHistoryPageSize = integer(
  "MESSAGE_HISTORY_PAGE_SIZE",
  "50",
);
export const websocketRateLimitWindowSeconds = integer(
  "WEBSOCKET_RATE_LIMIT_WINDOW_SECONDS",
  "10",
);
export const websocketRateLimitMaxEvents = integer(
  "WEBSOCKET_RATE_LIMIT_MAX_EVENTS",
  "40",
);
export const websocketConnectionWindowSeconds = integer(
  "WEBSOCKET_CONNECTION_WINDOW_SECONDS",
  "60",
);
export const websocketConnectionMaxAttempts = integer(
  "WEBSOCKET_CONNECTION_MAX_ATTEMPTS",
  "20",
);
export const duplicateRequestWindowSeconds = integer(
  "DUPLICATE_REQUEST_WINDOW_SECONDS",
  "10",
);
export const databaseUrl =
  process.env.DATABASE_URL ||
  "postgres://chat:chat_password@localhost:5432/chat";

export { jwtSecret, maxTokenLifetimeDays, accessTokenLifetimeMinutes };
