// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import test from "node:test";
import assert from "node:assert/strict";

import db from "../src/config/db";
import type { DbParam } from "../src/config/db";
import * as conversations from "../src/modules/conversations/conversations.service";
import * as messages from "../src/modules/messages/messages.service";
import { HttpError } from "../src/utils/httpError";

type MutableConversations = {
  assertMember: typeof conversations.assertMember;
};

interface MockDb {
  query: (
    text: string,
    params?: readonly DbParam[],
  ) => Promise<{ rows: Array<Record<string, unknown>> }>;
}

interface RecordedQuery {
  sql: string;
  params: readonly DbParam[] | undefined;
}

const mockDb = db as unknown as MockDb;
const originalQuery = mockDb.query;
const mutableConversations = conversations as unknown as MutableConversations;
const originalAssertMember = mutableConversations.assertMember;

test.afterEach(() => {
  mockDb.query = originalQuery;
  mutableConversations.assertMember = originalAssertMember;
});

test("create returns the persisted message for an idempotent retry", async () => {
  const persisted = {
    id: 21,
    conversationId: 7,
    userId: 3,
    clientMessageId: "client-1",
    content: "hello",
    status: "sent",
  };
  let calls = 0;
  mutableConversations.assertMember = async () => {};
  mockDb.query = async (sql) => {
    calls += 1;
    if (sql.includes("WHERE m.user_id = $1 AND m.client_message_id = $3")) {
      return { rows: [persisted] };
    }
    throw new Error(`Unexpected query: ${sql}`);
  };

  const result = await messages.create({
    conversationId: 7,
    userId: 3,
    content: "hello",
    clientMessageId: "client-1",
  });

  assert.deepEqual(result, persisted);
  assert.equal(calls, 1);
});

test("create rejects an invalid client message ID before persistence", async () => {
  mutableConversations.assertMember = async () => {};
  mockDb.query = async () => {
    throw new Error("database should not be queried");
  };

  await assert.rejects(
    messages.create({
      conversationId: 7,
      userId: 3,
      content: "hello",
      clientMessageId: "x".repeat(129),
    }),
    (error: unknown) =>
      error instanceof HttpError &&
      error.status === 400 && error.message === "Invalid client message ID",
  );
});

test("listByConversation applies after cursor in ascending order", async () => {
  let query: RecordedQuery | undefined;
  mutableConversations.assertMember = async () => {};
  mockDb.query = async (sql, params) => {
    query = { sql, params };
    return { rows: [{ id: 22 }, { id: 23 }] };
  };

  const result = await messages.listByConversation(7, 3, {
    limit: 2,
    after: 21,
  });

  if (!query) throw new Error("database query was not recorded");
  assert.deepEqual(result, [{ id: 22 }, { id: 23 }]);
  assert.match(query.sql, /m\.id > \$3/);
  assert.match(query.sql, /ORDER BY m\.id ASC/);
  assert.deepEqual(query.params, [7, 3, 21, 2]);
});

test("markDelivered is idempotent at the database boundary", async () => {
  let query: RecordedQuery | undefined;
  mockDb.query = async (sql, params) => {
    query = { sql, params };
    return { rows: [{ messageId: 21 }] };
  };

  const result = await messages.markDelivered(21, 4);

  if (!query) throw new Error("database query was not recorded");
  assert.deepEqual(result, { messageId: 21 });
  assert.match(query.sql, /ON CONFLICT DO NOTHING/);
  assert.deepEqual(query.params, [21, 4]);
});

test("markRead requires conversation membership and returns the read cursor", async () => {
  let query: RecordedQuery | undefined;
  let memberCheck: [number, number] | undefined;
  mutableConversations.assertMember = async (conversationId: number, userId: number) => {
    memberCheck = [conversationId, userId];
  };
  mockDb.query = async (sql, params) => {
    query = { sql, params };
    return { rows: [{ messageId: 21 }] };
  };

  const result = await messages.markRead(7, 4, 21);

  if (!query) throw new Error("database query was not recorded");
  assert.deepEqual(memberCheck, [7, 4]);
  assert.deepEqual(result, { messageId: 21 });
  assert.match(query.sql, /conversation_reads/);
  assert.deepEqual(query.params, [7, 4, 21]);
});
