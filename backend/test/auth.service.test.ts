// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import test from "node:test";
import assert from "node:assert/strict";

import db from "../src/config/db";
import * as auth from "../src/modules/auth/auth.service";
import { HttpError } from "../src/utils/httpError";

const originalQuery = db.query;

test.afterEach(() => {
  db.query = originalQuery;
});

test("register rejects usernames containing unsupported characters", async () => {
  db.query = async () => {
    throw new Error("database should not be queried");
  };

  await assert.rejects(
    auth.register("bad-name", "password", "Display"),
    (error: unknown) =>
      error instanceof HttpError &&
      error.status === 400 &&
      error.message.includes("Username may contain only"),
  );
});

test("register rejects passwords shorter than six characters", async () => {
  db.query = async () => {
    throw new Error("database should not be queried");
  };

  await assert.rejects(
    auth.register("valid_user", "short", "Display"),
    (error: unknown) =>
      error instanceof HttpError &&
      error.status === 400 &&
      error.message === "Password must be at least 6 characters",
  );
});

test("login rejects malformed usernames without querying the database", async () => {
  db.query = async () => {
    throw new Error("database should not be queried");
  };

  await assert.rejects(
    auth.login("not valid", "password"),
    (error: unknown) =>
      error instanceof HttpError &&
      error.status === 401 && error.message === "Invalid username or password",
  );
});
