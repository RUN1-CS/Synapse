// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import http from "http";
import { port } from "./config/env";
import migrate from "./db/migrate";
import app from "./app";
import initSockets from "./sockets";

(async () => {
  await migrate();
  const server = http.createServer(app);
  initSockets(server);
  server.listen(port, () => console.log(`API listening on :${port}`));
})().catch((e) => {
  console.error(e);
  process.exit(1);
});
