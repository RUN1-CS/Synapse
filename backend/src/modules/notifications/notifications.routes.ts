// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { Router } from "express";
import requireAuth from "../auth/auth.middleware";
import * as controller from "./notifications.controller";

const router = Router();

router.use(requireAuth);
router.get("/", controller.list);
router.patch("/read-all", controller.markAllRead);
router.patch(
  "/conversation/:conversationId/read",
  controller.markConversationRead,
);
router.patch("/:notificationId/read", controller.markRead);

export default router;
