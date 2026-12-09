import * as service from "./messages.service";
import { asyncHandler } from "../../utils/httpError";

export const listByConversation = asyncHandler(async (req, res) => {
  res.json(
    await service.listByConversation(
      Number(req.params.conversationId),
      req.user.id,
      {
        limit: req.query.limit,
        before: req.query.before,
        after: req.query.after,
      },
    ),
  );
});
