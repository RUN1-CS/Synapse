// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { Router } from "express";
import * as controller from "./auth.controller";
import requireAuth from "./auth.middleware";
import upload from "./avatar.upload";
import {
  authRateLimitWindowSeconds,
  authRateLimitMaxRequests,
} from "../../config/env";
import rateLimit from "../../middleware/rateLimit";

const router = Router();

const authLimit = rateLimit({
  windowMs: authRateLimitWindowSeconds * 1000,
  max: authRateLimitMaxRequests,
});

router.post("/register", authLimit, controller.register);
router.post("/login", authLimit, controller.login);
router.post("/refresh", authLimit, controller.refresh);
router.post("/logout", requireAuth, controller.logout);
router.post("/logout-all", requireAuth, controller.logoutAll);
router.delete("/me", requireAuth, controller.deleteAccount);
router.get("/sessions", requireAuth, controller.sessions);
router.delete("/sessions/:sessionId", requireAuth, controller.revokeSession);
router.patch("/me", requireAuth, controller.updateDisplayName);
router.patch("/me/bio", requireAuth, controller.updateBio);
router.patch("/me/password", requireAuth, controller.changePassword);
router.patch(
  "/me/avatar",
  requireAuth,
  upload.single("avatar"),
  controller.updateAvatar,
);

export default router;
