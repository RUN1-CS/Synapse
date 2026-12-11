// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { Router } from "express";
import requireAuth from "../auth/auth.middleware";
import * as controller from "./conversations.controller";
import * as messagesController from "../messages/messages.controller";

const router = Router();

router.use(requireAuth);
router.get("/", controller.list);
router.get("/users", controller.listUsers);
router.get("/users/:userId", controller.profile);
router.post("/friends/requests", controller.requestFriend);
router.patch("/friends/requests/:userId", controller.respondFriend);
router.patch("/friends/:userId/mute", controller.mute);
router.patch("/friends/:userId/block", controller.block);
router.post("/", controller.create);
router.get("/:conversationId/messages", messagesController.listByConversation);

export default router;
