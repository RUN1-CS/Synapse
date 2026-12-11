// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import * as service from "./messages.service";
import { asyncHandler } from "../../utils/httpError";

export const listByConversation = asyncHandler(async (req, res) => {
  res.json(
    await service.listByConversation(
      Number(req.params.conversationId),
      req.user.id,
      {
        limit: typeof req.query.limit === "string" ? req.query.limit : undefined,
        before: typeof req.query.before === "string" ? req.query.before : undefined,
        after: typeof req.query.after === "string" ? req.query.after : undefined,
      },
    ),
  );
});
