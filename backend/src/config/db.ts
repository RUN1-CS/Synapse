// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

import { Pool, QueryResult, QueryResultRow } from "pg";
import { databaseUrl } from "./env";

const pool = new Pool({ connectionString: databaseUrl });

export type DbParam = string | number | boolean | Date | Buffer | null;

const database = {
  query: <Row extends QueryResultRow = QueryResultRow>(
    text: string,
    params?: readonly DbParam[],
  ): Promise<QueryResult<Row>> =>
    params === undefined
      ? pool.query<Row>(text)
      : pool.query<Row>(text, [...params]),
  pool,
};

export default database;
export { pool };
