// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import express from "express";
import cors from "cors";
import path from "path";
import {
  jsonBodyLimitBytes,
  httpRateLimitWindowSeconds,
  httpRateLimitMaxRequests,
  duplicateRequestWindowSeconds,
} from "./config/env";
import rateLimit from "./middleware/rateLimit";
import { bodySize } from "./middleware/validate";
import duplicateRequest from "./middleware/duplicateRequest";
import authRoutes from "./modules/auth/auth.routes";
import conversationsRoutes from "./modules/conversations/conversations.routes";
import notificationsRoutes from "./modules/notifications/notifications.routes";
import type { NextFunction, Request, Response } from "express";

const app = express();
app.use(cors());
app.use(bodySize(jsonBodyLimitBytes));
app.use(express.json({ limit: jsonBodyLimitBytes }));
app.use(
  rateLimit({
    windowMs: httpRateLimitWindowSeconds * 1000,
    max: httpRateLimitMaxRequests,
  }),
);
app.use(duplicateRequest(duplicateRequestWindowSeconds * 1000));
app.use("/uploads", express.static(path.join(process.cwd(), "uploads")));

app.get("/health", (_req, res) => res.json({ ok: true }));
app.use("/api/auth", authRoutes);
app.use("/api/conversations", conversationsRoutes);
app.use("/api/notifications", notificationsRoutes);

// Error handler
app.use((err: unknown, _req: Request, res: Response, _next: NextFunction) => {
  const error = err as Error & {
    code?: string;
    status?: number;
    type?: string;
  };
  if (error.code === "LIMIT_FILE_SIZE" || error.type === "entity.too.large") {
    res.status(413).json({ error: "Uploaded file is too large" });
    return;
  }
  if (error.message === "Profile picture must be an image") {
    res.status(400).json({ error: error.message });
    return;
  }
  if (
    err instanceof SyntaxError &&
    error.status === 400 &&
    error.type === "entity.parse.failed"
  ) {
    res.status(400).json({ error: "Invalid JSON payload" });
    return;
  }
  if (!error.status) console.error(error);
  res.status(error.status || 500).json({
    error: error.status ? error.message : "Internal server error",
  });
});

export default app;
