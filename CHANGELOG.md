# Changelog

Behaviour changes of the public API that callers should know about. Newest first.

## Unreleased

### ap, crypto, process, python (`AP_API_VERSION` 11500)

- **Default control protocol v4 & mandatory pairing commitment (`AP_API_VERSION` 11500).**
  `Device::Options`, `ControlClient::Config`, `ControlServer::Config`, `Hello`, `HelloResult`, C API
  JSON options (`ap_client_create`, `ap_connection_open`, `ap_server_create`, `ap_device_open*`),
  and Python (`ithaca.ap.Device`, `ithaca.ap.core`, `ithaca.ap.server.RelayCore`) now default to
  control protocol **v4** (`{kControlProtocolVersionAccountBinding}` / `[4]`) and
  `require_pairing_commitment = true`. Older protocol versions can still be requested explicitly
  for backward-compatibility tests.
- **Removed dead `ap-ka/1` verifiers and 5-argument `wrapUserKey`.** Removed
  `secure::verifyKeyAgreementSignature`, `secure::wrapUserKey(user_private_key, user_id, ...)`
  without `realm`, C ABI `ap_verify_key_agreement_signature`, and Python
  `ithaca.ap.primitives.verify_key_agreement_signature` (all had unconditionally returned
  `VerificationFailed` since 10800). Callers use the account-bound `ap-ka/2` APIs
  (`verifyKeyAgreementSignatureForAccount` / `ap_verify_key_agreement_signature_for_account` /
  `verify_key_agreement_signature_for_account` and 6-argument `wrapUserKey` with `realm`).
- **Expanded C ABI & Python primitives (`AP_API_VERSION` 11500).** Added to `ap_c.h`,
  `ithaca.ap.primitives`, `ithaca.ap`, and new standalone `ithaca.crypto`:
  - `ap_crockford_decode` mode constants (`AP_CROCKFORD_CANONICAL`, `AP_CROCKFORD_HUMAN`,
    `AP_CROCKFORD_STRICT_CI`), `ap_crockford_encode_bits` / `ap_crockford_decode_bits`,
  - `ap_sha256` and `ap_hmac_sha256`,
  - sans-I/O paged and chunked AEAD (`AP_AEAD_AES_256_GCM`, `AP_AEAD_CHACHA20_POLY1305`):
    `ap_aead_derive_subkey`, `ap_aead_seal_page`, `ap_aead_open_page`, `ap_aead_derive_chunk_nonce`,
    `ap_aead_seal_chunk`, `ap_aead_open_chunk`,
  - `ap_utf8_is_valid`, `ap_utf8_normalize_nfc`, and `ap_sanitize_filename`.
  All temporary secret buffers across `src/ap/c_api/ap_c_primitives.cpp` are wiped via RAII guards
  (`ithaca::core::wipeMemory` / `wipeString`) on every return and exception path.
- **Standalone Python package `ithaca` & `ithaca.crypto` without `numpy`.** Updated
  `python/pyproject.toml` (`dependencies = ["cffi>=1.15"]`, optional extras `cb11`, `artifact`,
  `test`, PEP 561 `python/ithaca/py.typed`), lazy root `python/ithaca/__init__.py`, new
  `python/ithaca/crypto.py` (`crypto-python` component in `docs/layers.json`), full type
  annotations, `__all__`, and cleaned Czech docstrings across `python/ithaca/**`.
- **Android API < 34 POSIX process fallback.** `src/process/process_posix.cpp` now provides an
  async-signal-safe `fork` + `setpgid` + `chdir` + `execve` fallback with `FD_CLOEXEC` errno status
  pipe when `posix_spawn_file_actions_addchdir_np` is unavailable (`__ANDROID_API__ < 34`),
  compiled on all POSIX targets and verified by unit tests in `tests/process/test_process.cpp`.
- **Header & doc hygiene.** Cleaned historical `Od 10xxx / ZASTARALE` comments from public C/C++
  headers and Python docstrings and updated `docs/api/ap_python.md` and component documentation.

### core, util, crypto, python, cmake

- **PBKDF2-HMAC-SHA256 / SHA-512 (add-only, `AP_API_VERSION` 11400).** New
  `ithaca/crypto/pbkdf2.h` (`crypto::pbkdf2HmacSha256`, `crypto::pbkdf2HmacSha512`, enabling
  `MBEDTLS_PKCS5_C` over `mbedtls_pkcs5_pbkdf2_hmac_ext` without holding the global PSA lock),
  C API `ap_pbkdf2_hmac_sha256` / `ap_pbkdf2_hmac_sha512`, and Python
  `ithaca.ap.primitives.pbkdf2_hmac_sha256` / `pbkdf2_hmac_sha512` (re-exported on `ithaca.ap`).
- **Sans-I/O paged and chunked AEAD codec (add-only).** New `ithaca/crypto/aead_pages.h`
  (`deriveAeadSubkey`, `sealAeadPage`, `openAeadPageInto`, `deriveChunkNonce`, `sealAeadChunk`,
  `openAeadChunk`, `sealAeadChunkWithNonce`, `openAeadChunkWithNonce`) in `ithaca::crypto`
  (zero file I/O, zero SQLite dependency, wipes output buffers on failure).
- **Static callback `DeviceKeys` factory (add-only).** New C11/C++ header
  `ithaca/crypto/c_device_keys.h` with shared guard `ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED`
  (compatible in any include order with `ithaca/ap/ap_c.h`) and
  `ithaca::crypto::makeCallbackDeviceKeys(...)` in static `ithaca::crypto`;
  `ap::c_extension::makeCallbackDeviceKeys` forwards directly to it.
- **Crockford Base32 extensions (add-only).** `core::CrockfordInput::StrictCaseInsensitive`
  (case-insensitive, skips `-`, strictly rejects `I, L, O, U`), `crockfordBitBufferSize`,
  `crockfordEncodeBits`, and `crockfordDecodeBitsInto` for MSB-first bit streams and grouped codes.
- **UTF-8 RFC 3629, deterministic NFC, and safe filenames (add-only).** New `ithaca/util/utf8.h`
  (`isValidUtf8`, `utf8PrefixSize`, `utf8TruncateBytes`, `utf8CodepointCount`, `normalizeUtf8Nfc`,
  `utf8NfcEncodedSize`, `normalizeUtf8NfcInto` without ICU and with RAII volatile wiping of
  temporary buffers; `ap_codec/text.cpp` now delegates to `util/utf8.h`) and
  `ithaca/util/safe_filename.h` (`sanitizeFilename` with path-traversal stripping, Windows reserved
  device name protection, Unicode BiDi control removal including RLO `U+202A..202E` / `U+2066..2069`,
  and UTF-8-boundary truncation).
- **Self-contained C ABI helpers, conditional JNI RAII, and shared Python CFFI loader (add-only).**
  New `ithaca/core/c_abi_guard.h` (header-only, zero `nlohmann/json`: `wipeMemory`, `wipeString`,
  `toHexLower`, `appendHexLower`, `hexNibble`, `parseHexFixed`, `checkJsonDepthLimit`,
  `guardedCAbiCall`), conditional `ithaca/core/jni_raii.h` (`JniThreadEnv`, `ScopedCBuffer`,
  `ScopedJniSecretBytes`, `ScopedJniSecretCString`, `ScopedJniUtfChars`, `wipeJavaByteArray`,
  `makeJavaByteArray`, `utf8ToJavaByteArray`), and `python/ithaca/_cffi_loader.py` (`python-core`,
  reused by `ithaca.ap._native` and `ithaca.gui._native`).
- **Verified device keys in `DeviceRecord` and `ap_device_devices` (add-only, `AP_API_VERSION` 11400).**
  `device::DeviceRecord` gains `signing_key`, `key_agreement_key`, and `key_agreement_signature`;
  `ap_device_devices` exposes them as lowercase hex (decoded to `bytes` in Python `Device.devices()`).
- **Calm theme helpers and localization (add-only).** `ithaca/gui/theme.h` gains
  `kCalmThemeCount` (10, including `AutumnDark`/`AutumnLight`), `kCalmThemes`, `isCalmTheme`,
  `calmThemeIndex`, and `themeDisplayName` backed by default Czech translations in `src/gui/texts.cpp`.
- **Per-target CMake helpers (add-only).** `cmake/IthacaLib.cmake` gains per-target
  `ithaca_enable_release_hardening`, `ithaca_apply_shared_c_abi_exports` (also used by
  `ithaca_ap_shared` and `ithaca_gui_shared`), and `ithaca_assert_no_forbidden_links`, plus option
  `ITHACA_LIB_SANITIZERS` (default `OFF`) in `cmake/IthacaLibOptions.cmake`.
- **Documentation fix.** Updated outdated Linux backend comment in
  `include/ithaca/crypto/platform_secret_store.h` to reflect `"linux_keyring"` and `"linux_file"`.

### gui

- New `EmbeddedView`, `EmbeddedViewSpec`, and `NativeViewHandle` in
  `ithaca/gui/embedded_view.h` for hosting `view::IApp` inside a foreign native
  parent view (AUv3 / AU / VST3 DAW plugins) without SDL3 or OpenGL.
- Split GUI CMake targets into `ithaca::gui_core` (shared multiplatform
  widgets, embedded fonts, themes, and images), `ithaca::gui` (standalone
  application window over SDL3 + OpenGL 3.3), and `ithaca::gui_embedded`
  (macOS Metal over `NSView*` / `CAMetalLayer` compiled with
  `-fapplication-extension` for App Sandbox / `.appex`; Windows Win32 +
  Direct3D 11 over `HWND` with WARP software fallback).
- Per-instance isolation of ImGui context, font table, theme, and UI scale so
  multiple open windows or plugin editors can coexist in one process without
  interfering with each other.
- Cross-compilation support for embedded font generation via
  `cmake/RunFontEmbed.cmake` (works under `CMAKE_CROSSCOMPILING`), paired with
  `cmake/toolchains/mingw-w64-x86_64.cmake` and
  `./ithaca-lib-run.sh cross-windows`.
- **Two new production themes (add-only).** `ThemeId::AutumnDark` (`"autumn_dark"`, index 14) and
  `ThemeId::AutumnLight` (`"autumn_light"`, index 15) are appended at the end; `kThemeCount` is now 16.
  Existing indexes, keys and the library default (`N1`) are unchanged. The light variant keeps the
  0xEE brightness ceiling.
- **AutumnDark coral is now `0xDD8484` (was `0xD97777`).** Danger text on the canvas `0x0B334D`
  reaches 4.83:1 instead of 4.30:1 (WCAG AA 4.5). Value change only; no API change.

### render_api

- Moved `IRenderer::nativeHandle(TextureId)` and inline
  `render::nativeTextureHandle(const IRenderer&, TextureId)` into
  `ithaca/render/renderer.h` (`ithaca::render_api`) so GUI backends (OpenGL,
  Metal, Direct3D 11) obtain native texture handles without linking the OpenGL
  target `ithaca::render`. Existing callers including `ithaca/render/opengl.h`
  remain fully source-compatible.

### ap

- **New event `pairing_signature_invalid` (add-only, `AP_API_VERSION` 11300).** On the approving device,
  when the new device's key agreement signature in `device_add_signature` does not verify for this
  device's own account, the request is still rejected on its own as before, and the application now also
  gets `PairingSignatureInvalid{pairing_id}` (C event `pairing_signature_invalid` with `"pairing_id"`), so it
  can show a security alert. Emitted at most once per request. Existing events are unchanged.

- **Settings read failure is not reported as damage.** A `.json` settings file that cannot be read
  (over the read limit, or an I/O error on the open file; its content is read tolerantly) now fails with "settings file is invalid: …"
  instead of "profile is damaged: …". Message
  text only; the code stays `Format`. Every other "profile is damaged" message is unchanged, so an
  application can keep telling real damage from a settings mistake by that prefix.
- **Clearer error for a profile from before control protocol version 4.** When the profile's own device
  list does not verify for the account, `Profile` / `Device` open fails as before (`VerificationFailed`,
  "profile is damaged"); the message now adds that a profile created before version 4 (ap-ka/1 device
  list) cannot be migrated and must be created again. Code unchanged.
- **`device_add_ended` carries `detail` (add-only, `AP_API_VERSION` 11200).** `device::DeviceAddEnded::detail`
  and the `"detail"` field of the C event hold the state machine's discard reason. With `reason`
  `discarded`, `not_confirmed` means the user discarded the add; any other value (`account_invalid`,
  `account_mismatch`, `list_rejected`, `unwrap_failed`, `user_key_mismatch`, `sas_failed`,
  `reveal_failed`, `signed_failed`, `result_unexpected`) is a failed verification or send, which an
  application should show as an error rather than as a cancellation. With `commitment_lost` it is
  `link_closed` or `commitment_lost`; empty for `rejected` and `expired`.
- **Behaviour fix: two device add reasons.** An approved result that arrives before the new device
  confirmed the code now ends with `discard_reason` `result_unexpected` (it used `not_confirmed`, the
  user-discard reason). On the approving device, a local failure to sign or send the approval now
  reports `operation_failed` `device_add_approve` with `unavailable` (it reported `invalid`): the
  approval stays and `approveDeviceAdd` can be called again, while `invalid` from the relay ends it.

- **Device add ends when the control connection ends (`AP_API_VERSION` 11100).** This covers a
  network drop, `Device::disconnect()`, and a protocol or handshake failure. The new device keeps
  the commitment nonce only in the connection that sent the request, so a pending device add can no
  longer complete once that connection is gone. The library now reports the end right away:
  `device_add_ended` with `reason` `commitment_lost` is queued before the disconnect event, also for
  a request the relay has not answered yet (`pairing_id` is then all zeros). The client state machine
  reports it as `DeviceAddEnded` with `discard_reason` `link_closed`. This applies to control
  protocol version 2 and later; in version 1 the request still resumes from the `hello` reply. The
  `Device` facade reports one end per device add: after reconnecting it reports no further end of the
  same add (neither `commitment_lost` nor `rejected` from the `hello` reply; same `pairing_id`, or
  any when the relay had not accepted the request). An end of a different add is still reported. The state machine of the next connection
  still reports `commitment_lost` if the relay lists the request in the `hello` reply. Previously
  nothing was reported when the relay had already ended the request, and `status().pending` silently
  went back to `none`. A pending registration that the relay no longer reports in the `hello` reply
  now ends with `registration_ended` (`expired`).
- **`device_add_started` carries `pairing_id` (add-only, 11100).** `device::DeviceAddStarted::pairing_id`,
  C event field `"pairing_id"` (hex), Python `bytes`.
- **Replies to a discarded device add request are ignored (11100).** After `discardDeviceAdd` and a
  new `device_add_request`, the reply (or error) to the earlier request is dropped and logged as
  `device_add_reply_ignored` with `reason` `stale_request`, so the code from the phone always goes to
  the latest request.
- **Relay-attested peer account for invites (`AP_API_VERSION` 11000, documented exception to the
  add-only rule).** On control protocol version 4 the `invite_fetch` result carries `peer_user_id`
  (the account of the invite creator, from the relay's invite record) and the `invite_request`
  notification carries `peer_user_id` (the account of the recipient, from its authenticated
  connection). The device list inside an invite box is verified only with the peer's own user key;
  applications can compare its `user_id` with `peer_user_id` and refuse the invite when they differ.
  - New members: `control::InviteFetchResult::peer_user_id`, `control::InviteRequest::peer_user_id`
    (`std::optional<std::string>`), `CommandResult::invite_peer_user_id`, and `peer_user_id`
    (`std::string`, empty below version 4) in the `InviteFetched` and `InviteRequestReceived`
    events. C API and Python events `invite_fetched` / `invite_request_received` gain
    `"peer_user_id"`; Python `server.RESULT_FIELDS` gains `"peer_user_id"`.
  - Behaviour change: a version 4 client treats an `invite_fetch` result or an `invite_request`
    without a valid `peer_user_id` as an invalid message and closes the connection, and
    `ControlServer` refuses to send either without it on version 4 (caller error). A relay and its
    clients must therefore be upgraded together. Connections below version 4 are unchanged: the
    field is not sent, and a well-formed value is ignored if present (a malformed one fails decoding
    in every version).

- **`retry_after` from a refused device connection (`AP_API_VERSION` 10900, add-only).**
  `Device::connectTo(..., ConnectFailure& failure, uint32_t& retry_after)`, C
  `ap_device_connect_to_retry_after` and Python `err.retry_after` on `connect_to` errors return the
  number of seconds the relay asks the caller to wait (non-zero only for `throttled` and
  `unavailable`). The relay limit on opening sessions applies to the whole device. Existing
  overloads and `ap_device_connect_to_failure` are unchanged.
- **`ap.UnsupportedError` (Python).** Error code 5 (`Unsupported`) now raises `ap.UnsupportedError`,
  a subclass of `ap.ApError`; existing `except ap.ApError` handlers with `name == "Unsupported"` keep
  working unchanged.
- **Documented security exception to the add-only rule (`AP_API_VERSION` 10800).** A device record
  is valid only for the account it was signed for (ap-ka/2). The account-less key agreement
  signature (ap-ka/1) is no longer accepted anywhere, so a device record cannot be copied into the
  device list of another account. The following existing functions keep their signatures but change
  behaviour:
  - `secure::verifyKeyAgreementSignature` and C API `ap_verify_key_agreement_signature` always return
    `VerificationFailed` (the same error as an invalid signature). Use
    `verifyKeyAgreementSignatureForAccount`.
  - `secure::wrapUserKey` without `realm` always returns `VerificationFailed` and wraps nothing. New
    overload `wrapUserKey(user_private_key, realm, user_id, ...)` checks ap-ka/2 for that account.
  - `identity::parseDeviceList`, `createFirstDeviceList` and `addDeviceToList` accept only device
    entries whose `key_agreement_signature` is ap-ka/2 for the `realm` and `user_id` of the list.
  - `device::Device::sealToDevice` checks ap-ka/2 for the own list; a `ContactPeer` needs the new
    fields `realm` and `user_id` (C API `ap_device_set_contact_peers`: `"realm"`, `"user_id"`),
    otherwise `NotFound`.
  - C API `ap_device_keys_describe` and Python `DeviceKeys.describe` no longer return
    `key_agreement_signature`; use `describe_for_account`.
  - Control messages version 4 (`kControlProtocolVersionAccountBinding`): device add binds the new
    device to the account only after the short pairing code. `device_add_request` and
    `device_add_pending` no longer carry `key_agreement_signature` (the field is now
    `std::optional` in `DeviceAddRequest`, `DeviceAddPending` and `StartDeviceAdd`). New messages
    `device_add_account` / `device_add_account_delivered` (account sealed for the new device and
    signed with the user key) and `device_add_signed` / `device_add_signature` (ap-ka/2 of the new
    device), server commands `DeviceAddAccountCmd` and `DeviceAddSignedCmd`.
    `ControlServer` answers `device_add_request` on a connection below version 4 with
    `version_incompatible`; `ControlClient::startDeviceAdd` returns `Unsupported` below version 4.
    `approveDeviceAdd` keeps its signature: it sends the account first and approves when the
    verified signature arrives. Relays and clients that only speak versions 1-3 cannot add devices
    and must be updated together with the library.
  - New log events `device_add_account_sent`, `device_add_key_signed`,
    `device_add_signature_received` (appended at the end of the catalog) and new enum values
    (`device_add_step`, `device_add_discard`, `audit_device_add_step`).
  - Golden vectors: device lists use ap-ka/2; `key-agreement-signature.json` now lists ap-ka/1
    signatures as invalid; new device-list cases for an ap-ka/1 entry and for an entry signed for
    another account; version 4 message examples.

- New account-bound key agreement signature (ap-ka/2: `"ap-ka/2" || device_id ||
  key_agreement_key || L(realm) || L(user_id)`) and add-account signature made with the user key
  when a new device is paired (ap-add-account/1). C++ `secure::signKeyAgreementKeyForAccount`,
  `verifyKeyAgreementSignatureForAccount`, `keyAgreementSignatureInputForAccount`,
  `AddAccountBinding`, `addAccountSignatureInput`, `signAddAccount`, `verifyAddAccount`
  (`ithaca/ap/secure/signatures.h`); C API `ap_device_keys_describe_for_account`,
  `ap_verify_key_agreement_signature_for_account`, `ap_sign_add_account`, `ap_verify_add_account`
  (`AP_API_VERSION` 10700); Python `DeviceKeys.describe_for_account`,
  `primitives.verify_key_agreement_signature_for_account`, `sign_add_account`, `verify_add_account`;
  golden vectors `key-agreement-signature-account.json`, `add-account-signature.json`. Add-only:
  existing functions are unchanged.

- `ControlClient` (new device B): a `device_add_confirm` reply that arrives after
  `discardDeviceAdd()`, or belongs to another `pairing_id`, is now ignored. Before, a late success
  re-opened the discarded pairing (`pairing_code_ready`, `confirmPairingCode` accepted) and a late
  error emitted `operation_failed` and re-opened the code step. New log event
  `device_add_reply_ignored` (WARNING, `reason` = `other_pairing` | `wrong_step`), appended at the end
  of the catalog (`EventId` 107, `kEventCount` 108; existing values unchanged).

- New `identity::sameDeviceName(a, b)` (`ithaca/ap/identity/device_list.h`), C API
  `ap_same_device_name` (`AP_API_VERSION` 10600) and Python `core.same_device_name`: the
  device-name comparison the device list uses for replacement and rename (case-insensitive for
  ASCII, Latin-1 and Latin Extended-A, other characters exact). Add-only.

### tests

- **OS key store tests are opt-in (`os_keystore` label).** The cases that write to the real OS
  store (macOS user Keychain, Windows DPAPI / CNG) moved to `tests/crypto_platform/os_keystore/`
  (`test_crypto_platform_os_device_keys`, `test_crypto_platform_os_secret_store`). Together with
  `test_crypto_platform_example` and the Python `test_platform.py` store cases, they now run only with
  `ITHACA_TEST_OS_KEYSTORE=1`. Without it, ctest reports the three programs as Skipped (they print
  `ITHACA_OS_KEYSTORE_SKIPPED`) and the Python cases are skipped with a reason.
  `test_crypto_platform_device_keys` and `test_crypto_platform_secret_store` keep the cases that do
  not touch the store and always run. `ithaca-lib-run.sh` / `.ps1` pass `-LE os_keystore` unless the
  variable is set. A CI job that relied on these cases running by default (for example the
  Windows platform workflow) now has to set `ITHACA_TEST_OS_KEYSTORE=1`. No library change.

### crypto/linux

- **`PlatformSecretStore::deleteSecret` without a record file.** When the record file in
  `metadata_dir` is missing, the call can no longer tell whether the secret was kept in Secret
  Service. A locked or failing Secret Service now returns `Device` instead of `ok`, so an item is not
  left behind while the caller believes it is deleted; retry after the keyring is unlocked. A system
  without Secret Service (`Unsupported`) still returns `ok`. Signature unchanged.

### util

- `ithaca::util::i18n`: translation registration (`add`, `addDefault`,
  `addScoped`) and lookup (`tr()`) are now thread-safe (`std::shared_mutex`
  with pointer-stable storage in `std::deque`), allowing multiple plugin
  instances in a single process to register and read translations concurrently.
- New `ScopedFlushDenormals` RAII guard in `ithaca/util/denormals.h`:
  non-copyable, non-movable, `noexcept`, RT-safe; saves and restores only the
  FTZ/DAZ (x86) or FPCR FZ bit 24 (ARM64 GCC/Clang and MSVC `_M_ARM64`) without
  touching rounding modes or sticky exception flags, skipping CSR/FPCR writes
  when unchanged. Also fixes missing `"memory"` clobbers on ARM64 `mrs`/`msr
  fpcr` inline assembly in `enableFlushDenormals()`.
- New worker-budget SSOT in `ithaca/util/parallel.h` (`src/util/parallel.cpp`):
  `kWorkerBudgetEnv` (`"ITHACA_JOBS"`), `kMaxWorkerBudget` (`1024`),
  `workerBudgetFrom()`, and `workerBudget()` with strict locale-free ASCII
  parsing and safe `[min_workers, max_workers]` clamping (an explicit
  `ITHACA_JOBS=1` may go below `min_workers`). `util::loaderWorkers()` and
  `tasks::threadLimitFrom()` / `tasks::defaultThreadLimit()` now delegate to it.
- New `RtRetireQueue<T, N>` in `ithaca/util/rt_retire_queue.h`: fixed-capacity
  lock-free MPMC deferred-`delete` queue (`push()` is RT-safe and zero-alloc;
  `collect()` and destructor are non-RT).
- New `TripleBuffer<T>` and `kCacheLineSize` in `ithaca/util/triple_buffer.h`:
  wait-free SPSC triple buffer with cache-line and over-aligned `T` slot
  separation, `acq_rel` exchanges on both producer and consumer for ARM64
  safety, and `prepareWrite()` / `commitWrite()` alongside `publish()`. Add-only.

### ap (own device name before registration)

- New `ControlClient::setOwnDeviceName(name, now_ms)`,
  `ControlConnection::setOwnDeviceName(name)` and
  `Device::setOwnDeviceName(name)` (C: `ap_client_set_own_device_name`,
  `ap_connection_set_own_device_name`, `ap_device_set_own_device_name`;
  Python `set_own_device_name`): set the name of this device before
  registration or device add, also while connected (`setSetting("name")`
  still refuses that). Only without an account; with an account use
  `renameDevice` / `rename`. In an open connection a new `hello` carries the
  name, so the next `register` / `device_add_request` matches it; after an
  error answer to that `hello`, `startRegistration` / `startDeviceAdd` fail
  with `InvalidArgument` until `setOwnDeviceName` is called again (the same
  name re-sends `hello`). Errors: `InvalidArgument` (account held,
  registration or device add in progress, `hello` on its way, invalid name),
  `Io` (`ControlConnection`: stopped connection; `Device`: profile write -
  a connection that has just ended keeps the name for the next one). `Device` restores the profile setting when the connection
  refuses the name and keeps it when the connection has ended.

### ap (device list changes wait for the relay)

- `ControlClient::revokeDevice` / `renameDevice` no longer make the new device
  list version held at once. The relay is the source of truth: the version is
  held (and `DeviceListChanged` is emitted, so the profile stores it) only when
  the first `device_list_update` after the result of the carrying `hello` is
  exactly that version. Before, a list the relay did not take (`stale_list`,
  e.g. a concurrent change from another computer) stayed held locally and the
  relay list was then refused as older or forked.
- A refused version is dropped and reported as `OperationFailed{Hello,
  StaleList}`; the held list becomes the relay list by the usual acceptance
  rules (signature and rollback checks unchanged). A `hello` error reports the
  relay code; a closed connection or no verdict within the new
  `ControlTiming::list_confirm_timeout_ms` (30 s, C/Python `timing`
  key `list_confirm_timeout_ms`) reports `Unavailable`, and a device that is
  not registered after `hello` reports `NotAllowed`. The caller may retry the
  call. A revocation is therefore effective only after relay confirmation.
- While a change waits for the verdict, another `revokeDevice` /
  `renameDevice` fails with `InvalidArgument`. A refused rename of this device
  restores its previous `device_info.device_name` (also in
  `ControlConnection`, which now takes the name from the client).
- New `ControlClient::deviceInfo()`: the `device_info` the next `hello`
  carries. `list_confirm_timeout_ms = 0` means no limit.

### process

- New `Process::writeSome(bytes) -> Result<size_t>`: writes what fits into the
  stdin pipe and never waits (0 = pipe full, try again later). For loops that
  serve several things at once; `write` still waits up to 2 s. Add-only.

### net

- New `TcpListener::handle()`: the listening socket handle (`kNoSocket` when
  closed) for an external event loop (`poll`, libssh `ssh_event_add_fd`). When
  the loop reports it readable, `accept(0)` takes the connection. The listener
  still owns the handle. Add-only; nothing else changes.
- `TcpListener::accept` skips a pending connection that vanished before it was
  taken (`ECONNABORTED`, Linux `EPROTO`/`ENETDOWN`/... per accept(2), Windows
  `WSAECONNRESET`/`WSAENETDOWN`) instead of failing with `Io` (a lasting such error
  ends in `Timeout` once the deadline passes or after 64 tries); with `accept(0)` the result is
  then `Timeout`. `Io` is left for lasting problems such as `EMFILE`.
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
- On Windows `listen` with options fails (`Io`, `ListenError::Other`) when
  `SO_EXCLUSIVEADDRUSE` cannot be set, instead of listening without it.

### ap (hardening from a code audit)

- `Profile::open` reads `ap.device_keys` and `ap.user_key.wrapped` like
  `io::readPrivateFile`: a symlink, a file of another owner or with group/other
  permissions (Windows: an ACL not limited to the user) is refused with
  `Format` "profile key file is not private or not readable ...". Restored
  backups must keep mode 0600.
- `parseDohPinResponse` (and `ap_dns_pin_parse_doh`): a truncated answer
  (`TC`) is `Unavailable` (the lookup tries the next resolver); every Answer
  record needs a string `name` (behaviour change: a record without one is
  `Unavailable`); TXT records are taken only from `fqdn` or from
  the CNAME chain starting at `fqdn` (case and trailing dot ignored, linear
  time), other names are ignored.
- `ControlServer` closes with `keepalive_timeout` after
  `ControlTiming::max_unanswered_pings` (new, default 4, 0 = no limit; also
  `timing.max_unanswered_pings` in the C API JSON) unanswered pings, and a
  repeated `device_add_pending` no longer resets the stored pairing flags.
  `ControlClient` sends the next ping only after the previous one was answered.
  `ControlServer` keeps no copy of the service private key after `create`.
- `ControlClient`: when signing an approval again after `stale_list` fails,
  the approval ends with `device_add_approve_failed` and `OperationFailed`
  (operation `device_add_approve`, error `stale_list`) instead of hanging.
  This applies to transient signing errors too (no retry on the next list
  update); the user approves again.
- `NoiseHandshake::failed()` (new): after an error that changed the handshake
  state, further `writeMessage`/`readMessage` return `InvalidArgument`.
- `FrameAssembler::appendChecked` (new) with `kPendingMax`/`kFrameChunkMax`; the
  envelope state machines feed input in chunks of at most one frame.
- `TransportOptions` zeroes `proxy_password` on destruction;
  `wipeProxyPassword()` (new; call it before assigning over a stored
  password). It stays an aggregate, but it now declares a destructor, so
  moving it copies and move operations are no longer `noexcept`.
- `CborValue::wipe()` and `CborWipeGuard` (new): zero a decoded tree that holds
  secrets.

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
