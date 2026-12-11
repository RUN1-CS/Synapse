# Contributing to Synapse

Thank you for considering contributing to Synapse!

Synapse is a native Linux desktop client for the Synapse backend, built with C++17, Qt 6, and QML. Contributions are welcome, whether they involve fixing bugs, improving the interface, strengthening reliability, or introducing new functionality.

This document describes the contribution process and the expectations for changes submitted to the project.

## Before Contributing

Before starting substantial work:

1. Check existing issues and pull requests for related work.
2. Open an issue if you intend to introduce a significant feature or architectural change.
3. Discuss changes that could affect the backend API, Socket.IO protocol, or existing application behaviour before implementing them.

Small bug fixes, documentation improvements, and straightforward refactoring generally do not require prior discussion.

## Development Environment

Synapse uses the following technologies:

- **C++17** — application logic and core services.
- **Qt 6** — application framework.
- **QML / Qt Quick** — user interface.
- **CMake** — configuration and build system.
- **QtKeychain** — system credential storage.

Refer to the project README for the required dependencies and platform-specific setup instructions.

### Building

The recommended development workflow uses the provided CMake presets.

Release build:

```bash
cmake --preset release
cmake --build --preset release
```

Debug build:

```bash
cmake --preset debug
cmake --build --preset debug
```

## Code Contributions

### C++

When contributing C++ code:

- Follow the existing C++17 conventions.
- Prefer clear, maintainable implementations over unnecessary complexity.
- Use appropriate Qt abstractions and APIs.
- Keep application logic separate from presentation.
- Handle asynchronous operations and object lifetimes carefully.
- Avoid blocking the UI thread.
- Handle network failures, cancellation, and unexpected responses.
- Avoid introducing unnecessary dependencies.

### QML

When contributing QML:

- Keep QML focused on presentation and interaction.
- Place application logic and state management in the appropriate C++ components.
- Reuse existing components and styles where practical.
- Preserve accessibility properties such as accessible names and roles.
- Ensure layouts remain usable at different window sizes.
- Avoid duplicating business logic in QML.

### Backend Compatibility

Synapse is designed to work with the existing backend without requiring backend modifications.

Contributions should preserve compatibility with the established:

- REST endpoints.
- Request and response formats.
- Authentication and token-refresh behaviour.
- Socket.IO events and payloads.
- Reconnection and synchronization mechanisms.

Changes that require backend modifications should be clearly identified and discussed before implementation.

### Security

Security-sensitive changes require particular care.

- Never commit credentials, access tokens, private keys, or other secrets.
- Do not introduce plaintext credential storage.
- Preserve the existing system-keyring integration.
- Validate external input and handle server responses defensively.
- Avoid weakening authentication, authorization, or transport security.
- Report security vulnerabilities privately rather than opening public issues.

See [SECURITY.md](SECURITY.md) for the reporting procedure.

## Testing

Changes should be tested before submission.

Run the available test suite:

```bash
ctest --preset debug
```

The `chat_logic` tests can run without a live backend.

For changes involving actual backend communication, run the integration tests against a local Synapse backend:

```bash
SYNAPSE_TEST_BACKEND=http://localhost:3000 ctest --preset debug
```

The `backend_contract` and `app_smoke` tests exercise real backend interactions and the application UI.

If a change affects authentication, messaging, reconnection, synchronization, or other critical functionality, include relevant testing details in the pull request.

Do not claim that tests pass unless they have actually been executed.

## Pull Requests

Pull requests should:

- Have a clear and descriptive title.
- Explain the problem being addressed.
- Describe the implementation and relevant design decisions.
- Identify any behavioural changes.
- Include testing performed and its results.
- Mention compatibility considerations.
- Identify security implications where applicable.
- Reference related issues when relevant.

Keep pull requests focused. Large changes should be divided into smaller, logically independent contributions where practical.

Before submitting:

- Ensure the project builds.
- Run relevant tests.
- Review your changes for accidental modifications.
- Remove generated build artifacts and temporary files.
- Check that no secrets or personal data are included.

Maintainers may request changes, additional tests, or clarification before merging.

## Commit Guidelines

Use clear commit messages that describe the purpose of each change.

Prefer focused commits over combining unrelated changes into a single commit.

Avoid committing:

- Build directories and generated CMake files.
- IDE-specific configuration unrelated to the project.
- Local environment files.
- Credentials or private configuration.
- Temporary debugging artifacts.

Follow the repository's existing `.gitignore` rules.

## Documentation

Documentation improvements are welcome.

When changing application behaviour, update the relevant documentation where necessary.

This includes:

- Build and installation instructions.
- Configuration options.
- API and protocol behaviour.
- Known limitations.
- Testing procedures.

Documentation should accurately reflect the implementation.

## Review and Merging

All contributions are subject to maintainer review.

Maintainers may reject or request changes to contributions that:

- Introduce regressions.
- Break backend compatibility without an agreed migration.
- Compromise application security.
- Add unnecessary complexity.
- Conflict with the project's architectural direction.
- Do not meet the project's quality or testing expectations.

Submitting a pull request does not guarantee acceptance or merging.

## Community Standards

All contributors are expected to follow the project's [Code of Conduct](CODE_OF_CONDUCT.md).

Thank you for helping improve Synapse.
