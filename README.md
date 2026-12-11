# Synapse

Synapse is a native desktop direct-messaging application. Its client is written
in C++17 with Qt 6 and QML; its backend is Node.js/Express with PostgreSQL
persistence and Socket.IO real-time events.

The desktop client communicates with the backend over HTTP and Socket.IO. The
backend remains independently deployable and can be run with Docker Compose;
the desktop application runs natively on the user's machine.

## Features

- Registration, login, short-lived access tokens, and rotating refresh tokens.
- Per-device sessions, session revocation, logout-all-devices, and password changes.
- Password-confirmed permanent account deletion.
- User profiles with usernames, display names, bios, and WebP avatars.
- Searchable users, friend requests, friendships, muting, and blocking.
- Direct conversations with persisted message history and real-time updates.
- Message delivery/read states, idempotent sends, pagination, and reconnect recovery.
- Persisted notifications, unread indicators, and notification center support.
- Light/dark presets and customizable theme colors.
- System keyring storage for session credentials when QtKeychain is available.

Group conversations, attachments beyond profile pictures, push notifications,
message editing/deletion, and voice/video features are not implemented yet.
See [TO-DO-LIST.md](./TO-DO-LIST.md) for the roadmap.

## Architecture

```text
Native desktop client (C++17, Qt 6, QML)
        │ HTTP / Socket.IO
        ▼
Node.js + Express + Socket.IO
        │
        ▼
PostgreSQL
```

The backend runs migrations from `backend/src/db/migrations/` automatically on
startup. PostgreSQL is the authoritative source for users, relationships,
conversations, messages, notifications, sessions, delivery acknowledgements,
and read cursors.

## Run the backend with Docker Compose

### Prerequisites

- Docker
- Docker Compose

Create a local environment file and replace the development JWT secret:

```bash
cp .env.example .env
```

Start the database and backend:

```bash
docker compose up --build
```

The backend health endpoint is available at <http://localhost:3000/health>.
The Qt client connects to `http://localhost:3000` by default. Stop the services
with `docker compose down`; add `-v` to also remove the PostgreSQL data volume.

## Configuration

The backend reads settings through `backend/src/config/env.ts`. The complete
environment template is in [.env.example](./.env.example).

| Variable | Purpose | Default |
| --- | --- | --- |
| `POSTGRES_USER` / `POSTGRES_PASSWORD` / `POSTGRES_DB` | PostgreSQL account and database | `chat` / `chat_password` / `chat` |
| `DATABASE_URL` | Backend PostgreSQL connection string | Compose-derived |
| `PORT` | Backend HTTP port | `3000` |
| `JWT_SECRET` | JWT signing secret | Development fallback only |
| `JWT_MAX_LIFETIME_DAYS` / `JWT_ACCESS_LIFETIME_MINUTES` | Session and access token lifetimes | `7` / `15` |
| `JSON_BODY_LIMIT_BYTES` / `AVATAR_MAX_BYTES` | JSON request and avatar upload limits | `1048576` / `5242880` |
| `MULTIPART_MAX_FIELDS` / `MULTIPART_MAX_PARTS` | Multipart request limits | `8` / `10` |
| `HTTP_RATE_LIMIT_WINDOW_SECONDS` / `HTTP_RATE_LIMIT_MAX_REQUESTS` | General HTTP throttling | `60` / `120` |
| `AUTH_RATE_LIMIT_WINDOW_SECONDS` / `AUTH_RATE_LIMIT_MAX_REQUESTS` | Authentication throttling | `900` / `10` |
| `MESSAGE_RATE_LIMIT_WINDOW_SECONDS` / `MESSAGE_RATE_LIMIT_MAX_MESSAGES` | Message sending limits | `60` / `30` |
| `MESSAGE_MAX_LENGTH` / `MESSAGE_HISTORY_PAGE_SIZE` | Message length and history page size | `4000` / `50` |
| `WEBSOCKET_RATE_LIMIT_WINDOW_SECONDS` / `WEBSOCKET_RATE_LIMIT_MAX_EVENTS` | WebSocket event throttling | `10` / `40` |
| `WEBSOCKET_CONNECTION_WINDOW_SECONDS` / `WEBSOCKET_CONNECTION_MAX_ATTEMPTS` | WebSocket connection throttling | `60` / `20` |
| `DUPLICATE_REQUEST_WINDOW_SECONDS` | Duplicate request suppression window | `10` |

Compose passes the database and JWT settings to the backend. Set any additional
limit overrides in the backend service's `environment` section when deploying
with Compose.

## Build and run the Qt client

See [app/README.md](./app/README.md) for platform dependencies and detailed
build instructions. On Debian/Ubuntu, install the Qt 6 development packages
listed there, then run:

```bash
cd app
cmake --preset release
cmake --build --preset release
./build/release/synapse --api-url http://localhost:3000
```

The backend address can also be set with `SYNAPSE_API_URL` or changed on the
login screen. To run against a backend on another device, use its reachable
address instead of `localhost`.

The app is currently packaged for Linux. It can also be built without
QtKeychain using `-DSYNAPSE_USE_KEYCHAIN=OFF`; without a working system secret
service, credentials stay in memory and are not written to a plaintext file.

## Backend development

```bash
cd backend
npm ci
npm run dev
```

The backend expects PostgreSQL and a `DATABASE_URL`. It exposes `/health`, REST
APIs under `/api`, static avatars under `/uploads`, and Socket.IO at
`/socket.io`. Use the Docker Compose database or provide a local PostgreSQL
instance.

## Testing

Run backend tests:

```bash
cd backend
npm test
```

Build and run the Qt client's tests:

```bash
cd app
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

The C++ chat-logic tests run with fake API/socket implementations. The backend
contract and QML smoke tests are skipped unless `SYNAPSE_TEST_BACKEND` points
to a running backend. See [app/README.md](./app/README.md) for test environment
details.

## Project structure

```text
Synapse/
├── app/
│   ├── src/                 # C++ client, API, realtime and state layers
│   ├── qml/                 # Qt Quick pages and dialogs
│   ├── tests/               # Client logic, contract and QML smoke tests
│   └── CMakeLists.txt
├── backend/
│   ├── src/
│   │   ├── config/          # Environment and PostgreSQL configuration
│   │   ├── db/migrations/   # Ordered schema migrations
│   │   ├── middleware/      # Validation, throttling, deduplication
│   │   ├── modules/         # Auth, conversations, messages, notifications
│   │   └── sockets/         # Socket.IO authentication and events
│   └── test/                # Backend tests
├── compose.yml              # PostgreSQL and backend services
├── .env.example             # Configuration template
└── TO-DO-LIST.md            # Product roadmap
```

## Contributing

1. Create a focused branch.
2. Keep changes scoped and preserve existing behavior.
3. Add or update automated tests and documentation.
4. Run backend tests and the relevant CMake build/tests.
5. Do not commit credentials, private keys, user data, or generated build output.

## License

This project is licensed under the MIT License. See [LICENSE](./LICENSE).
