# Changelog

Behaviour changes of the public API that callers should know about. Newest first.

## Unreleased

### net

- New `TcpListener::listen(address, port, ListenOptions, ListenError*)` (the
  two-argument `listen` is unchanged). It reports why listening failed
  (`ListenError::AddressInUse`, `PermissionDenied`, `AddressUnavailable`,
  `Other`), supports dual-stack IPv6 (`::` also accepts IPv4, on by default)
  and, with `resolve_name`, a host name. Sockets use `SO_REUSEADDR` on Linux
  and macOS and `SO_EXCLUSIVEADDRUSE` on Windows. `listenErrorFromSystem`
  maps a system error code to `ListenError`; `bind` failing with `EINVAL` /
  `WSAEINVAL` (e.g. link-local IPv6 without scope) is `AddressUnavailable`.
  When the `IPV6_V6ONLY` option cannot be set, `listen` fails (`Io`, `Other`)
  instead of listening on a different family set. See docs/api/net.md.

### crypto

- `TlsTrust::system()` on Android now loads the system CA directory:
  `/apex/com.android.conscrypt/cacerts` (Android 14+) and, when no
  certificate can be read from it, `/system/etc/security/cacerts`. The two
  directories are not merged (same rule as Android's own TLS library,
  Conscrypt). `SSL_CERT_FILE` and `SSL_CERT_DIR` still take precedence.
  CAs the user disabled in Android settings are skipped (same rule as
  Conscrypt; takes effect after an app restart). CAs the user added are not
  trusted. See docs/api/crypto.md. Before this change `TlsClient::create`
  with system trust returned `NotFound` on Android.

### ap/device

- `Device::setContactPeers` now closes open contact sessions whose device is no
  longer in the new registry (or belongs to another account fingerprint), and
  rejects pending incoming requests from devices that are neither in the own
  device list nor in the registry. The library does not change the registry on
  its own (also not on `ContactRemoved`): pass the updated registry right after
  a contact is removed or blocked. The call may wait for sessions to close; do
  not call it from a session thread.
- `Device::connectTo` and `Device::acceptIncoming` re-check the peer when the
  new session is registered. If the account is no longer registered or the peer
  is no longer in the own device list or allowed contacts, the session is closed
  and `VerificationFailed` is returned (`ConnectFailure::Other` for `connectTo`).
- `Device::revoke` does not store the device list when the control connection
  ended in the meantime; the list is stored by the service thread.
