// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import fs from "fs";
import path from "path";
import crypto from "crypto";
import multer from "multer";
import sharp from "sharp";
import {
  avatarMaxBytes,
  jsonBodyLimitBytes,
  multipartMaxFields,
  multipartMaxParts,
} from "../../config/env";

const uploadDir = path.join(process.cwd(), "uploads");
fs.mkdirSync(uploadDir, { recursive: true });

const upload = multer({
  storage: multer.memoryStorage(),
  limits: {
    fileSize: avatarMaxBytes,
    fieldSize: jsonBodyLimitBytes,
    fields: multipartMaxFields,
    parts: multipartMaxParts,
  },
  fileFilter: (_req, file, callback) => {
    const extension = path.extname(file.originalname).toLowerCase();
    const imageExtension = [".jpg", ".jpeg", ".png", ".gif", ".webp"].includes(
      extension,
    );
    if (!file.mimetype.startsWith("image/") && !imageExtension) {
      callback(new Error("Profile picture must be an image"));
      return;
    }
    callback(null, true);
  },
});

export async function saveAsWebp(file: Express.Multer.File): Promise<string> {
  const filename = `${Date.now()}-${crypto.randomUUID()}.webp`;
  await sharp(file.buffer)
    .webp({ quality: 82 })
    .toFile(path.join(uploadDir, filename));
  return filename;
}

export default upload;
