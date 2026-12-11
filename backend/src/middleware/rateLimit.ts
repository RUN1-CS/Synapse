// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { HttpError } from "../utils/httpError";
import type { NextFunction, Request, Response } from "express";

interface RateLimitOptions {
  windowMs: number;
  max: number;
  key?: (req: Request) => string;
}

function rateLimit({
  windowMs,
  max,
  key = (req: Request): string => req.ip || "unknown",
}: RateLimitOptions) {
  const buckets = new Map<string, { startedAt: number; count: number }>();
  return (req: Request, _res: Response, next: NextFunction): void => {
    const now = Date.now();
    const id = key(req);
    const current = buckets.get(id);
    if (!current || now - current.startedAt >= windowMs) {
      if (buckets.size > 10000) {
        for (const [bucket, value] of buckets) {
          if (now - value.startedAt >= windowMs) buckets.delete(bucket);
        }
      }
      buckets.set(id, { startedAt: now, count: 1 });
      next();
      return;
    }
    current.count += 1;
    if (current.count > max) {
      const retryAfter = Math.ceil(
        (windowMs - (now - current.startedAt)) / 1000,
      );
      throw new HttpError(
        429,
        `Too many requests. Try again in ${retryAfter} seconds`,
      );
    }
    next();
  };
}

export default rateLimit;
