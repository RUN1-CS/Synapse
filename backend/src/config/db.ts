import { Pool } from 'pg';
import { databaseUrl } from './env';

const pool = new Pool({ connectionString: databaseUrl });

const database = {
  query: (text: string, params?: any[]): Promise<any> =>
    params === undefined ? pool.query(text) : pool.query(text, params),
  pool,
};

export default database;
export { pool };
