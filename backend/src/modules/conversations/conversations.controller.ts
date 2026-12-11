// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import * as service from "./conversations.service";
import { asyncHandler } from "../../utils/httpError";

export const listUsers = asyncHandler(async (req, res) => {
  const search = String(req.query.search || "").slice(0, 64);
  res.json(await service.listUsers(req.user.id, search));
});

export const profile = asyncHandler(async (req, res) => {
  res.json(await service.profile(req.user.id, String(req.params.userId)));
});

export const list = asyncHandler(async (req, res) => {
  res.json(await service.listForUser(req.user.id));
});

export const create = asyncHandler(async (req, res) => {
  res.status(201).json(await service.getOrCreate(req.user.id, req.body.userId));
});

export const requestFriend = asyncHandler(async (req, res) => {
  res
    .status(201)
    .json(await service.requestFriend(req.user.id, req.body.userId));
});

export const respondFriend = asyncHandler(async (req, res) => {
  res.json(
    await service.respondFriend(
      req.user.id,
      String(req.params.userId),
      req.body.accept === true,
    ),
  );
});

export const mute = asyncHandler(async (req, res) => {
  await service.setMuted(
    req.user.id,
    String(req.params.userId),
    req.body.muted === true,
  );
  res.json({ ok: true });
});

export const block = asyncHandler(async (req, res) => {
  await service.setBlocked(
    req.user.id,
    String(req.params.userId),
    req.body.blocked === true,
  );
  res.json({ ok: true });
});
