// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import "express";

declare global {
  namespace Express {
    interface Request {
      user: {
        id: number;
        username: string;
        displayName: string;
        bio: string | null;
        avatarUrl: string | null;
        sid: string;
      };
    }
  }
}

export {};
