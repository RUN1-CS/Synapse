// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import migrate from "./migrate";

void migrate().catch((error: unknown) => {
  console.error(error);
  process.exitCode = 1;
});
