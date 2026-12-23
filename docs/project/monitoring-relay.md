# Encrypted Gate leases and monitoring

A deployment build adds a read-only outbound Device Relay client. A user explicitly opts in over the local USB Serial/JTAG port. There is no remote command handler. Local control and mining have no dependency on the relay.

## Build

Set `BWG_RELAY_HOST` to the deployment's lowercase DNS name without a scheme, path or port. Use a public hostname with a certificate accepted by the firmware trust bundle. Build with ESP-IDF v6.1, the correct deployment's public trust and owner-signed capabilities. Keep the private signing keys with the owner.

```bash
source ~/esp/v6.1/esp-idf/export.sh
BWG_TRUST_DIR="$PWD/reference/trust" idf.py -B build-monitor -D "BWG_RELAY_HOST=$BWG_RELAY_HOST" build
```

The reference packaging script accepts the same environment variable and records it in the rebuild instructions. The bundled public trust must match the deployment. Use separate build directories for separate environments. A fresh build without a hostname keeps the relay disabled and permits legacy signed TCP leases. No image enrolls on its own.

A pinned build initializes SNTP even when the ordinary pool does not need it. It uses immediate synchronization because a smooth-sync callback can arrive while the wall clock is still too old for TLS. Certificate verification and the synchronized clock check remain mandatory. For ordinary Stratum V1 mining, select the pool's DNS host and certificate bundle mode in AxeOS. The firmware refuses a plaintext V1 fallback from a TLS primary in this build. Signed Gate leases require `stratum+ssl://`, a canonical DNS name, an explicit port and a trailing slash. The scheme is part of the signed request. The existing V2 qualification path retains its separate authentication. The existing bundled-CA Stratum transport checks the server hostname. A failed connection does not change the signed endpoint. A secure V1 lease cannot begin before SNTP synchronizes.

## Pairing

Use the management website's passkey-protected pairing flow with the Gate session closed. Pair one miner at a time at 115200 baud. The idle USB request is `bwg-pair HOST NONCE` plus LF. The host must match the build pin exactly. The challenge is 32 bytes encoded in canonical unpadded base64url. The device signs the three ASCII lines `bitaxe-pair-v1`, host and nonce with LF separators and no trailing LF using its persistent Ed25519 device key. The same USB writer that owns Gate output returns `BWG_PAIR`, a space and a JSON object with `publicKey` and `signature`, then LF. Active Gate sessions reject idle pairing lines.

The backend verifies the local signature and consumes the nonce to bind an owner. The client tries to authenticate for up to five minutes while pairing completes. It remembers the host in the `bwg_worker` NVS namespace only after the relay authenticates it. A new build pinned to a different host cannot reuse that pairing. The local `bwg-unpair` command followed by LF clears this device's relay selection. Require `BWG_UNPAIRED` before assuming it persisted. This local disconnect leaves the server-side owner grant intact. Use the management app to revoke the grant.

## Device Relay

The client uses WSS on port 443 at `/api/relay`. It requires a synchronized clock and bundled certificate validation. The server sends a fresh challenge. A separate signature over `bitaxe-relay-v1`, host and nonce authenticates the socket. A pending or refused connection sends no samples. The server's revoked status clears local pairing and stops reconnects. Network errors back off to one minute. After a successful session, the retry delay resets to one second.

One unfragmented binary WebSocket frame carries each management Protobuf message. The firmware accepts only a canonical challenge, ready, revoked or unpaired frame. Its fixed 192-byte send and receive buffers hold only the supported fields. The client sends sequence numbers starting at 1 on each authenticated connection, one sample every ten seconds. No pool endpoint, credential, wallet, IP address, SSID or raw log belongs in a sample.

| Fields | Meaning                                                                                    |
| ------ | ------------------------------------------------------------------------------------------ |
| 1–4    | Type, challenge nonce, device public key and signature                                     |
| 5–9    | Sequence, MH/s, milliwatts, thousandths of a degree Celsius and fan RPM                    |
| 10–13  | Active pool session's accepted and rejected shares, boot uptime in seconds and mining flag |
| 14–15  | Firmware version and board version                                                         |

Counters can restart when the pool session changes. Sensor values unavailable while the ASIC is off may read zero. See `components/bwg_worker/host_test/test_monitor.c` for matching wire fixtures. The relay uses a separate low-priority task. The USB reader only queues a bounded request.

## Relay startup

Both test boards running `2b43b389` logged that the relay was unavailable even though mining controls worked. The network task now requests its stack in PSRAM. It sends signing and storage requests to the Gate owner task, which uses internal RAM. Failure to initialize queues or allocate the network task leaves monitoring disabled and records the failure stage. Check for `Monitoring relay ready` in the current boot log before pairing. Close all Gate sessions first. Confirm a signed reply, fresh samples and a successful reconnect after a supervised restart to establish that pairing persisted.

## Hardware acceptance

The host suite verifies signed transport tampering, hostname validation, no downgrade, idle USB isolation, distinct proof domains, bounded reconnects and exact wire fixtures. A build or matching fixture cannot establish physical behavior.

1. Record the source revision, board type, image digest, trusted deployment and recovery image. Match the private board record before writing. Use separate runs for Gamma 601 and Ultra 205. Retain the Ultra display observation as an open check.
1. Check ordinary TLS mining and signed TLS leases with correct trust, untrusted or expired certificates, wrong host, unsynchronized clock and connection interruption. Check lease stop, replay refusal and restoration of prior running or paused state.
1. Verify local confirmation and per-device pairing. Disconnect USB, reboot and observe new samples from another network. Compare readings with AxeOS. Inspect free heap, task stack margins, heartbeat timing and thermal behavior during simultaneous WSS and Stratum TLS.
1. Interrupt one device and verify it becomes stale without affecting the other. Restore connectivity, then revoke it and confirm the old owner sees no new data. Check recovery after local unpair, NVS write failure and relay outage. Confirm a relay failure cannot interrupt ordinary mining.
1. Keep hardware and live mainnet sessions supervised. Publish only sanitized results. Firmware checks do not establish mainnet payout or economic behavior.
