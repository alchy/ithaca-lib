# Changelog

Behaviour changes of the public API that callers should know about. Newest first.

## Unreleased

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
