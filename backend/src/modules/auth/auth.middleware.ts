// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { validateToken } from "./auth.service";
import { HttpError } from "../../utils/httpError";
import type { NextFunction, Request, Response } from "express";

export default async function requireAuth(
  req: Request,
  _res: Response,
  next: NextFunction,
): Promise<void> {
  const header = req.headers.authorization || "";
  const token = header.startsWith("Bearer ") ? header.slice(7) : null;
  try {
    req.user = await validateToken(token);
    next();
  } catch {
    next(new HttpError(401, "Unauthorized"));
  }
}
