// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import * as service from "./notifications.service";
import { asyncHandler } from "../../utils/httpError";

export const list = asyncHandler(async (req, res) => {
  res.json(await service.list(req.user.id));
});

export const markRead = asyncHandler(async (req, res) => {
  await service.markRead(req.user.id, String(req.params.notificationId));
  res.json({ ok: true });
});

export const markConversationRead = asyncHandler(async (req, res) => {
  await service.markConversationRead(
    req.user.id,
    Number(req.params.conversationId),
  );
  res.json({ ok: true });
});

export const markAllRead = asyncHandler(async (req, res) => {
  await service.markAllRead(req.user.id);
  res.json({ ok: true });
});
