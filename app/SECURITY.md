# Security Policy

Security is an important part of Synapse.

The project aims to protect user credentials, session information, application data, and communication with the Synapse backend.

We appreciate responsible security research and encourage anyone who discovers a vulnerability to report it privately.

## Supported Versions

Security fixes are primarily applied to the latest maintained version of Synapse.

Older releases may not receive security updates.

| Version            | Security Support |
| ------------------ | ---------------- |
| Latest release     | Supported        |
| Older releases     | Not guaranteed   |
| Development branch | Best effort      |

## Reporting a Vulnerability

**Please do not report security vulnerabilities through public GitHub issues, discussions, or pull requests.**

Public disclosure before a vulnerability has been investigated and addressed may put users at risk.

Instead, report vulnerabilities through one of the following private channels:

1. GitHub's private vulnerability reporting feature, if enabled for this repository.
2. A private communication channel with the project maintainers.

A public contact address for security reports should be added here when one is established.

### What to Include

Please provide as much information as possible:

- A description of the vulnerability.
- The affected component or functionality.
- The affected version or commit, if known.
- The potential security impact.
- Reproduction steps or a proof of concept.
- Any suggested mitigation, if available.

Please avoid including real user credentials, private tokens, personal information, or other sensitive data in your report.

## Scope

Security reports may concern any component maintained as part of the Synapse client, including:

### Authentication and Sessions

- Authentication and authorization handling.
- Access-token and refresh-token management.
- Session lifecycle and invalidation.
- Credential storage and retrieval.
- Token leakage or unintended exposure.

### Network Communication

- REST API communication.
- Socket.IO and WebSocket communication.
- TLS and certificate validation.
- Request handling and response validation.
- Unexpected network behaviour that could compromise user data.

### Local Application Security

- QtKeychain integration.
- Local credential handling.
- Sensitive information exposed through logs or temporary files.
- Unsafe handling of local application data.
- Vulnerabilities in native C++ or QML components.

### Dependencies and Build Configuration

- Vulnerabilities in bundled or required dependencies.
- Insecure build or packaging configuration.
- Supply-chain risks affecting distributed application builds.

## Out of Scope

The following are generally not considered security vulnerabilities unless they demonstrate a concrete security impact:

- Issues exclusively affecting unsupported or unmaintained versions.
- Bugs without a security impact.
- General feature requests.
- Theoretical vulnerabilities without a plausible attack scenario.
- Issues caused exclusively by an improperly configured third-party backend or operating system.

Reports involving the Synapse backend should identify whether the vulnerability originates in the client, the backend, or their interaction.

## Disclosure Process

After receiving a report, maintainers will:

1. Acknowledge receipt when reasonably possible.
2. Review the report and attempt to reproduce the issue.
3. Assess its severity and potential impact.
4. Determine whether a fix or mitigation is necessary.
5. Coordinate remediation and disclosure with the reporter where appropriate.

Please allow maintainers reasonable time to investigate and address the issue before publicly disclosing it.

The project does not guarantee a fixed response or remediation timeframe.

## Responsible Disclosure

We ask security researchers to:

- Avoid accessing or modifying data belonging to other users.
- Avoid disrupting services or degrading availability.
- Avoid publicly disclosing an unpatched vulnerability.
- Avoid using vulnerabilities to access information beyond what is necessary to demonstrate the issue.
- Report findings privately and cooperate with maintainers during investigation.

Good-faith security research is appreciated.

## Security Design Principles

The Synapse client follows several security-related design principles:

- **No plaintext credential fallback:** When system-keyring storage is unavailable, session credentials remain in memory only.
- **Explicit session handling:** Authentication failures and refresh failures are handled according to their respective response semantics.
- **Defensive communication:** Network errors, timeouts, and unexpected responses are treated as application errors rather than silently ignored.
- **Minimal exposure:** Sensitive information should not be unnecessarily written to logs or persistent storage.
- **Dependency awareness:** Third-party dependencies and their security implications should be considered when introducing new functionality.

These principles describe the intended design and do not constitute a guarantee that the application is free of vulnerabilities.

---

For security-related questions that do not involve reporting a vulnerability, please use the project's normal discussion channels.
