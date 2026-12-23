# Custom cellular `ITransport`

This example shows the `ITransport` contract for an external UART modem such
as a SIM7600, SIM7080G, or BG95. `CellularTransport` delegates modem-specific
AT/HTTP(S) handling to `CellularModemBackend`; no modem library is added here.
The checked-in backend is deliberately unconfigured and returns
`not_supported`, so the sample refuses to start FOTA until a verified modem
backend is implemented.

The transport is fail-closed:

- `open()` accepts HTTPS only and requires the backend to report TLS certificate
  verification configured. There is no plaintext fallback.
- The backend must parse and report an exact `Content-Length`. Unknown, missing,
  or out-of-range lengths are rejected.
- `read()` caps every requested read at the remaining response length and
  rejects premature completion, over-reads, and malformed backend results.

Implement `CellularModemBackend` using the modem's TLS-capable AT commands and
ensure its TLS profile verifies the server certificate before returning
`tls_verification_configured() == true`. The device clock must also be
synchronized before FOTA checks.

Alternatively, use `esp_modem` to establish PPPoS and then use the stock
`EspIdfTransport`; it uses the default lwIP socket route and does not require a
cellular-specific transport. Replace the example URL, identity, and signing
key values before attempting an update. The signature algorithm is pinned to
`ECDSA_P256`.

No modem or cellular service was available for hardware verification.
