// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import type { NextFunction, Request, RequestHandler, Response } from "express";

class HttpError extends Error {
  status: number;

  constructor(status: number, message: string) {
    super(message);
    this.status = status;
  }
}

const asyncHandler = (
  fn: (req: Request, res: Response, next: NextFunction) => Promise<void>,
): RequestHandler => (req, res, next) =>
  Promise.resolve(fn(req, res, next)).catch(next);

export { HttpError, asyncHandler };
