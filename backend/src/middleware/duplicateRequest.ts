// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import crypto from "crypto";
import { HttpError } from "../utils/httpError";
import type { NextFunction, Request, Response } from "express";

function duplicateRequest(windowMs: number) {
  const recent = new Map<string, number>();
  return (req: Request, _res: Response, next: NextFunction): void => {
    if (!["POST", "PATCH", "DELETE"].includes(req.method)) {
      next();
      return;
    }
    const body = JSON.stringify(req.body || {});
    const fingerprint = crypto
      .createHash("sha256")
      .update(`${req.ip}|${req.method}|${req.originalUrl}|${body}`)
      .digest("hex");
    const now = Date.now();
    const previous = recent.get(fingerprint);
    if (previous && now - previous < windowMs) {
      throw new HttpError(409, "Duplicate request");
    }
    recent.set(fingerprint, now);
    next();
  };
}

export default duplicateRequest;
