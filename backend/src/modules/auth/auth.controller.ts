// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import * as service from "./auth.service";
import { saveAsWebp } from "./avatar.upload";
import fs from "fs/promises";
import path from "path";
import { asyncHandler } from "../../utils/httpError";

export const register = asyncHandler(async (req, res) => {
  const { username, password, displayName } = req.body;
  res
    .status(201)
    .json(
      await service.register(
        username,
        password,
        displayName || username,
        req.get("user-agent"),
      ),
    );
});

export const updateDisplayName = asyncHandler(async (req, res) => {
  const user = await service.updateDisplayName(
    req.user.id,
    req.body.displayName,
  );
  res.json({ user });
});

export const updateBio = asyncHandler(async (req, res) => {
  const user = await service.updateBio(req.user.id, req.body.bio);
  res.json({ user });
});

export const changePassword = asyncHandler(async (req, res) => {
  const user = await service.changePassword(
    req.user.id,
    req.body.currentPassword,
    req.body.newPassword,
    req.get("user-agent"),
  );
  res.json(user);
});

export const logout = asyncHandler(async (req, res) => {
  await service.revokeSession(req.user.id, req.user.sid);
  res.status(204).end();
});

export const logoutAll = asyncHandler(async (req, res) => {
  await service.revokeAllSessions(req.user.id);
  res.status(204).end();
});

export const deleteAccount = asyncHandler(async (req, res) => {
  const { oldAvatarUrl } = await service.deleteAccount(
    req.user.id,
    req.body.password,
  );
  if (oldAvatarUrl) {
    await fs.rm(path.join(process.cwd(), oldAvatarUrl.replace(/^\/+/, "")), {
      force: true,
    });
  }
  res.status(204).end();
});

export const refresh = asyncHandler(async (req, res) => {
  res.json(await service.refresh(req.body.refreshToken, req.get("user-agent")));
});

export const sessions = asyncHandler(async (req, res) => {
  res.json(await service.listSessions(req.user.id, req.user.sid));
});

export const revokeSession = asyncHandler(async (req, res) => {
  await service.revokeSession(req.user.id, String(req.params.sessionId));
  res.status(204).end();
});

export const updateAvatar = asyncHandler(async (req, res) => {
  if (!req.file) {
    res.status(400).json({ error: "Profile picture is required" });
    return;
  }
  const filename = await saveAsWebp(req.file);
  const { user, oldAvatarUrl } = await service.updateAvatar(
    req.user.id,
    filename,
  );
  if (oldAvatarUrl) {
    await fs.rm(path.join(process.cwd(), oldAvatarUrl.replace(/^\/+/, "")), {
      force: true,
    });
  }
  res.json({ user });
});

export const login = asyncHandler(async (req, res) => {
  const { username, password } = req.body;
  res.json(await service.login(username, password, req.get("user-agent")));
});
