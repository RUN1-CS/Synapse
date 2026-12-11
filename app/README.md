# Synapse (Qt Quick client)

Native Linux client for the Synapse backend, written in C++17 and QML (Qt Quick Controls 2,
Material style). It replaces the Flutter client: same REST API, same Socket.IO events, no
backend changes.

## Build and run

Needs Qt >= 6.4 (Core, Gui, Network, WebSockets, Qml, Quick, QuickControls2, LinguistTools),
QtKeychain (Qt6), CMake >= 3.21.

```sh
# Debian / Ubuntu 24.04
sudo apt install cmake g++ qt6-base-dev qt6-declarative-dev qt6-websockets-dev qt6-tools-dev \
     qt6-l10n-tools qtkeychain-qt6-dev
# runtime QML modules
sudo apt install qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
     qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtquick-dialogs \
     qml6-module-qtqml-workerscript libqt6keychain1 qt6-wayland

cmake --preset release && cmake --build --preset release
./build/release/synapse --api-url http://localhost:3000
```

The server address can also be set with `$SYNAPSE_API_URL` or on the login screen; the last one used
is remembered. Nix: `nix-build nix/default.nix` (see `nix/package.nix`, not built in CI yet).
`cmake --install build/release --prefix /usr` installs the binary, desktop entry and icon.

Without QtKeychain (`-DSYNAPSE_USE_KEYCHAIN=OFF`) or without a running secret service, the session is
kept in memory only and the app says so; it never falls back to a plaintext file.

## Tests

```sh
ctest --preset debug                      # chat_logic runs anywhere (fake API + fake socket)
SYNAPSE_TEST_BACKEND=http://localhost:3000 ctest --preset debug   # + live-backend tests
```

`backend_contract` and `app_smoke` talk to a real Synapse backend (REST, Socket.IO, token refresh,
rate limits) and drive the real QML UI headlessly (`QT_QPA_PLATFORM=offscreen`). Start the backend
with relaxed limits or the tests will trip them:

```
AUTH_RATE_LIMIT_MAX_REQUESTS=100000 HTTP_RATE_LIMIT_MAX_REQUESTS=100000 MESSAGE_RATE_LIMIT_MAX_MESSAGES=100000
```

`SYNAPSE_SHOTS=/some/dir` makes `app_smoke` save screenshots. Use a GL render (e.g. `xvfb-run` with
`QT_QPA_PLATFORM=xcb`, `LIBGL_ALWAYS_SOFTWARE=1`) for faithful ones: Qt's software backend does not
draw Material's shader-based button/toolbar backgrounds.

## Layout

```
src/core    HttpClient (token refresh), SocketIoClient (Engine.IO v4 on QWebSocket), credential store
src/data    DTOs, typed API (AuthApi, IChatApi), RealtimeService (reconnect, rooms, event budget)
src/state   AuthController, ChatStore, ChatSession, list/message models, ThemeStore  -> exposed to QML
src/app     App (object graph), AvatarProvider (round avatars, disk cache)
qml/        pages and dialogs; no logic beyond presentation
```

Async code uses `Task<T>` (`src/core/Async.h`): a `QFuture` with `then(context, ok).onFailed(context, fail)`.
It replaces `QFuture::then(context, ...)`, which in Qt 6.4 asserts when the context dies before the
future finishes (e.g. a chat closed with a request in flight). Handlers never run inside the call that
registered them, never run after their owner is gone, and exactly one of them runs.
`ApiError` carries the failure (network / timeout / 401 / 429 / 4xx / 5xx / canceled).

## Behaviour that differs from the Flutter client (deliberately)

| Area | Flutter | Here | Why |
|---|---|---|---|
| Identical POST/PATCH/DELETE within 10 s | broke: 409 "Duplicate request" on the post-refresh retry, on re-opening a chat, on retrying a login | each mutation carries a throw-away `rid` query parameter (`HttpClient::kBypassDuplicateGuard`) | the backend guard runs before auth and keys on method+URL+body |
| `/auth/refresh` returns 429/5xx/offline | logged the user out | session kept, request fails, retried later; only 400/401/403 end it | the auth limiter is 10 req / 15 min per IP, shared by login, register and refresh |
| Socket reconnect | reused the first access token, so reconnects after 15 min failed for good | fresh (or refreshed) token on every connect; "unauthorized" triggers a refresh | tokens live 15 min |
| Opening a chat | join and history fetch in parallel | join (acked), then history | a message created in between was lost |
| Open chat | one `message:delivered` per history message (~32 events) | one coalesced `message:read` | server allows 40 events / 10 s per socket; sends were being rejected |
| Event rate | none | client budget 24/36 of 40 per 10 s, sends have priority | same |
| Catch-up after reconnect | one `after` call, cursor could be a placeholder id | pages of 50 until empty, cursor = newest *server* id | server caps pages at 50 |
| Read receipts | only the exact message id | cumulative (`<= id`), never downgraded, only while the window is active | `message:read` carries the newest read id |
| Unread markers | in memory | derived from server notifications, so they survive restarts | |
| Failed sends | stayed "pending" forever | retry with backoff, then "Not sent" with Retry / Delete; 4000-char limit enforced | |
| Notifications | loaded once | polled every 60 s while active + on window focus | the server never pushes friend requests |
| Tokens at rest | plaintext prefs | system keyring (QtKeychain) | |
| Dark-mode switch | -- | follows the dark/light preset unless colours were customised | |

## Backend observations (not changed, worth fixing there)

* `duplicateRequest` should run after auth, ignore idempotent endpoints, or use an `Idempotency-Key`.
* A malformed refresh token (not `<uuid>.<secret>`) makes `/auth/refresh` answer 500 instead of 401.
* Refresh-token reuse detection throws after its `UPDATE ... revoked_at`, inside the transaction, so the
  family revocation is rolled back and never takes effect.
* No socket event for friend requests / accepts (clients must poll).
* `GET /conversations/users` without `search` lists every user.
* `message:created` is re-emitted for an idempotent resend of the same `clientMessageId`.

## Not done / decisions left open

* Linux only. Nothing is Linux-specific in `src/` apart from the install rules; macOS/Windows/Android
  would need packaging and a touch-friendly pass over the QML.
* No outbox persistence: an unsent message is lost if the app quits.
* No desktop notifications or tray icon (the Flutter client had none).
* Only `en` source strings are extracted (`translations/synapse_en.ts`, 139 strings). Add a language
  with `lupdate`/Qt Linguist and list it in `CMakeLists.txt`.
* Accessibility: names/roles on custom controls, keyboard shortcuts (Esc/Alt+Left back, F5 refresh,
  Ctrl+N new chat, Enter sends); not audited with Orca.
* No licence file and no AppStream metainfo yet; the app id `org.synapse.Synapse` is a placeholder.
