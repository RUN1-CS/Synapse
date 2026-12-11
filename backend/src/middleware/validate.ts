// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { HttpError } from "../utils/httpError";
import type { NextFunction, Request, Response } from "express";

const text = (
  value: unknown,
  name: string,
  max: number,
  required = true,
): string => {
  if (typeof value !== "string") {
    if (!required && (value === undefined || value === null)) return "";
    throw new HttpError(400, `${name} must be text`);
  }
  const result = value.trim();
  if (required && !result) throw new HttpError(400, `${name} is required`);
  if (result.length > max) throw new HttpError(400, `${name} is too long`);
  return result;
};

function bodySize(maxBytes: number) {
  return (req: Request, _res: Response, next: NextFunction): void => {
    const length = Number(req.headers["content-length"] || 0);
    if (length > maxBytes)
      throw new HttpError(413, "Request payload is too large");
    next();
  };
}

export { text, bodySize };
