import { validateToken } from "./auth.service";
import { HttpError } from "../../utils/httpError";

export default async function requireAuth(req, _res, next) {
  const header = req.headers.authorization || "";
  const token = header.startsWith("Bearer ") ? header.slice(7) : null;
  try {
    req.user = await validateToken(token);
    next();
  } catch {
    next(new HttpError(401, "Unauthorized"));
  }
}
