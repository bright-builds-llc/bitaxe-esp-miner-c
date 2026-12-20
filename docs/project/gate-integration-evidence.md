# Gate integration evidence

Evidence for Bitcoin Work Gate parity with the Rust firmware, recorded 2026-11-01. Every claim below is about this one image on this one board, unless a line says otherwise, and none carries over from a Rust image or an earlier image of this tree. The Gamma 601 has its own section and image, and nothing else here covers it. "The 205 on `f7139ad`" is the latest full run on this board, recorded 2026-11-02, and the sections before it are about earlier images. "The lifecycle rerun on the 205" and "Ticket 07 on the 205" are later, narrower runs on `247d2cd`.

| | |
|---|---|
| Board | Bitaxe 205 (BM1366), 485 MHz, 1200 mV, matched by base-MAC digest before each ROM write |
| Source | Uncommitted tree on `a8b57a5`. The image reports that commit, so a build from the commit holding this file reports a different commit and hashes, from the same firmware source |
| Image | `esp-miner.bin` SHA-256 `f900e43ff1fb2805ffca10a2c7dd8df0264448b8f17e797d18aa5c97bf9766e7` |
| ELF | SHA-256 `b72acedd3a5ea5eae5dcec4bfc4a71534118c984e0ab0c6a19dcbb684986954b` |
| Gate | `bitaxe-turnstile-system` at `b7751451cf51c787d7523dbd44076d8e5c3ea882` |
| Trust | A test authority, built into this image. It is not the owner's capability or keys |
| Pool | A real pool, through a lease grant, for leases. The Rust repository's Stratum V2 fixture for V2 and Noise. Their values stay out of this file |

## Checks on this source

| Check | Result |
|---|---|
| `bash tools/run_bwg_host_tests.sh`: conformance fixtures, plain and ASan/UBSan | 597 of 597 |
| `bash tools/run_qemu_tests.sh`: Unity tests in QEMU | 248 of 248 |
| Default build, no `BWG_TRUST_DIR` | Builds, 2,977,328 bytes, no proof marker |
| Proof build | Builds, 2,978,304 bytes, marker present once |
| Test image with the test authority | Builds, 2,982,480 bytes |
| `bun scripts/bright-builds-check.ts all` | 0 findings |

## The Gate's own pages, in Chrome's real WebSerial

`tools/bwg_gate/page_run.ts` drove `conformance/bwg-worker-serial-0.2/restoration.html` by CDP, with no shim. All eight scenarios ended with no first failure, and start replies took 11.0 to 11.4 s against the 30 s limit.

| Scenario | Device's reason | Notes |
|---|---|---|
| `completion` | `challenge_satisfied` | Start, renew, restore, close. The supervisor reports `unverified` by design, with cleanup confirmed |
| `pause` | `paused` | |
| `cancel` | `cancelled` | |
| `expiry` | `lease_expired` | |
| `monotonic_uncertainty` | `monotonic_reset` | Clock stimulus used |
| `disconnect` | `connectivity_lost` | The host took the board off the USB bus by re-enumeration during a lease. Chrome reported the loss, and the board stopped |
| `reboot` | `reboot` | |
| `authorization_negatives` | `connectivity_lost` | A replayed renew was rejected, and its review reads context `current`. A replayed start was rejected, and its review reads context `mismatch` |

## Acceptance, through the Gate's page in Chrome

`tools/bwg_gate/acceptance_run.ts` ran each plan with `acceptance_supervisor.ts` judging it through Rust's window judge, in order, on one board. Each budget below is a permanent charge in the board's NVS.

| Plan | Ordinal | Result |
|---|---|---|
| `attempt_normal` | 62 | Passed. 9 renewals, 178,214 ms active, 12 accepted, 0 rejected, 61 nonces, last chip reading 44 °C |
| `attempt_diagnostic` | 63, 73 | 63 was refused, see "A refused Start". 73 passed: 3,085 ms active, 2 nonces. `worker-mining-progress-v2` reports filter `bm1366-ticket-256-leading-zero-40-v1`, 4 matches, 0 misses |
| `attempt_foreground` | 64 | Passed. `heartbeat_timeout`, closed 2,801 ms after the last heartbeat, stop started at 2,809 ms |
| `attempt_heartbeat` | 65, 66, 67 | Passed three times. `heartbeat_timeout`, closed at 2,800 ms each time, stop started at 2,802, 2,826 and 2,867 ms |
| `trace` | | Available. 1 event dropped on the boot that held attempts 62 to 67. The trace drops an event rather than block, and counts it. The cause of the one drop wasn't determined |
| `restart` | | Stage `complete`, acknowledgement matched, boot ordinal 45 to 46, software reset seen, identity matched, runtime ready, 0 port reopens, 7,127 ms |
| `soak` | soak 8 | Passed. Exactly 600,000 ms, 28 renewals, 33 accepted, 0 rejected, 245 nonces, 636 samples, 0 unsafe, final chip 44 °C |
| `endpoint` | | `matchesBoard` true, HTTP 200 |
| `cadence` | 68 | Attempt passed: 66,140 ms active, 0 accepted, 29 nonces. No share fell inside it. Phases below |
| `attempt_normal`, twice more | 69, 70 | Passed. 178,908 and 178,312 ms active, 14 and 13 accepted, 0 rejected, 63 and 102 nonces, last chip reading 45 and 44 °C |
| `core_dump_self_test` | | Stage `complete`, panic reset seen, identity matched, boot ordinal 46 to 47, 7,775 ms. Section below |

The attempt ledger read 8,340,000 ms at ordinal 73, and the soak ledger 4,800,000 ms at ordinal 8. Ordinals 71 and 72 are this image's V2 shares, and the earlier ordinals are this session's earlier images.

The acceptance campaign's three windows ran once, on an earlier image of this tree, and aren't repeated here: window 0 was consumed and left unverified, window 1 was refused and window 2 passed.

| Cadence phase | Passed | Intervals | Longest interval | Longest execution | CPU mismatches | Priority mismatches | Send failures |
|---|---|---|---|---|---|---|---|
| `idle` | yes | 119 | 509,936 µs | 9,835 µs | 0 | 0 | 0 |
| `usb` | yes | 119 | 546,562 µs | 46,651 µs | 0 | 0 | 0 |
| `mining` | yes | 120 | 522,178 µs | 22,507 µs | 0 | 0 | 0 |

The telemetry loop runs on CPU 0 at priority 5, as the Gate's cadence contract names. The `usb` phase ran 12 probes. All intervals fell in the expected bucket, with 0 dropped observations.

## A refused Start, fixed after this image

Attempt 63 was refused with `command_rejected` about 200 ms after the Gate sent Start, on an idle board at 33 °C. Its record reads `unsafe_observation`, 0 ms active, closed 1 ms after activation and with no stop stage run, and the ledger charged its 30,000 ms. It happened once in this session's 73 attempts, and attempt 73, on the same image, passed. The image at the top of this file carries the defect.

On a paused board the power task read the pause and then ended any lease, and a local stop reports as `unsafe_observation`. A lease that opened between that read and that call ended at once. It erred on the safe side: no work ran and the chip stayed off, but the Gate saw a failed Start and a spent allowance. The task now reads whether a lease is open before it reads the flags. A lease clears its pause before it opens, so an early read of the pause can't end it.

A temporary 400 ms delay after the flag read, never committed, widened the gap on two test images. Without the fix, 3 of 4 leases from a paused board were refused, each logging `local_stop` with no stop stage run. With the fix and the same delay, 6 of 6 started and stopped normally, with no `local_stop` logged.

The clean image with the fix is `esp-miner.bin` SHA-256 `2b3f0c9bb12cb41ba3cf577b0fdf0ea7c764d84ff0ffab0295a7eca163d03ee9`, ELF `5c5166e7587235257d3e041b6a616b55929025f25d855d8713e98618080d3fb5`, an uncommitted tree on `f6f06bb` that reports that commit. This is all that ran on it:

- **Checks:** 248 of 248 in QEMU. The default build is 2,977,344 bytes with no proof marker, the proof build 2,978,320 bytes with its marker once, and the test image 2,982,496 bytes.
- **Frontend:** `npm run test:ci`, 123 of 123. This wasn't run before `f6f06bb` was pushed, and CI failed there on a test mock missing `mineOnBoot`, which this tree fixes. The firmware unit tests passed in CI.
- **Settings:** the same five tags as below.
- **Harness:** all 11 scenarios ended as in the table below, with the same serial failures. A pause during a lease still ended it, logged as `local_stop`.
- **Acceptance:** `attempt_normal` 74, `attempt_diagnostic` 75, 76 and 77, and `attempt_heartbeat` 78 all passed, and the ledger read 8,640,000 ms. Heartbeat closes read 2,800 and 2,801 ms.
- **Logs:** 16 device logs hold no `task_wdt`, "Task watchdog", `usb_tx_failure`, panic or abort line.
- **Close probe:** 0 failures in 600 rounds, in 143 s.
- **Restoration pages:** `completion`, `pause`, `cancel`, `expiry`, `monotonic_uncertainty`, `disconnect` and `reboot` passed in a full run. `authorization_negatives` failed there, as the next section says. Run with `reboot` before it, it then passed 3 of 3, each round rejecting the replayed renewal and Start.
- **Acceptance through the page:** the trace dropped 0. Restart, receipts and the core dump self-test completed. The soak ran 28 renewals and 600,000 ms active with 34 shares accepted, and a later `attempt_normal` ran 9 renewals with 14 accepted. Cadence v1 passed its idle, USB and mining phases, with no send failures.
- **Core dump:** 56,160 bytes decoded, with the receipt the image above reports.
- **V2 and Noise:** through the harness, plain Noise and the channel were accepted, a wrong authority was rejected, a cancel was cancelled, and a share was acknowledged. Through Chrome, the three page attempts first failed to open the port (`serial_operation_failed`) straight after the harness runs. The cause wasn't established. Run after the restoration pages, Noise, the channel and a share were all accepted.
- **Guards and fan stop:** the crash-loop guard paused after 3 abnormal resets, took a lease and cleared its streak. The restart guard held at 627 s after 34 connections, and a lease from the hold worked. A real fan stop ended a lease with `zero_fan`.
- **Later logs:** 11 more device logs hold none of those lines. The two heartbeat closes they record read 2,801 ms.

- **Silent chip and failed starts:** a temporary line, never committed, silenced the chip on a test image of this code, `esp-miner.bin` SHA-256 beginning `94ba32e4736f6c83`. Leases from a paused board were refused with `command_rejected` at 28.9 s, twice. After a resume, failures came 34, 64, 124 and 244 s apart in the device log, and the fifth held with `restart_guard` at 473 s. A lease from that hold was also refused at 28.9 s, and the board returned to the hold with power off.

A race this rare can't be shown absent by passes on the clean image, so the delayed test is the evidence for the fix. It covers the pause. A hardware fault or pool failure flag set just as a lease opens would still end that lease, and that wasn't exercised.

## A Start with no work

`authorization_negatives` failed once on the clean image with `serial_failure: timeout`, 30,008 ms after the Gate sent Start, with the board otherwise healthy. No device log was captured for it, so its cause isn't established.

The same outcome can be made on demand. On that image, on the 205, a lease whose pool accepted the connection and never answered ended in `serial_failure: timeout` at 30.2 s. The board logged "Lease did not reach work within 25000 ms" and began its stop, and 35 s after the Gate gave up it was paused with core voltage off. A failed Start runs the stop before it replies, and a live chip's stop takes about 20 s, so the refusal can't arrive inside the Gate's 30,000 ms limit. The silent chip fits because it has no live chip to stop, at 28.9 s.

This is left as it is. From reading their source, not running them, Rust also stops before it replies, and its wait on a pool that never authorizes runs to the lease's end, so it should reach the same timeout. The Gate treats a timeout and a refused Start alike, closing with `control_failed` and sending no restore. No run here compared the two firmwares, and a pool that merely answers slowly wasn't tried.

A pool that authorized and never sent a job ended the same way on this image, with `serial_failure: timeout` at 30.3 s and the board paused with core voltage off. Rust's source differs here, as "Differences from Rust" says.

## Preservation and the Close probe

Each `worker-preservation-v2` block carries the stored `mineOnBoot` and a digest over a 17-setting allowlist under the domain `worker-public-settings-c-v1`, and `unchanged` held through every step below.

| Step | `mineOnBoot` | Settings tag |
|---|---|---|
| Start | false | `209e742f` |
| Display rotation changed | false | `84fc3a9a` |
| Rotation restored | false | `209e742f` |
| `mineOnBoot` stored on, board still paused | true | `3ff698ee` |
| `mineOnBoot` stored off | false | `209e742f` |

600 Close rounds took 141 s with 0 failures. The same probe on an image before the Close fix failed 11 of 600.

## Receipts, core dump and panic cutoff

The Gate read these as `worker_preparation_receipt` and `core_dump_store_receipt` diagnostic lines.

- **Preparation:** valid after a lease and across a restart, reading `current_step` 9, `outcome` `completed`, `failure` `none`, `interrupted` false, with boot ordinal, generation and uptime. A boot with no lease reads `unavailable`.
- **Store:** every boot reads `ready`, capacity 974,848 bytes. The boot after the self-test reads `store_returned`, requested 56,936 and prepared 56,992 bytes, every result 0, `self_test_marked` true.
- **Stored dump:** read back over the ROM and decoded against this ELF. 56,992 bytes, crashed task `bwg owner`, `abort() was called`, 69 threads. The raw dump stays in private storage, and the partition was erased afterwards.
- **Panic cutoff:** the dump's `bwg_panic_cutoff_receipt` reads `{0x50434f32, 0x402, 0x402, 0x400, 0x703, 0x53544631}`: the magic, the planned pins, the output enable register holding them, the output register with the reset pin low and the enable pin high, the authority word, and the self-test marker. The fatal path runs from IRAM before the dump is written.
- **Owner watchdog:** the owner task is subscribed to the task watchdog. 33 device logs from this image hold no `task_wdt` or "Task watchdog" line, no `usb_tx_failure` line, and no panic or abort line. The logs come over Wi-Fi from a running board, so they say nothing about the moment of a reset.

The self-test is a requested panic. No watchdog expiry or real crash was exercised through this path, except the injected resets under "Crash-loop guard", which don't reach the store.

## V2 and Noise

Each attempt ran on a fresh boot, against the Rust repository's fixture, and `tools/bwg_gate/noise_judge.mjs` or `v2_judge.mjs` joined the records through Rust's pure protocol judges.

| Attempt | Path | Result |
|---|---|---|
| Noise | Harness | Accepted, protocol judge accepted. Connect 74 ms, Act Two read 514 ms, diagnostic 1,010 ms, cleanup 2 ms |
| Noise | Chrome's WebSerial (`attempt_page.ts`) | Accepted, protocol judge accepted. Diagnostic 962 ms |
| Noise, wrong authority | Harness | Rejected: `authority_verified/authentication/wrong_authority` |
| Noise, cancelled | Harness | Cancelled: `cleanup/authority_lost/cancel_requested`, socket never created |
| V2 channel | Harness | Protocol judge accepted. 11 device events, 8 fixture events, 1 connection, longest read 512,457 µs |
| V2 channel | Chrome's WebSerial | Protocol judge accepted. Same counts, longest read 516,533 µs |
| V2 share | Chrome's WebSerial | Protocol judge accepted. 1 submitted, 1 acknowledged, longest read 513,513 µs. Heartbeat to revocation 2,800,000 µs, to shutdown 2,867,000 µs |
| V2 share | Harness | Protocol judge accepted. 2 submitted, 2 acknowledged, longest read 540,600 µs. Heartbeat to revocation 2,801,000 µs, to shutdown 2,893,000 µs |

Reconnecting after a Chrome share's stop took until attempt 7, about 23 s after heartbeats ended, because the stop outlasts the session. Rust's share judge refuses a revocation sooner than 2,800,000 µs after the last heartbeat, and both shares clear it.

## The Gate's controller, from the harness

`tools/bwg_gate/gate_host.ts` ran the Gate's controller over the same port. Timings are the device's own stamps, except the stop replies, which the host observed and which include cooling.

| Scenario | Result |
|---|---|
| `connect` | Baseline, restoration not required |
| `start_abort` (heartbeats stop during Start) | `heartbeat_timeout`, closed at 2,800 ms, stop started at 2,933 ms |
| `heartbeat_loss` (during a lease), 7 runs | `heartbeat_timeout` every time, closed at 2,800 or 2,801 ms, stop started at 2,838 to 2,894 ms. The device stopped 19,575 to 20,082 ms after the stop started |
| `limit_fault` (frequency set outside the catalog mid-lease) | `unsafe_observation` after 6,633 ms active |
| `reviews` | Clock stimulus, device reason `monotonic_reset` |
| `replay` (the same signed Start twice) | `command_rejected`; review shows signature `valid`, context `mismatch`, safe stop `none` |
| `lease_stop` | Start, renewal, `paused`, stop reply 19,768 ms |
| `expiry` | `lease_expired`, `lease_or_budget_expired`, 20,179 ms active |
| `reboot` | Next session reads `reboot` |
| `operator_pause` | A pause during a lease ends it. A paused board then took a lease, the pause returned, and a resume followed |
| `mining` | 15 renewals, 312,603 ms active, 16 accepted, 0 rejected, `paused`, stop reply 29,190 ms |

The stop's tail before cooling is about 16 to 17 s, inside the Gate's 22,550 ms bound, and the cooling proof adds at least 3 s. Rust's soak evidence records about 9.3 s for its shutdown at 575 MHz, so this stop is slower than Rust's while inside the same bound.

## A real fan stop

The fan was set to 0 through the API during a lease, with nothing injected. The lease ended with `unsafe_observation` after 10,985 ms active. The Gate's parser read `worker_revocation_detail` with trigger `zero_fan`, fact `none`, 1,025 ms since the last safe sample. The fan read 0 rpm for about 17 s of the stop, because it goes to 100% only after power is off, and the chip read 41 °C throughout. The settings were restored afterwards.

## Crash-loop guard

Three timer group watchdog resets in a row, injected over the board's built-in JTAG, each read as an interrupt watchdog reset. `mineOnBoot` was on for this test only.

- After the third, the board booted with `miningPaused` true, `pauseReason` `crash_loop`, 0 mV core voltage and no ASIC initialization.
- A lease then ran from that state, with a renewal and a stop reply in 19,469 ms, and the pause returned after the link went quiet.
- A resume restored local mining at about 507 GH/s and cleared the streak. The next watchdog reset did not pause the board.

## Restart guard

Local mining now paces its own restarts, as Rust's does: a failed run backs off from 30 s, doubling to 240 s, and the fifth failure in a row holds until an operator resumes. Ten minutes of hashing in one run clears the count. Pause, the Gate's link, settings and the network don't spend it. `components/bwg_worker/proto/bwg_restart_guard.c` holds the rule, with 15 host tests, and `main/bwg/bwg_local_guard.c` applies it.

A test pool that passes the upstream probe and fails every session ran against the board:

- Power-off to the next run took 31, 62, 122 and 241 s, read by a 3 s poll.
- The fifth failure read `pauseReason` `restart_guard`, `miningPaused` true and power off. One more connection came 12 s later, from a probe already in flight, and none followed in the rest of 150 s.
- A lease ran from the hold and stopped, and the pause returned with the same reason.
- With the real pools back, a resume cleared the reason and hashing returned about 13 s later.

A chip whose replies were cut over JTAG then gave real failed starts: retries came 30, 60, 120 and 241 s apart, and the fifth failure held with `restart_guard` at 494 s. After a reset and a resume, hashing returned in about 10 s. Those retries came from this image, but a lease on the silent chip did not: the test's debugger script ended partway in every try on it, so those runs say nothing either way. A test image of the fixed tree, with one temporary line that cuts the chip's replies and was never committed, gave that lease twice from a paused board. Both were refused with `command_rejected` at 28.9 s, inside the 30 s limit, after 0 chips were detected and the 25 s wait for work ran out, and the board stayed paused with its core voltage off. A lease on a chip silenced from a held `restart_guard` state read the same on the earlier image `981a6404`, at 28.86 s, with the pause and its reason returned.

## The 205 on `f7139ad`

Everything in this section is about this image on this board, recorded 2026-11-02. It's the first run of the stalled-pool change and the lost-pool reason on a BM1366.

| | |
|---|---|
| Board | Bitaxe 205 (BM1366), 485 MHz, 1200 mV, matched by base-MAC digest before its ROM write |
| Source | `f7139ad`, built from a clean worktree and an empty build directory. Its firmware source equals `1a6b464`. Only docs changed in the main tree during the run |
| Image | `esp-miner.bin` SHA-256 `0f00cabc8b2754458f6aa32f7ebec8719e17c96d4beb41decc3e9a98a97414f0`, reporting `v2.15.2rc0-65-gf7139ad` |
| ELF | SHA-256 `c4a921dc2ff2ad4d35fd19a9fb2149a38803a0f5f9bc90f2ef9c814854373366` |
| Gate, trust, pool | As above: the same Gate commit, a test authority and a real pool, with the Rust repository's fixture for V2 and Noise |

| Check | Result |
|---|---|
| Close probe | 600 rounds, 0 failures, 145 s |
| The Gate's eight pages, in Chrome | All eight closed with no first failure, each with its expected device reason, and `authorization_negatives` passed in the full run. Start replies 11.0 to 11.2 s |
| Harness | `connect`, `start_abort` (`heartbeat_timeout`), `limit_fault` (`unsafe_observation`, 6,297 ms active), `reviews` (`monotonic_reset`), `replay` (`command_rejected`, signature `valid`), `lease_stop` (stop 23,068 ms), `expiry` (`lease_or_budget_expired`, 19,932 ms active), `heartbeat_loss` (`heartbeat_timeout`) and `reboot` ended as expected. `operator_pause` failed its first run, see below. The `mining` lease ran 313,191 ms with 17 accepted, 0 rejected, 138 nonces and 15 renewals. Its stop took 52,620 ms, 35,999 ms of it cooling |
| Campaign | Not on this image. Its three windows were spent on earlier images, so the attempts below stand in |
| `attempt_normal` | Ordinals 83 and 88 passed: 178,106 and 178,847 ms active, 12 and 13 accepted, 0 rejected, 78 and 83 nonces |
| `attempt_diagnostic` | Ordinal 84 passed: 2,721 ms active, 1 nonce |
| `attempt_foreground`, `attempt_heartbeat` | Ordinals 85 and 86 passed. `heartbeat_timeout`, closed at 2,800 ms both times, stop started at 2,895 and 2,827 ms |
| `soak` | Passed. Exactly 600,000 ms, 28 renewals, 40 accepted, 0 rejected, 237 nonces, 635 samples, 0 unsafe, judged on the chip's real final reading |
| `cadence` | Ordinal 87. All three phases passed, longest interval 555,916 µs, longest execution 56,450 µs, 0 send failures, 0 dropped |
| `trace` | Available, `droppedEvents` 0 |
| `restart`, `endpoint` | Completed, identity matched |
| Core dump | 56,128 bytes, crashed task `bwg owner`, 69 threads. Receipt `{0x50434f32, 0x402, 0x402, 0x400, 0x703, 0x53544631}` |
| V2 and Noise | Noise accepted through the harness and the page, a wrong authority rejected, cancel cancelled, the channel accepted through the harness and the page. The page's share in that step connected on its seventh try, 46 s in, and the cause of the wait wasn't read |
| V2 shares | 3 of 3 accepted: 1 through the harness and 2 through the page, each on its first attempt. None was refused with `v2_evidence_invalid`, which fits the BM1366's chip IDs being inside the Gate's limits |
| Crash-loop guard | Tripped after 3 abnormal resets, and a lease from that state started and stopped. With and without a lease first, the resume mined and logged "Streak cleared", and one more abnormal reset left the board mining with no pause reason |
| Restart guard | Held at 625 s after 34 connections, then 1 more connection. A lease from the hold started and stopped, and the board recovered |
| Fan stop | Duty 0 ended the lease as `zero_fan`, reason `unsafe_observation`, 1,014 ms after the last safe sample, 11,302 ms active. Settings were restored |
| Starts that can't succeed | A pool that never answers and a pool that sends no job each ended in `serial_failure: timeout`, at 30.2 s, with the board paused and its core off |
| Device logs | Those written during this run hold no `task_wdt`, "Task watchdog", `usb_tx_failure`, panic or abort line |

**Pool faults during a lease.** These ran over V1 or V2 against the same local pools as the 601's, at difficulty 1, with each V1 fault about 40 s after the first share. The Gate's harness lost its session as each lease ended, so these read the device's own record. Each row ended with the board paused and its core off.

| Fault | Result |
|---|---|
| Connection closed once, pool still listening | Reconnected within 0.1 s, and the lease ran on: 15 renewals, 1,638 more shares, 0 rejected, stop 28,721 ms. There was no second reconnect, in the one run |
| Connection closed and connections refused | The lease ended itself about 6 s later, reason `control_failed`. Stop 19,224 ms |
| Pool stops reading and sending, twice | The failed send left the connection. After 3 more connections the lease ended itself about 99 and 112 s after the fault, reason `control_failed`. Stops 27,813 and 28,674 ms. The 601 took about 67 and 71 s, and this board's shares come about half as often |
| New connections meant to go unanswered, 4 runs | The fault wasn't produced. The host's own probe was answered 3 times and reset once, where on the 601 it timed out, so this says nothing about connections that time out. Each lease ended itself about 6 s after the fault with no connection reaching the pool, reason `control_failed`, with stops about 19.5 s. The test host's OS changed between the 601's run and this one, and whether that's why wasn't established |
| V2 fixture killed | The lease ended itself as the fixture died, reason `control_failed`. Stop 19,176 ms |
| V2 fixture frozen | The board didn't notice the stall. Sends kept succeeding, and the attempt ended about 148 s later, reason `control_failed`, closing as it sent its last share. That fits the 16-frame limit the 601 pointed to, at half the rate, but the frame count wasn't read here. Stop 27,121 ms |

**A Start that reached no work.** On the first `operator_pause`, the board was idle and paused, the Gate connected, and its first Start ended in `serial_failure: timeout` at 30.2 s. The board's log reads "Lease did not reach work within 25000 ms", with the chip up after about 11 s and 14 s more passing with no work. This used the real pool, right after `reboot`. That wait needs an initialized chip, first work and a fresh safety sample, the log doesn't say which was missing, and pool logs are silent during a lease, so its cause isn't known. Run again with `reboot` before it, `operator_pause` passed 5 of 5, each time ending a lease with the pause, then taking a lease from the paused board. It may be the same as the `authorization_negatives` timeout under "A Start with no work", which had no log.

The log line now names all three. On a test image of this source plus that change (`esp-miner.bin` SHA-256 starts `2f9137085f39dff6`), a pool that never answers and a pool that sends no job each logged "chip ready 1, work received 0", with a sample age of 22 and 33 ms. Those are made failures, so they show the line works and say nothing about the real pool's case. No image with the line has met that case, and the run above is from the image without it.

The same test image then took 15 more Starts from the real pool, each a `lease_stop` right after `reboot`. All 15 reached work, none logged the line, and their stops took 19,517 to 19,868 ms. With the 5 above, that's 20 passes since the one timeout, so repeating further is a poor way to catch it. The line stays in the image for the next time it happens.

**The long cooling.** The `mining` lease that needed 35,999 ms of cooling was already hot before its stop. Its fan held 7,725 rpm and its chip settled at 66 °C on about 13.4 W. Three repeats of the same length on the test image held 60 to 61 °C at about 4,600 to 5,200 rpm on about 12.4 W. They cooled in 10,999 to 12,004 ms and stopped in 27,371 to 28,468 ms, with 15 or 16 accepted and 0 rejected. Each stop had its fan near full speed, 7,769 to 8,095 rpm by its end, so the slow proof came from the board shedding less heat in that lease, not from the fan or the stop. Why it shed less wasn't established, since the board reads neither ambient temperature nor airflow and nobody was watching it. It had passed by the `soak` about 30 minutes later, which peaked at 61 °C.

Non-claims for this run:

- **Runs:** the checks above ran once on this image, in one sitting, except where a row says otherwise.
- **Stop length:** stops here took 19 to 53 s, longer than the 601's fixed proof in the worst case and 23 s longer than the earlier `mining` stop on this board. The long ones spent up to 36 s cooling to the proof's limit, and "The long cooling" above says what's known about the longest.
- **Not repeated:** the silent chip and failed-start pacing need a temporary test image, and their rows above are from earlier images. Those code paths didn't change.
- **Pool faults:** the 601's non-claims on test pools apply here too. A pool that stops reading was exercised on V1 only for its failed send, as on the 601.
- **Comparison:** the 601's `trace` dropped 1 event and this board's dropped 0, but with one run each that doesn't say why.

## Gamma 601

Everything in this section is about this image on this board. None of it carries over to the 205, or from the 205's sections.

| | |
|---|---|
| Board | Bitaxe Gamma 601 (BM1370, no enable pin, no board temperature sensor), 425 MHz, 1050 mV, matched by base-MAC digest before its ROM write |
| Source | `1a6b464`, clean. The tools ran as committed there, and only this file changed after it |
| Image | `esp-miner.bin` SHA-256 `b6d39d96d9e925de7eba285536165773ba7674c07b3c4ffbf94d7236df611e68`, built from an empty build directory, reporting `v2.15.2rc0-64-g1a6b464` |
| ELF | SHA-256 `a2b53ddc73fff478e22df16f9453edc65e03a7d628adca4c661104d6df4a794d` |
| Gate, trust, pool | As above: the same Gate commit, a test authority and a real pool, with the Rust repository's fixture for V2 and Noise |

| Check | Result |
|---|---|
| Close probe | 600 rounds, 0 failures, 140 s |
| The Gate's eight pages, in Chrome | All eight closed with no first failure, each with the same device reason as the 205. Start replies 10.3 to 10.4 s |
| Harness | `connect`, `start_abort`, `limit_fault`, `replay`, `lease_stop`, `heartbeat_loss`, `reboot`, `operator_pause`, `reviews` and `expiry` completed. The `mining` lease ran 312,468 ms with 23 accepted, 0 rejected, 110 nonces and 15 renewals. Stops took 48,071 and 47,366 ms |
| Campaign | Not on this image. A device spends its three windows once, and this one's identity is kept, so the attempts below stand in. On `af80095` all three passed: `normal` 178,944 ms active, 16 accepted, 0 rejected, 74 nonces; `foreground` `link_closed`, closed at 2,739 ms; `heartbeat` `heartbeat_timeout`, closed at 2,801 ms |
| `attempt_normal` | Ordinals 17 and 22 passed: 178,407 and 178,404 ms active, 12 and 13 accepted, 0 rejected, 60 and 73 nonces |
| `attempt_diagnostic` | Ordinal 18 passed: 1,931 ms active, 1 nonce |
| `attempt_foreground`, `attempt_heartbeat` | Ordinals 19 and 20 passed. `heartbeat_timeout`, closed at 2,800 ms both times, stop started at 2,857 and 2,808 ms |
| `soak` | Passed. Exactly 600,000 ms, 28 renewals, 27 accepted, 0 rejected, 231 nonces, 654 samples, 0 unsafe |
| `cadence` | Ordinal 21. All three phases passed, longest interval 543,887 µs, longest execution 44,487 µs, 0 send failures, 0 dropped. Its window's own check passed too, and judges only the device's stop, since the page stops renewing on purpose |
| `trace` | Available, with `droppedEvents` 1 where `af80095` read 0. The dropped event wasn't identified on this image, and "The dropped trace event" below names the kind |
| `restart`, `endpoint` | Completed, identity matched |
| Core dump | Panic reset seen, identity matched. 56,128 bytes, crashed task `bwg owner`, 69 threads. Receipt `{0x50434f32, 0x2, 0x2, 0x0, 0x703, 0x53544631}`: the pins cut are reset alone, as this board has no enable pin, where the 205's receipt also names enable |
| V2 and Noise | Noise accepted through the harness and the page, a wrong authority rejected as `authority_verified/authentication/wrong_authority`, cancel cancelled, the channel accepted through the harness and the page. Shares are below |
| Crash-loop guard | Tripped after 3 abnormal resets with `pauseReason` `crash_loop`, and a lease from that state started and stopped. The campaign's log read showed no "Streak cleared" line after the resume, so it was tested directly, reading the board after each reset. With and without a lease first, the resume mined and logged the clear, and one more abnormal reset left the board mining with no pause reason |
| Restart guard | Held at 623 s after 34 connections, then 1 new connection in 150 s. A lease from the hold started and stopped, and the board recovered |
| Fan stop | Duty 0 ended the lease as `zero_fan`, reason `unsafe_observation`, 1,043 ms after the last safe sample. The stop drove the fan to 100%, and settings were restored |

A stop on this board takes about 48 s by design, within the Gate's bound: about 16 s of tail, then a cooling proof that always waits 30 s, because the chip has no reading once its power is off. The proof also needs the regulator at 95 °C or below and a turning fan, three readings in a row. Three things follow, and each was seen here:

- **Status during a stop:** the Gate gives up on a status after 30 s, and a status in flight during this stop has no reply until it ends, so the session is lost. From its source, Rust's controller also blocks during a stop, for up to 140 s, but Rust wasn't run this way. `gate_host.ts` and `page_run.ts` wait out the stop on this board before asking.
- **Hello during a handover:** a Hello to a board mining locally has no reply until the handover's stop ends, about 50 s. With the board still mining locally, `completion` and `pause` timed out connecting. Both passed once each run began from a paused boot, connecting on the first attempt.
- **Final reading:** the board reports no chip temperature at the end of a stop, so `soak` was refused as `terminal_cooling_missing` and Rust's window judge has no rule for it. See the judge non-claim below.

**V2 shares and the Gate's parser.** Of twelve share attempts on this image, one was accepted, through the page. The other eleven, eight through the harness and three through the page, stopped with `v2_evidence_invalid` once work was dispatched. On `af80095`, two of five were accepted, one through each. The chip IDs below were read on that image. Both tools parse a status before keeping it, so no refused record exists to read. The Gate's `web/worker-v2-serial.ts:42` refuses a `coreId` above 111 or a `smallCoreId` above 7, which fits the 205's BM1366 (112 cores, 3 small-core bits). The BM1370 has 128 cores and 4 bits. Across the 601's logs, 249 nonces reached core 127 and small core 15, with 23 above the core limit and 140 above the small-core limit. Across the 205's, none of 3,335 did. The refused harness attempt logged a share at core 48, small core 12, and the two refused page attempts have no such log, so their IDs weren't read. Given an accepted record with only those IDs changed, the parser accepts 111/7 and refuses 112/7, 111/8 and 48/12. The firmware reports the chip's real IDs, and from its source Rust's decoder reports the same ranges, so this isn't a difference from Rust. The limit is in the Gate, and until it changes a share on this board passes only when its IDs happen to fit.

**After the Gate's fix.** The Gate's `eb6a770` accepts a `coreId` up to 127 and a `smallCoreId` up to 15. With the Gate checkout at that commit and no local changes, the 601 ran ten more share attempts, six through the harness and four through the page, on the `f7139ad` image (`esp-miner.bin` SHA-256 starts `0f00cabc8b275445`), each on a fresh paused boot. All ten reached `accepted` with no failure, and no private copy of the parser was used. The shares' IDs ranged up to core 127 and small core 14, and eight of the ten had a core of 112 or more or a small core of 8 or more. The fork's judge, `tools/bwg_gate/v2_judge.mjs`, runs the Rust repository's protocol judge, and that judge refused exactly those eight with `v2_asic_fact_domain`. Its `scripts/str005-v2-serial/protocol-shares.mjs:37` and `execution-receipts.mjs:47` hold the same BM1366 limit, `coreId < 112 && smallCoreId < 8`. The two inside it were accepted, 1 share through the harness and 2 through the page. With that judge widened to the same range as the Gate's, in one helper both checks call, in the Rust repository's `f2e1e2ff`, all ten were judged `acceptedProtocol`: 7 shares through the harness and 5 through the page. Its 455 tests pass, including new ones that pass 111/7 through 127/15 and refuse 128/15 and 127/16. Non-claims: the records were judged again, not taken again. The rest of this section ran against `b7751451`, not `eb6a770`.

**Starts that can't succeed.** These ended safely, each with the board paused, its core off and a Gate timeout. None of them got a refusal, because a failed Start stops before it replies and this board's stop outlasts the Gate's 30 s limit. The Gate treats a timeout and a refused Start alike. "Test" is the image described below.

| Check | Image | Result |
|---|---|---|
| Pool that accepts and never answers | This | `serial_failure: timeout` at 30.2 s, after "Lease did not reach work within 25000 ms" |
| Pool that authorizes and sends no job | This | `serial_failure: timeout` at 30.2 s, with the same log line |
| Silent chip, twice | Test | `serial_failure: timeout` at 30.3 s each time, where the 205 was refused at 28.9 s. Chip detection failed within about 1 s, and the Start still waited its full 25 s |
| Failed-start pacing | Test | Retries came 35, 64, 124 and 243 s apart, and the fifth failure held with `restart_guard` at 473 s. The 205's were 34, 64, 124 and 244 s, also holding at 473 s |
| Lease from that hold | Test | `serial_failure: timeout` at 30.3 s. The board stopped and stayed paused with `restart_guard` |

The test image is `af80095`'s source plus one temporary line that cuts the chip's replies, built and removed in one step and never committed. Its `esp-miner.bin` SHA-256 starts `7145409d060d658a`. It reports `af80095`'s version string, so only its hash tells them apart. These three rows weren't repeated on this image, which doesn't touch the chip's path.

**Pool faults during a lease.** These ran over V1 against a local test pool, at difficulty 1, with each fault 40 s after the first share. `af80095` is the image before the change under "Fixed by this evidence" (`esp-miner.bin` SHA-256 `32156fdc7e3dc6c21ed51eb9da31e42577675ccb574e3dc5abc0d7dccb5f5d6d`), and its rows show what that change replaced. An image of the same change built before its commit gave matching results on the faults it ran, which were all of those below but the closed connection with the pool still listening.

| Fault | Image | Result |
|---|---|---|
| Connection closed once, pool still listening | `af80095` | Reconnected within 0.1 s, and the lease ran on: 15 renewals, 3,179 more shares, 0 rejected, stop 47,322 ms |
| Connection closed once, pool still listening, 4 runs | This | Reconnected within 0.1 s each time, and each lease ran on: 15 renewals, 3,154 to 3,262 more shares, 0 rejected, stops 47,270 to 48,226 ms. One of the four reconnected a second time 28 s after the fault, and the other three didn't. Pool logs are silent during a lease, so its cause wasn't found here. "The second reconnect" below finds a short loss of the board's network path |
| Pool stops reading and sending | `af80095` | The lease ran to its end with nothing accepted after the fault. 52 sends each blocked for 5 s, the result task handled 2,267 nonces where a run with no stall handled 3,723, and 11 chip frames were corrupted. Stop 47,623 ms |
| Connection closed and connections refused | This | The lease ended itself within about 7 s, reason `control_failed`, and the board paused. Stop 47,260 ms |
| Pool stops reading and sending, twice | This | The failed send left the connection. After 3 more connections the lease ended itself at about 67 and 71 s, reason `control_failed`, and the board paused. Stops 47,456 and 48,001 ms |
| Connection closed and new connections unanswered | This | A host probe timed out, and the pool saw no further connection. The lease ended itself within about 22 s, reason `control_failed`, and the board paused. Stop 48,442 ms |
| V2 fixture killed | This | The lease ended itself as the fixture died, reason `control_failed`. Stop 47,313 ms |
| V2 fixture frozen | This | The board didn't notice the stall. Sends kept succeeding, and the attempt ended about 75 s later, reason `control_failed`, closing 1 ms after its last share, which fits the record's limit of 16 share frames. Stop 47,975 ms |

The Gate's harness lost its session during each of those stops, as a status in flight does on this board. The V2 runs used a private copy of the harness that keeps heartbeats going, since that scenario's own fault is suppressing them, and a private copy of the Gate's parser with the chip limits widened to the BM1370's. A first attempt at the last three faults was void and is left out of the table: the test pool's backlog still answered connections, and the harness died on the parser's limit.

**The same stall off a lease, on upstream's source.** Upstream's `bb4fd0c` (`esp-miner.bin` SHA-256 starts `e85b1ae4127641d8`) and the same source with the lease condition removed from the fix (starts `65c7e39604dca7fa`) ran with no Gate against the same kind of pool, with a healthy second test pool as the fallback, and were watched for 270 s after each fault. Unpatched, a pool that stopped reading and sending kept the board for the whole watch: 50 failed sends, each holding the result task for 5 s, 1,707 nonces, 10 corrupted chip frames, and no contact with the fallback. Patched, the board reached the fallback in 69 and 72 s with 2,971 and 3,041 nonces and no corrupted frames, and went back when the pool recovered. With no fallback it reached upstream's "all pools unreachable" pause in about 65 s and resumed 16 s after the pool recovered. A pool that stopped reading one connection while still sending jobs kept the unpatched board too, with 51 failed sends and 1,713 nonces, while the patched board reconnected in 16 s and handled 3,194. Every failed send in the unpatched runs reported 0 bytes written, so none of them showed a partial line.

**The dropped trace event.** Two test images logged each drop with its values: source `2384894` plus logging (`esp-miner.bin` SHA-256 starts `b5d3cf8a73ce8fb6`), and source `8df16c9` with the same logging, pool warnings on and no line per nonce (starts `1172e0d864ba9a32`). `trace` read `droppedEvents` 0, 0 and 1 across three boots, and the board's own log, which survives a restart, held the drop behind the 1. Four drops were logged in all, one per boot, over 18 leases and those three boots. All four were stage `dispatch_started`, each with its epoch equal to the current one, 99 to 1,111 wire bytes and 0 queued. Those values pass every other check in `bwg_trace_note`, which leaves only the busy flag, held by another task's note at that moment. The note gives up rather than wait, and counts the drop. Rust's recorder does the same (`serial/trace.rs`, `try_lock`), and the Gate's export only checks that the count is a number, so this is the design working rather than a fault. Non-claims: which task held the flag wasn't logged, and Rust's rate of these wasn't measured.

**The second reconnect.** On the first test image, one of six closed-connection runs connected a third time. It came 77.6 s after the fault, not 28 s as on `1a6b464`, so it isn't tied to the fault. For about 9.4 s in that run, the board's WebSocket log, its HTTP API (an 8 s poll timed out) and its pool connection all went silent together. They came back within 3 s of each other, and the pool saw a reset on the old connection and then a new one. Meanwhile the Gate's USB link kept every 20 s renewal on time, and the 20 s window that held the gap gained 104 accepted shares where its neighbours gained 227 and 258. The Mac's own Wi-Fi log shows its link steady through that window. The second image ran 12 more runs and none of them reconnected a second time. Its log held one beacon timeout, during local mining after a lease, with the board logging normally again 6 s later. So the second reconnect follows a short loss of the board's network path while the board kept running, and reconnecting was the right response. Non-claims: why the path was lost, whether that was the board's radio, the access point or the air, wasn't found. The board's own log of that window was overwritten before it was read. The case on `1a6b464` wasn't examined and is only assumed to be the same. How often Rust or upstream sees this wasn't measured.

Non-claims for this board:

- **Profile:** the board ran the 425 MHz, 1050 mV, manual 100% fan settings already in its NVS, not its stock profile, so nothing here speaks to stock settings or the catalog's top end.
- **Identity:** NVS held no `bwg_worker` before this board's first Gate image, so its identity is new, and carrying Rust's identity over wasn't exercised on this board.
- **Overheat flag:** `overheat_mode` was already 1 from an earlier trip and was cleared by hand before flashing. That trip wasn't investigated here.
- **Judge:** `acceptance_supervisor.ts` shows Rust's window judge the stop's cooling proof as a 45 °C final reading, on this board only, when the stage is `fan_paused` and the reading is null. The judge's other checks, including the stage and the fan, still run, and records on disk are unchanged. This is a substitution for the judge's check, not a temperature measurement. The `soak` check allows the same substitution.
- **Runs:** the checks above ran once on this image, in one sitting, except where a row says otherwise. Eleven of the twelve V2 share attempts were refused by the Gate's parser, so the harness has no accepted share on this image, only the page. "After the Gate's fix" has the later run on `f7139ad`.
- **The 205:** the same firmware source ran on the 205 under "The 205 on `f7139ad`", as its own image and with its own results.
- **Pool faults:** a local test pool and a small receive buffer stand in for a real pool's failure. The connections that time out were dropped by a full backlog on the test host, not by a lost network path. A V2 attempt's record wasn't read after the fixture died, since the session ended with it, so the cause of that stop is inferred from its timing and its reason. A stalled V2 pool never reached a failed send, and an attempt can't: its record's limit of 16 share frames fits in the board's 5,760-byte send buffer however small the pool's buffer is. The fix's failed-send path is unexercised over V2. A pool that answers a new connection and then stalls with no share to send would wait until the lease ends.
- **Silent chip:** its replies were cut by that line, on a healthy chip. A chip that has really failed may behave differently, and Rust wasn't run against a silent chip or either pool here.

## Fixed by this evidence

- **Heartbeat stamp:** a heartbeat close could report 2,799 ms, which Rust's share judge would refuse as `v2_fault_device_deadline`. The stamp was taken after the timer restarted, and fixing that wasn't enough: 1 in about 10 still read 2,799 on the rerun, because a close through the link's poll counts from when the link saw the heartbeat. The reported stamp is now that same moment, and every close on this image reads 2,800 or 2,801 ms.
- **Frame read timing:** a V2 share attempt was refused with `v2_operation_deadline`, because the timer started before the idle wait, so a pool quiet for 14.8 s looked like a slow read. It now starts at a frame's first byte, as Rust's does. An observed frame now gives up after 10 s, and an observed Act Two read does too, where before only the end of authority stopped either.
- **Send and receive operations:** upstream sends from one task while another waits to receive, and they shared one open-operation slot, so a send closed a read in progress. Each direction now has its own. `test_sv2.c` holds the regression tests for both.
- **Close:** a Close that arrived while another record was still draining lost the host's final credit, so the host's Close timed out. Revoking an already closed epoch wiped the closing receipt, where Rust revokes only a current epoch. A record fully queued but still draining also counted as a partial line when something interrupted its wait, which blocked the final credit, and fixing that took the probe from 11 of 600 failures to 0. `test_writer_close.c` holds the regression tests.
- **Cooling proof:** the judge refused `attempt_normal` with `terminal_cooling_proof_missing`, because the proof passed on one reading of 45 °C and the sensor's whole degrees flickered back to 46 °C on the next. The proof now wants 3 readings in a row.
- **Heartbeat reason:** the judge refused `attempt_heartbeat` with `heartbeat_timeout_not_proven`, because the link's poll could see the lost heartbeat before the revocation timer and call it `link_closed`. Both now name it `heartbeat_timeout`, as Rust's deadline check does.
- **Telemetry priority:** the telemetry loop now runs where the Gate's cadence contract names, which turned all three phases from `passed: false` to `passed: true`.
- **Stalled pool:** a pool that stopped reading never broke the connection, so each share held the result task for the 5 s send timeout, and the lease hashed on with nothing accepted. A failed send can also leave part of a line on the wire. A lease now leaves the connection after a failed send, as Rust's source does, and runs out of attempts if the pool doesn't recover. Off a lease upstream's behaviour is unchanged.
- **Reason for lost pools:** a lease that ran out of pools reported `unsafe_observation`, which reads as a safety fault. It now reports `control_failed`, as Rust's source does.

An earlier version of this file said the owner forbade core dumps, that Close matched Rust, and that the telemetry priority should stay at 2. All three were wrong: the first had no source beyond that file, the second hid a bug in this tree, and the third gave up a check the Gate makes.

## Reference firmware under the owner's capability

On 2026-11-03 the owner chose to make a reference image. A Gate capability signs no image: the owner's Update Authority signs a board, a firmware name and version, and the SHA-256 of the Worker Serial manifest, and the Gate pins the image itself by its source commit and ELF digest. The owner's capabilities for the 205 and the 601, already signed for the Rust image and public in the Rust repository's `firmware/bitaxe/bwg/`, name `bright-builds-reference-firmware` 0.1.0, the only name the Gate's trust contract allows, and bind manifest digest `a43c2c7d61f95fc6`. This tree's `BWG_SERIAL_MANIFEST_JSON` hashes to the same digest, and both signatures verify against the owner's public trust. So the C image needs no new signature: built with `BWG_TRUST_DIR` holding that trust and those two capabilities, it is reference firmware.

On the Gamma 601, that build of `57d7be9` (`esp-miner.bin` SHA-256 starts `8f0472df47605b9c`, ELF `46c4a0b1cded501f`) held the owner's key IDs and the 601's signed capability and none of the test authority's. The Gate's admission at `eb6a770`, given only the owner's public trust and that commit and ELF, admitted the board on its first attempt and read its baseline. Given the test authority's trust instead, it refused the board at the `capability` stage. The 601 was then returned to the `f7139ad` test image.

The owner then ran the harness's `lease_stop` on the same image with their own Work Lease key, through a script that checked the key was one the image trusts and put the test image back afterwards, so no agent used the key. Admitted on the first attempt, the Start replied in 10,267 ms, the renewal 20 s later was accepted, and in 47 s of mining the board submitted 7 shares, with 7 accepted and none rejected, and every one of 27 nonces matched the expected filter. The operator stop replied in 47,568 ms with the safe stop complete at `fan_paused`, the reason `restoration_requested` and the restoration confirmed as `paused`, the 601's usual stop of tail and cooling proof. An earlier try ended at Ctrl-C 43 s into its stop, after the same Start, renewal and mining. Non-claims: one lease, through the harness and not the owner's Gate page. The 205 wasn't run. The capabilities name no commit and were signed before this tree existed, so a later manifest change needs new signatures.

## Faults at the board

On 2026-11-03, on the Gamma 601 with the `f7139ad` test image (`esp-miner.bin` SHA-256 starts `0f00cabc8b275445`) and the test authority, the owner pulled the USB cable, then the power supply, and then let the chip overheat, each during a lease, with the Gate at `eb6a770`. A private copy of `tools/bwg_gate/gate_host.ts` kept each lease renewed until its link went, then reconnected and read the board, while a second process logged the board's HTTP state once a second over Wi-Fi.

**Pulled cable.** About 30 s into a lease, the data cable came out, with the board still powered and on Wi-Fi. The board closed its gate 2,800 ms after its last valid heartbeat and began its stop 38 ms later, with the reason `heartbeat_timeout`, inside the 3,000 ms limit. Its HTTP state read `stopping` about 4 s after the pull and `paused` about 48 s later, at 5.0 W, the 601's usual stop. The cable went back in 18 s after the pull. Three reconnects timed out at Hello while the stop ran, and the fourth, 61 s after the pull, found the safe stop complete at `fan_paused` and the restoration confirmed as `connectivity_lost`.

**Power loss.** About 40 s into another lease, the power supply came out with the cable still in. The USB link went at once, as the board has no other supply, and HTTP stopped answering about a second later. In its last reading the board read `stopping`, with the chip at 81 °C against 51 °C a second before, 16.2 W against 13.5 W and the input at 5.18 V against 5.24 V. After the power returned, the board booted with reset cause `power_on`, paused with the ASIC off at 5.0 W, `mineOnBoot` 0 and no pause reason. The Gate connected on its first attempt and found generation 0, the baseline and the restoration confirmed as `reboot`.

**Real overheat.** With the owner's say-so and the owner at the board, same image and setup. The script would also stop the lease itself at 78 °C, and wasn't needed. A first try pressed on the fan, which slowed to 0 rpm with the chip at 52 °C. The board ended that lease about a second later with `unsafe_observation` and the trigger `zero_fan`, and completed its stop. On the second try the board sat under a loose cover, with the fan clear. The fan was at manual 100%, left from an earlier forced trip on this board, as "Manual fan after recovery" in `upstream-candidates.md` describes, and the chip settled near 61 °C. After the fan was set to 25% over HTTP, the chip rose from 61 to 74.5 °C in about 90 s, at about 2,920 rpm and 16 W. On the first reading above the limit, 75.25 °C, upstream's overheat check ended the lease 104 ms after the last safe sample, with `unsafe_observation`, the fact `chip_temperature` and the value 75,250 m°C, and HTTP read `stopping` in the same second. The safe stop completed at `fan_paused`, with 25 shares accepted and none rejected over 435 s, and the board came back paused at 5.0 W with `overheat_mode` 0, since a lease's overheat takes the ordered stop and not upstream's safe mode. The fan setting was then put back to manual 100%.

Non-claims: one run of each, on the 601 only. Whether the readings before the power loss were real or came from the collapsing supply isn't known, and nor is which ended the chip's work first, the stop or the power. The board's own log was lost with the power. The overheat was brought on by a slowed fan under a cover, not a failed one, and its stop's own temperatures after the trip weren't read, since the chip has no reading once its power is off. The regulator's limit wasn't reached.

**`miningActivity` during a lease.** The HTTP log showed this tree reporting `paused` all through a lease that started from a paused board, while the chip hashed at 13.7 W, because the local pause is held for when the lease ends. Rust reports `active` once a pool's work is queued. The label now reads `active` while a lease is in force and has had its first work. On the 601, a test-authority build of `0df71f3` with that change, `esp-miner.bin` SHA-256 starting `6d1e14edb355072d`, read `paused`, then `active` from 11 s, as the Start replied in 10,200 ms, then `stopping` at the operator stop and `paused` after it, with 5 shares accepted. Non-claims: one lease, and the change is uncommitted, so that image reports `-dirty`. A local pause and resume weren't rerun, though the change applies only while a lease is in force.

## The lifecycle rerun on the 601

`3aed144` replaced the controller's lifecycle flags with one state type, and the board evidence above predates it. On 2026-11-07, on the Gamma 601, a test-authority image of `247d2cd` reran the steps that drive the lease, stop, cooling and reboot-marker transitions, in one sitting, with the Gate at `93cae86` from a clean clone. The image was built from an empty build directory in a fresh worktree. It reports `v2.15.2rc0-80-g247d2cd`, not dirty. `esp-miner.bin` SHA-256 is `383ed6fb20a85224de6748ec0cb2f7b0d982b82d0b6e6f21ca85569d6d8c00e4` and ELF SHA-256 is `d674f10a54ea4be98bb777b4d2daa78a4750f843b23b5e23847f08579bc03561`. It holds the test authority's key IDs and none of the owner's. The board was matched by base-MAC digest before each ROM write, NVS was kept, and the owner's reference image of the same commit was put back afterwards.

| Step | Result |
|---|---|
| Harness | `connect`, `start_abort`, `limit_fault`, `reviews`, `replay`, `lease_stop`, `expiry`, `heartbeat_loss`, `reboot`, `operator_pause` and `mining` completed, each ending at `baseline` with restoration `confirmed`. Reasons are the same as before: `connectivity_lost` after `heartbeat_timeout` and `unsafe_observation`, `monotonic_reset`, `paused`, `lease_expired`, `reboot`. The replayed Start was `command_rejected`. A local pause during a lease reported `unsafe_observation`, as on the 205's earlier image, 5 of 5. The `mining` lease ran 313,447 ms with 15 renewals, 17 accepted and 0 rejected. Stops took 48,218 and 47,472 ms |
| The Gate's eight pages, in Chrome | All eight closed with no first failure and the same device reasons as before. Start replies took 10.27 to 10.39 s |
| `attempt_normal`, `attempt_foreground`, `attempt_heartbeat` | Ordinals 59, 60 and 61 passed the window judge. `normal` 178,329 ms active, 9 renewals, 14 accepted, 0 rejected, 67 nonces. The other two ended `heartbeat_timeout` at `fan_paused`. Each window's cooling review was saved with the budget unchanged |
| `restart` | Stage `complete`, acknowledgement matched, boot ordinal 12 to 13, software reset seen, identity matched, 0 port reopens, 7,155 ms |
| Fan stop | Duty 0 ended the lease as `zero_fan`, reason `unsafe_observation`, 1,033 ms after the last safe sample. The stop drove the fan to 100%, and settings were restored |

The three behaviours `3aed144` names:

- **Restoration:** every lease in the run ended in a confirmed restoration with its reason.
- **Reboot marker:** after a restart during a lease, the harness's next session read generation 0 and restoration `confirmed` with `reboot`, and the page's `reboot` scenario read the same. The following lease started at generation 1.
- **Stop retries:** not reached. The board log of every harness lease read `Lease stop finished ok=1`, 11 of 11, and no board log kept from this or any earlier image holds `ok=0` or "Stop did not finish". A failed stop has never happened on hardware here, so the retry states rest on the host tests alone.

Non-claims: one run of each, on the 601 only; the 205's rerun is the next section. The campaign windows, V2 and Noise, the pool and V2 faults, the guards, the core dump, `soak` and `cadence` weren't rerun, since they repeat these transitions without adding any. Both images report the same version string, so the flash's own hash check tells them apart, not `version`.

## The lifecycle rerun on the 205

On 2026-11-08, on the 205, the same test-authority image of `247d2cd` (the same `esp-miner.bin` and ELF digests as the 601's) ran the same steps in one sitting, with the Gate at `e86b3db` from a clean clone. The board was matched by base-MAC digest before each ROM write, NVS was kept, the core-dump partition read empty after the flash, and the owner's reference image of `247d2cd` was put back afterwards. The board's LCD had just been reseated. In the boots before, with it loose, the board ran its Gate link but never reached the network; this run doesn't explain that.

| Step | Result |
|---|---|
| Harness | The same eleven scenarios completed, each ending at `baseline` with restoration `confirmed`, with the same reasons as the 601: `connectivity_lost` after `heartbeat_timeout` and `unsafe_observation`, `monotonic_reset`, `paused`, `lease_expired`, `reboot`. The replayed Start was `command_rejected`, and a local pause during a lease reported `unsafe_observation`. The `mining` lease ran 312,899 ms with 15 renewals, 10 accepted and 0 rejected. Stops were observed after 19,467 and 31,568 ms |
| The Gate's eight pages, in Chrome | All eight closed with no first failure and the same device reasons as the 601. Start replies took 11.08 to 11.83 s |
| `attempt_normal`, `attempt_foreground`, `attempt_heartbeat` | Ordinals 94, 95 and 96 passed the window judge. `normal` 178,296 ms active, 9 renewals, 8 accepted, 0 rejected, 66 nonces. `foreground` ended `link_closed` and `heartbeat` ended `heartbeat_timeout`, both at `fan_paused`. Each window's cooling review was saved with the budget unchanged |
| `restart` | Stage `complete`, acknowledgement matched, boot ordinal 9 to 10, software reset seen, identity matched, 0 port reopens, 7,142 ms |
| Fan stop | Duty 0 ended the lease as `zero_fan`, reason `unsafe_observation`, 1,011 ms after the last safe sample. The stop drove the fan to 100%, and settings were restored |

Restoration and the reboot marker read as on the 601: every lease ended in a confirmed restoration with its reason, and after the restart during a lease the next session read generation 0 and `confirmed` with `reboot`. Stop retries weren't reached. Nine harness leases logged `Lease stop finished ok=1`; the `lease_stop` lease's log capture ended 1 s into its stop, before that line, and the `reboot` lease ended in the restart. No log holds `ok=0` or "Stop did not finish".

Non-claims: one run of each. The same steps as the 601 were left out. The board logs come from captured windows, not a continuous log.

## Ticket 07: the first mainnet Gate on the 601

The Gate's reference page, its services and pinned Hydra ran a complete Gate on the Gamma 601 on Bitcoin mainnet, ending in a redeemed Gate Pass. The board ran the owner's reference image of `247d2cd`, which reports `v2.15.2rc0-80-g247d2cd`, with `esp-miner.bin` SHA-256 `3ce1afa785b2c7c6e2a7f4e3ee44d5937057f8adb15d728cf1d8e1b2994d2269` and ELF SHA-256 `fcebd0f9835a68ba6f48e65d954722c5be43e84308af566578e945993184c825`, holding the owner's trust and the 601's signed capability. Nothing was flashed for these runs. Hydra was p2poolv2 0.12.0 at `8eca024` with only the Gate's Job Admission and block-submission patches, its difficulty pinned at 4096. It used the owner's existing synced mainnet node, Bitcoin Core 31.1 with `txindex`, through an SSH tunnel; the Gate pins Core 28.1, so this is a deviation. The page ran in Google Chrome 156 over Web Serial, and the Gate's own issue 07 records each run's fault and fix.

**Why three runs lost their restore.** In each, run from the owner's own Chrome window, the board stopped cleanly for `restoration_requested`, but its USB session ended about 2.3 s into the stop, logged once as `heartbeat_timeout` and twice as `session_revoked`, and the page never got the confirmation. The gate host's `restore_satisfied`, which sends the page's exact restore, passed, and so did the page in a tab kept awake by a debugger. Chrome throttles a hidden tab's timers, to one a minute after a few minutes, so the page stopped sending heartbeats during the 47 s stop, and the board's 2.8 s deadline ended the session. The Gate's ADR-0110 moved the page's clock onto a Worker and keeps the session while the page is open, hidden or not.

| Run (UTC) | Gate | Page | Result |
|---|---|---|---|
| 2026-11-08, three runs about 17:20 to 17:30 | `e6cff60` | A tab held awake by a debugger | Each restored as `challenge_satisfied` and redeemed. Resending the exact redemption request was refused with 401 `invalid_redemption`, and the redemption count stayed the same |
| 2026-11-08 18:59 | `e6cff60`'s tree with the ADR-0110 change, committed unchanged as `ddd6364` | A default-settings profile, minimized from first work to after redemption | Verified Progress reached 17,592,454,483,968 of 17,592,186,044,416 (2^44) 16 s into the lease. The board stopped in 47,991 ms with `restoration_requested` and `Lease stop finished ok=1`, and redemption was accepted at 19:00:44. No Renew came before the requirement was met |
| 2026-11-09 02:27 | `ddd6364`'s tree with the port release and Work Requirement setting, committed unchanged as `6eaa593` to `d744e55` | The same, minimized 02:28:08 to 02:30:08 | The Work Requirement was 2^45, inside the Standard policy's bounds. The lease started at 02:27:55, the Authority issued renewals at 02:28:14 and 02:28:33, and the requirement was met at 02:28:35. The board stopped in 47,862 ms, cooling proven after 32,024 ms, with `restoration_requested` and `Lease stop finished ok=1`. Redemption was accepted at 02:29:23, and Chrome let go of the port by 02:29:25 |

None of the board's logs around the two minimized runs holds `heartbeat_timeout` or `session_revoked`. With the fork at `f389ee1`, the gate host's `restore_satisfied` and `lease_stop` both passed again on the same image, with stops of 47,266 and 48,267 ms. With `0c775ea`'s acceptance client and a Gate clone at `ddd6364`, `attempt_foreground`, whose fault now dispatches `pagehide`, passed the window judge as ordinal 63, ending with `link_closed` at `fan_paused`.

Non-claims: the 601 only; the 205's run is the next section. The renewals rest on the Authority's lease sequence, since the board doesn't log them, and the lease running on to the requirement after them. Reuse of a spent pass was tried on hardware only by resending the identical request, with the same DPoP proof; a fresh proof on a spent pass is refused in the Gate's `restart_rejects_consumed_pass_and_converges_new_pass_on_one_redemption` test, not on hardware. A tab frozen by Energy Saver, a discarded tab and a campaign window with the new fault weren't run. The Core version differs from the Gate's pin.

## Ticket 07 on the 205

On 2026-11-09 the 205 ran one complete mainnet Gate, minimized, on the owner's reference image of `247d2cd` (the same digests as the 601's above), with the same Hydra, node and Chrome, and the Gate at `e86b3db`, unchanged since the 601's last run. The image went back on in the lifecycle rerun above, after a base-MAC match.

| Run (UTC) | Page | Result |
|---|---|---|
| 2026-11-09 04:08 | A default-settings profile, minimized 04:09:14 to 04:12:31 | The Work Requirement was 2^45. The lease started at 04:09:03 and the Authority issued renewals at 04:09:32, 04:09:50, 04:10:11, 04:10:32 and 04:10:51. Verified Progress reached 35,184,908,967,936 of 35,184,372,088,832 at 04:11:00, at about 440 GH/s. The board stopped in 30,080 ms, cooling proven after 13,010 ms, with `restoration_requested` and `Lease stop finished ok=1`. Redemption was accepted at 04:11:30, and Chrome let go of the port within 1 s |

The board's log over the run holds no `heartbeat_timeout` or `session_revoked`.

Non-claims: one run. Reuse of the spent pass wasn't tried on this board. The renewals rest on the Authority's lease sequence, as on the 601. The Core version differs from the Gate's pin.

## Ticket 08 on the 205: interruptions through the Gate's page

On 2026-11-09 the 205 ran the turnstile's Ticket 08 interruptions through the Gate's deployed page, on the owner's reference image of `247d2cd`, with the same Hydra, node and default-settings Chrome as Ticket 07. Each case was a new challenge at 2^45. The Gate was at `8844302` for the first sitting, which added the page's own Renew, then at `eb475f9`, the turnstile's fix for Pause, for the Pause and expiry reruns. An agent clicked the page's controls with real mouse input on the owner's authorization. Each row is checked against the Authority's rows, the board's log and its API.

| Case (UTC) | Gate | Result |
|---|---|---|
| Completion, minimized, 05:40 | `8844302` | One renewal from the page. Gate Pass issued, then the board stopped in 19,292 ms with `restoration_requested` and `ok=1`. Redeemed, and Chrome let go of the port |
| Pause 0.3 s after Start, 05:44 | `8844302` | Failed. The page offered Pause before the board's Start finished, and its command failed with `operation_active`. The board stopped with `control_failed` and `ok=1`, but the page went on showing the work running |
| Pause, then Resume, 05:46 | `8844302` | Failed. The board paused and resumed, but the page sent no renewal after Resume, so the board stopped with `lease_expired` and `ok=1`, and the page showed the work running |
| Pause and leave it, 06:05 | `8844302` | Failed as the 05:44 case did, since Pause again came before the Start finished |
| Pause as soon as offered, then Resume, 06:09 | `eb475f9` | The page hid its control until the Start finished, 11.2 s after the click. The Pause stopped the board in 19,230 ms with `restoration_requested` and `ok=1`, and the page showed it paused. After Resume the page renewed twice, the Gate Pass was issued, the board stopped in 19,524 ms with `ok=1`, and the pass was redeemed with the port let go |
| Pause and leave it, 06:12 | `eb475f9` | The Pause came 0.1 s after the board reported mining. The board stopped in 19,618 ms with `restoration_requested` and `ok=1`, and no renewal followed. The challenge expired 15 min after it was issued with no Gate Pass, and the page showed it expired but kept the port |
| Cancel during mining, 05:55 | `8844302` | The challenge went to `cancelled` with no Gate Pass. The board stopped in 19,638 ms with `restoration_requested` and `ok=1`. The page kept the port afterwards |
| Tab closed during mining, 05:56 | `8844302` | The board stopped with `heartbeat_timeout` 2,800 ms after the last heartbeat, in 19,359 ms with `ok=1`, and the port came free. No Gate Pass |
| USB dropped while powered, 05:57 | `8844302` | The board stopped with `link_closed` 2,510 ms after the last heartbeat, in 19,870 ms with `ok=1`. The page showed the work paused. No Gate Pass |
| Pool stopped during mining, 05:59 | `8844302` | The Authority stopped the session for the closed upstream about 2 s after the adapter lost the pool. The board stopped with `control_failed` in 19,804 ms with `ok=1`, the page showed the work paused and let go of the port. No Gate Pass. The pool came back, and the reboot case's lease mined through it |
| Power pulled during mining, 06:04 | `8844302` | The board came back from a power-on reset paused, with `mineOnBoot` 0 and core voltage 0. The Authority's session stopped. No Gate Pass |

No case logged a stale job, since no new tip came while a lease was mining.

Non-claims: one board and one run each. Only the Pause and expiry cases ran on `eb475f9`, so the other cases' page behaviour is that of `8844302`. Withheld, expired-context and cross-possession grants, the other board's context, `helloRecovery.discardedReplies` and an adapter replay weren't tried, and are left for the turnstile's next ticket; "Ticket 28 on both boards" below has the first three. A stale job wasn't seen.

## Ticket 28 on both boards

On 2026-11-14 the 601 and the 205 ran the turnstile's Ticket 28 through the Gate's deployed page, both on the owner's reference image of `247d2cd`, with nothing flashed. The Gate was at `59981fe` with a clean worktree, and the Work Requirement 2^45. Hydra, the node and its deviation were as in Ticket 07. The browser was a default-settings Google Chrome 157 driven over CDP: the turnstile's `scripts/gate-negatives-harness.ts` intercepted the Authority's grants in it, and the owner picked each port when Chrome asked. Each row is checked against the Authority's rows, both boards' APIs and which device Chrome held (`lsof`).

| Case (UTC) | Board | Result |
|---|---|---|
| `helloRecovery`, no lease, 23:21 | 205 | The fork's acceptance supervisor at `51e5af9`, with no signing authority, ran five interrupted status reads, each receipt `interrupted: true`. Each reconnect reused the grant and took about 1.5 s, and each reported `discardedReplies` 1, with 1 to 3 discarded records and 2,537 to 2,997 discarded bytes. An earlier run that went through the chooser, about 4 s per reconnect, reported 0 twice before its third connect failed |
| Expiry, 23:24 | 205 | Started, first work 41 s later, then Pause. The challenge expired at 23:40:40, and 90 s later the page had closed the port, with no Gate Pass request and no recorder error |
| `withheld`, 00:01 | 601 | The Start grant was withheld. The Authority ended the challenge `cancelled`, the Cancel was accepted, Verified Progress stayed 0, and no Gate Pass was requested |
| `expired_context`, 00:02 | 601 | The Start grant was held 65 s, past its context. The challenge ended `cancelled` with Verified Progress 0 and no Gate Pass request |
| `handed_over`, four tries from 23:58 to 00:39 | both | Not run. The page takes one site-wide Web Lock, `bwg-worker-serial`, with `ifAvailable`, before admission. Tab a held it, so tab b's admission failed whichever board was picked |

The audit searched every Authority request for the eight board values and found none. Only the control-session digest reached the Authority from a board. Both boards ended paused with `mineOnBoot` 0, and the 205's core voltage read 0. The 601's read 19 mV, as it did before the sitting. The three `handed_over` tries made with both boards granted each left tab a's challenge with a lease the board never received, and each ended at expiry as `challenge_expired`, and the launcher recorded lease sequence 15,049. No stale job was logged. The 205 mined for 41 s, and nothing else mined.

**Earlier tries ran on the wrong board.** Until 00:00 the Gate's site held a grant for the 205 only, so the page reused it with no chooser. The first `withheld` timed out while the 205's expiry tab held that port, and the first `expired_context` and a `withheld` rerun passed on the 205. They count as passes on the 205. After the owner granted the 601 on the Gate's site, its rows above ran with Chrome holding the 601's port only.

**The positive count.** It is the first on any firmware. That it appears only on a fast reconnect suggests a reply already written before the interrupt is still in transit when the new session starts, which the firmware's old-epoch drop (`select_control` in `bwg_writer.c`) doesn't reach. That is a guess, and nothing here tests it.

Non-claims: one run each. `handed_over` and a handed-over grant refused on the board weren't seen. The board's "contexts differ" refusal rests on the Gate's `negative-cases.json` and the C host tests. A refused Start on the board isn't directly observed, since the harness records `start_lease` as unobserved. The boards' Device Identity keys weren't among the values searched. The 205's log endpoint ends 30 s into the expiry case's stop, so that stop's `ok=1` isn't captured; the board read paused at 0 V afterwards. The 205's consent screen named the 601, because the page's disclosure lists only the 601. The Core version differs from the Gate's pin.

## Ticket 32 on both boards

On 2026-11-23, from 12:20 to 12:34 UTC, the 205 and the 601 ran the turnstile's Ticket 32 through the Gate's deployed page, both on the owner's reference image of `247d2cd`, with nothing flashed. The Gate was at `0be5ae1` with a clean worktree, and the Work Requirement 2^45. Hydra (`p2poolv2_node` 0.12.0), the node and its deviation were as in Ticket 07. The browser was Google Chrome 157 with a fresh default-settings profile, driven over CDP by the turnstile's `scripts/gate-negatives-harness.ts`, and the owner picked each port when Chrome asked. Each row is checked against the Authority's rows and the board's API and log.

| Case (UTC) | Board | Result |
|---|---|---|
| `journey`, 12:22 | 205 | The consent named "Bitaxe Ultra 205" alone, estimating 70.4 s. Every grant passed, and the audit searched 5 Renew grants. The board mined 101 s at about 490 GH/s. Verified Progress reached 35,184,908,967,936 of 35,184,372,088,832, and the Authority went `satisfied` then `pass_issued`. The redemption was answered 200. The session stopped as `challenge_satisfied`, and the board logged `Lease stop finished ok=1` after 5.0 s of cooling |
| `journey`, 12:27 | 601 | The consent named "Bitaxe Gamma 601" alone, estimating 29.3 s. Every grant passed, and 2 Renew grants were searched. The board mined 33 s, then stopped with `ok=1` after 33.0 s of cooling. Progress, states, redemption and stop reason were as for the 205 |
| `withheld`, 12:29 | 205 | The Start grant was withheld. The Authority ended the challenge `cancelled`, the Cancel was accepted, Verified Progress stayed 0, and no Gate Pass was requested. The board logged no lease |
| `expired_context`, 12:30 | 205 | The Start grant was held 65 s, past its context. The challenge ended `cancelled` with Verified Progress 0 and no Gate Pass request. The board logged no lease, and then `usb_rx_failure stage=session_revoked` as the page dropped the port |
| `handed_over`, 12:33 | both | Tab a, the 601 in the test profile, and tab b, the 205 in a profile of its own, each refused the other tab's grant before `start_lease`, and the two bindings differed. Each consent named only its tab's board. Both challenges ended `cancelled` with Verified Progress 0 and no Gate Pass request, and neither board logged a lease |

Every consent named only the connected board, with that board's duration estimate. Each run's audit searched every Authority request, and every Start and Renew grant, for the eight board values and each Device Identity fingerprint in the page's store, both boards' by the end, and found no violation. The payout address appeared only as the pool selection's `payout_destination`. Both boards ended paused with `mineOnBoot` 0, the 205's core voltage at 0 and the 601's at 17 to 19 mV, as before. No stale job was logged. The launcher's cleanup turned the Tailscale serve off, removed the Gate container, and recorded lease sequence 16,062.

**Grants were cleared before each step.** The page reuses a port when exactly one is granted, so after the 205's journey the 601's would have run on the 205. Before each later step the test profile's serial grants for the Gate's site were forgotten, so every step asked.

**Three unused challenges.** The Authority issued three challenges that never got a session or a grant, and nothing from them reached a board. Each was issued within a second of the harness's Connect click in the 205's journey, the 601's journey and `handed_over`, and the challenge each step used came 25 to 86 s later. The owner had moved the test Chrome window while its serial chooser was open, which dismissed the chooser, and then pressed Connect again. The page mints its challenge before the chooser, so each dismissed chooser left one `issued` until it expired. The negatives step, with the window left alone, has none.

Non-claims: one run each, on one image. The Device Identity is searched as the fingerprint the page stores, not the raw key. A handed-over grant was refused by the page, so the board's "contexts differ" refusal still rests on the Gate's `negative-cases.json` and the C host tests. The harness records `start_lease` as unobserved, so "no lease" rests on the board logs. The restoration's reason is the Authority's `challenge_satisfied`; the board's log names only `restoration_requested`. The launcher's own exit status wasn't observed. Criterion 11's malformed payout and invalid proposal weren't run, by the owner's choice. The Core version differs from the Gate's pin.

## Ticket 33: each job's admission

On 2026-11-26, from 01:34 to 01:37 UTC, the 601 ran one mining journey on the turnstile's Ticket 33 through the Gate's deployed page, on the owner's reference image of `247d2cd`, with nothing flashed. The Gate was at `2615ec9` with a clean worktree, and the Work Requirement 2^45. In this commit the Pool Adapter logs each job it relays to a board, and Bitcoin Core 31.1 is pinned. Hydra (`p2poolv2_node` 0.12.0, with the Job Admission patch) ran through the owner's node, Bitcoin Core 31.1, now the Gate's pin, so the version deviation of earlier mainnet runs is gone. Hydra started fresh at 01:33 and wasn't restarted before the join. The browser was Google Chrome 158 with a fresh default-settings profile, driven over CDP by the turnstile's `scripts/gate-negatives-harness.ts` with `--cases journey`. The owner picked the 601 when Chrome asked.

| Check | Result |
|---|---|
| The journey | The consent named "Bitaxe Gamma 601" alone, estimating 29.3 s. Every grant passed, and 2 Renew grants were searched. Verified Progress reached 35,184,908,967,936 of 35,184,372,088,832, and the Authority went `satisfied` then `pass_issued` at 01:36:13. The redemption was answered 200 at 01:37:01. The board logged `Lease active`, began its stop 44.3 s later, and logged `Lease stop finished ok=1` after 32,002 ms of cooling. It refused 2 jobs after revocation. The session stopped as `challenge_satisfied` |
| The join | The turnstile's `scripts/job-admission-evidence.ts` joined the Pool Adapter's log with Hydra's. 6 jobs were relayed to the board, and each had an accepted Job Admission (`Job admission completed`). None failed admission, no relayed job went unadmitted, and every admitted job was relayed. The relays ran from 01:35:28.6 to 01:36:15.2, inside the journey: the last came 2 s after the Gate Pass was issued, before the redemption. The script exited 0 |

The audit searched every Authority request, and every Start and Renew grant, for the eight board values and the tab's Device Identity fingerprint, and found no violation. The board ended paused with `mineOnBoot` 0 and its core voltage at 19 mV, as before. No stale job was logged. The launcher exited 0, its cleanup turned the Tailscale serve off and removed the Gate container, and it recorded lease sequence 17,065.

Non-claims:
- **Membership, not order.** Hydra logs an admission after it writes the job, so the two logs' times can't show which came first. That admission comes before release is a property of the patch, shown by its tests and the Gate's regtest runner.
- **A credited share isn't joined.** The proxy credits only jobs it holds, and it holds only jobs it relayed. It refuses any other submit without forwarding it, as the Gate's `stratum_v1_proxy` tests show.
- **The board's clock is its uptime.** The relay times can't be placed against the board's lease start or stop, only against the Gate's own logs. That the 2 jobs the board refused were the last 2 relayed is likely, but not shown.
- **One board, one journey, one image.** The harness records `start_lease` as unobserved, so the lease rests on the board's log.

## Ticket 34: a spent Gate Pass

On 2026-11-26, from 03:39 to 03:42 UTC, the 601 ran one mining journey on the turnstile's Ticket 34 through the Gate's deployed page, on the owner's reference image of `247d2cd`, with nothing flashed. The Gate was at `b8025c9` with a clean worktree, and the Work Requirement 2^45. Hydra, the node (Bitcoin Core 31.1, the Gate's pin) and the browser (Google Chrome 158, a fresh default-settings profile, driven by `scripts/gate-negatives-harness.ts` with `--cases journey`) were as in Ticket 33. The owner picked the 601 when Chrome asked.

After the page's own redemption, the harness retried the spent pass as its claimant could, from that page and with its Claimant key. It looked the pass up again from the Authority with a fresh Issuance Proof, then redeemed it again with a fresh DPoP proof. Both were signed inside the page by the page's own transport code.

| Check | Result |
|---|---|
| The journey | The consent named "Bitaxe Gamma 601" alone, estimating 29.3 s. Every grant passed, and a Renew grant was searched. Verified Progress reached 35,184,908,967,936 of 35,184,372,088,832, and the Authority went `satisfied` then `pass_issued` at 03:40:26. The page's redemption was answered 200. The board logged `Lease active`, began its stop 19.1 s later, and logged `Lease stop finished ok=1` after 32,013 ms of cooling. The session stopped as `challenge_satisfied` |
| The refresh | The second lookup returned the identical pass, not a new or extended one |
| The reuse | The retry was answered 401 `invalid_redemption`. The Relying Service logged `Protected Action succeeded` once, at 03:41:14.25, and `Redemption request rejected error=Gate Pass was already consumed` once, 0.17 s later. That was 48 s into the pass's two-minute life, so the refusal was for the spend, not for expiry |
| Job admission | As in Ticket 33: 4 jobs relayed and 4 admitted, with none failed or unadmitted |

The audit searched every Authority request, and every Start and Renew grant, for the eight board values and the tab's Device Identity fingerprint, and found no violation. The board ended paused with `mineOnBoot` 0 and its core voltage at 19 mV. No stale job was logged. The launcher exited 0, its cleanup turned the Tailscale serve off and removed the Gate container, and it recorded lease sequence 18,067.

Non-claims:
- **The retry is the claimant's own**, from the same page with the same key. A pass taken to another device is stopped by its key binding, shown by the Gate's Rust test `copied_gate_pass_rejects_wrong_claimant_key`, not this run.
- **The retry came before expiry.** A retry after expiry would be refused for expiry, shown by `redemption_rejects_expired_gate_pass`.
- **Execution after a Relying Service restart** stays the Gate's Rust test, `restart_rejects_consumed_pass_and_converges_new_pass_on_one_redemption`.
- **The Redemption Record is seen through the service's log**, one `redemption_id` succeeding once, not by reading its tables.
- **One board, one journey, one image.** The lease rests on the board's log, as in Ticket 33.

## Ticket 15: onboarding on the 601

On 2026-11-15 the turnstile's onboarding sitting page installed and rolled back the owner's signed C packages on the Gamma 601 over Web Serial and the ESP32-S3 ROM, apart from any Gate. The page ran the production `bitaxeUsbOnboardingAction` in Google Chrome 157, from a profile that held the 601's serial grant. An agent drove it over CDP, and the owner chose Keep or Roll back for each install. Every ROM session was admitted only after the browser read the 601's base MAC and matched the owner's registry digest. Before every esptool write, and every restore from the pre-install backup, esptool made the same check. Each run's state, device step times and outcomes, and the turnstile's Ticket 15 record are checked against an HTTP poll of the board's version. The packages were signed by the owner's Update Authority key, the one in the image's trust, and admitted against the owner's public trust before use. Both report 0.1.0:

| Package | Image | ELF | Bootloader and table |
|---|---|---|---|
| Ticket 05, `51e5af9` (`v2.15.2rc0-87-g51e5af9`) | `b8104b945f195032d98c87c1e7718b2a12723541e5b5b55796fb55163e4a02f9` | `dc8b8319c1f5fcda389eb25242b32a7c433e358556ac5007a3c631234f1a92b8` | `8b9f8b046a30fc2d132760e995991707dd208ce35c9a939983b7fe076661d52d`, `1b83e93c29e6244fbfc04a717fd85f6aaf286302fea765f5e732235ebd3007f2` |
| Ticket 15, `57b0841` (`v2.15.2rc0-88-g57b0841`) | `bfc7990daf54f5df7828271f98dd05ce6cb8f7b326bf05a7a5908d88027ea673` | `8b4fc68a2485aa950cebbfadf9e0f37a07d3a51f6abb50158e9d0d1db2f83ba9` | The same as `51e5af9`'s; `57b0841`'s own bootloader differs only in its build timestamp and checksum |

The starting images were the owner's `247d2cd` (digests as in Ticket 07) and upstream's v2.15.4 factory image for the 601, SHA-256 `d6307ce762d3fad529b705ad9c3b8fae96b66bd35125585b006f132c9de10184`, written by esptool everywhere but `nvs`, so the board kept its settings and Device Identity. No run made a Migration Backup, and the page's bundle has no network call, so one could only have been saved locally. The page is turnstile `0ce3b9f` for the first install attempt, with uncommitted changes for attempts 2 and 3 that were committed afterwards as `73b349b`, and `70dc172` from the stock install on. Times are the page's per-step measurements.

| Case | Result |
|---|---|
| `51e5af9` from `247d2cd`, attempts 1 and 2 | Failed after the image write: every post-reboot inspection failed, since onboarding's parser took the signed capability envelope for the semantic capabilities and refused its extra fields. Attempt 1 timed out at 180 s and the page rolled back by itself; in attempt 2 Chrome crashed in the reconnect loop. Fixed in `73b349b`, with a test that failed before it |
| `51e5af9` from `247d2cd`, attempt 3 | Inspection 1.62 s (from flash, after `247d2cd` refused `onboarding_inspect` over Worker Serial), the settings read 1.15 s, the image, C bootloader and table 36.5 s, back with a fresh Hello and possession in 10.2 s, inspection 0.32 s and verification 0.33 s over Worker Serial: `ready` on `ota_0`, the settings categories matching for all, network and pool. Rolled back in 9.2 s, back in 10.1 s, inspection 1.42 s and verification 1.44 s from flash: `247d2cd` in the factory slot. The C bootloader stayed, as ADR-0112 intends |
| `51e5af9` from stock | Inspection from flash 4.28 s (`esp-miner` 2.15.4, settings `upgrade_required`), the settings read 1.15 s, the write 36.6 s, back in 10.2 s, inspection 0.30 s and verification 0.31 s: `ready` on `ota_0`, categories matching. Rolled back in 9.1 s; inspection 1.44 s and verification 1.41 s from flash: stock in the factory slot, and HTTP showed `v2.15.4` mining |
| An unknown partition table | Upstream's 2023 table (`199c151`, 1 MiB slots) at `0x8000`, with nothing else changed. Refused in inspection twice, in 3.68 s and 3.58 s, before Install was offered. Across the second refusal the whole 16 MiB read back identical, with no app able to run between the reads |
| `57b0841` over `51e5af9` | `51e5af9` from `247d2cd` as above, kept. Then inspection over Worker Serial 0.43 s (`ready`, settings `compatible`), the settings read 1.14 s, the write 35.6 s, back in 10.2 s, inspection 0.33 s and verification 0.35 s: `ready` on `ota_1`, categories matching, and HTTP showed `57b0841`. Rolled back in 9.2 s, back in 10.2 s, inspection 0.32 s and verification 0.33 s over Worker Serial: `51e5af9` on `ota_0`, categories matching |
| A failed startup check | `bwg_worker/device_seed` was zeroed in place in `nvs`, with its CRCs fixed. From `247d2cd` the sitting stopped in inspection, since `247d2cd` lost its link too and read as stock with a non-release version. From stock: the write 36.7 s; HTTP showed `51e5af9` at 20:44:58 UTC, then `v2.15.4` at 20:46:58, before the page acted; the page's reboot step failed at 183 s with no Hello. Onboarding rolled back by itself in 9.4 s, back in 10.1 s, inspection 1.48 s and verification 1.48 s from flash: stock in the factory slot, categories matching the restored copy |

After each case the 601 went back to `247d2cd` from its pre-install backup, written and verified by esptool, and it ends there, paused, `mineOnBoot` 0. A real boot reached a bootable Worker Serial session in about 10.2 s after the reset each time, far inside the startup check's 120 s. The 205 wasn't touched.

**Chrome's crash.** In attempt 2, Chrome 157 stopped with `EXC_BREAKPOINT` on its IO thread, a browser assertion with no script frames, about 40 s after the C image booted, while the page was reconnecting. The fix removed that loop, and no later sitting crashed, so the cause isn't known.

Non-claims: one board, and one run of each case except the refused table. Both packages report 0.1.0, so "newer" means the later commit, and onboarding compares no versions. Whether the update rewrote the bootloader isn't observable, since the bytes were equal. The failed check's fault was staged, from stock and not from a reference image, and its bootloader rollback is inferred from HTTP and timing, since the page held the serial port. Whether `51e5af9` changed `nvs` before failing wasn't observed, so the restore rests on the categories matching. Another board's MAC is refused only against a fake esptool-js. Every board started with its own identity in `nvs`; a board from the field that creates one on first boot wasn't run.

## The upstream merge on the 205

On 2026-11-27 the 205 ran the whole hardware campaign on `393f1714`, `master` after the merge of upstream's `3a531c1` (`docs/project/upstream-merge-3a531c1.md`), built with ESP-IDF 6.0.3 from a fresh worktree with the test authority's trust and flashed after a base-MAC match. It took 2 h 50 min. The 601 wasn't on USB, because the test Chrome profile is granted both boards' ports and would have asked which to open.

| Check | Result on `393f1714` |
|---|---|
| Harness, 11 scenarios | Each ended in its baseline or confirmed outcome. Start replies about 11.2 s. `lease_stop` stopped in 19,670 ms, and mining took 14 accepted and 0 rejected, stopping in 32.9 s, where the last run took 52.6 s |
| Close probe, restoration pages | Passed, apart from one `reboot` whose restart request went unanswered for about 60 s during a lease. Three reruns of `reboot` passed |
| Acceptance | Passed: diagnostic, foreground, heartbeat, soak and cadence, with 0 telemetry frames dropped, and the core-dump self-test `ready` then `complete`. The first `attempt_normal` was refused `local_input_invalid` 1.9 s into the run, before the page could read its supervisor's input, and the next passed |
| V2 | Noise, its cancel, wrong authority (`authority_verified/authentication/wrong_authority`), channel and pages passed, and the share page submitted and acknowledged 4. The first plain Noise run failed `fixture_not_ready` before it reached the board, because the host tool handed the fixture an attempt id that began with a hyphen, and its rerun passed. The V2 share passed through the harness and the page |
| Crash-loop guard | Three interrupt-watchdog resets paused the board `crash_loop` at 0 mV. A lease from the hold started in 11.1 s, resume cleared the streak, and one more reset didn't pause |
| Restart guard | Never held. The test pool sends no work, and upstream now clears `pools_unavailable` only on work, so the ASIC was powered once, at 38 s, and never cycled. The property held, but the guard's hold wasn't exercised |
| Fan stop | `zero_fan` ended the lease `unsafe_observation` after 11,871 ms, and the settings were restored |
| Pools lost once, lost, unanswered | Reconnected and renewed 15 times; `control_failed` with a 19.2 s stop; `control_failed` within about 6 s of the fault with a 19.6 s stop |
| Pool stops reading and sending | **Regressed**, three times out of three: the lease ran its 313 s with no work after the fault, ending `restoration_requested`. Before the merge it ended `control_failed` about 100 s after the fault |
| V2 fixture killed or stopped | `control_failed` in both |
| Silent and quiet pool Starts | Both refused "Lease did not reach work within 25000 ms", and the board ended paused with its core off |

**The stall.** Diagnostic images with the pool logs left on (`3755c094` plus that change, not committed) showed the cause. This board's shares now come about 0.8 a second, not 6, since #2036 removed the difficulty controller, and #2086 and #2101 enlarged the TCP buffers. So the first failed send, which leaves the stalled connection, came 120 to 227 s after the fault. The fixture accepts the next connection and never answers it. Upstream's read loop waits out each 5 s timeout and reads again, and #2009's dropping of stale shares means nothing is sent that could fail. The abort also ended the session cleanly, so it never counted toward the three failures that mark the pools unavailable. Before the merge, stale shares on each new connection failed within about 25 s and hid both.

**The fix, `1c398328` on `fix/lease-silent-pool`.** During a lease, a V1 connection that answers no share for 30 s, or brings no work within the Start's 25 s, is left, and a lease's session that brought no work counts as failed. The rules are `bwg_pool_session_overdue`, `bwg_pool_session_failed` and the answer watch in `proto/bwg_mining_rules.c`, with host tests. On the 205 that image ran the campaign's pool, V2 fault, Start and final steps:

| Check | Result on `1c398328` |
|---|---|
| Pool stops reading and sending, twice | The board left the stalled connection 30 s after the fault, then three connections without work, and the lease ended `control_failed` about 110 s after the fault, with stops of 29,959 ms and 29,543 ms |
| Lost once, lost | As on `393f1714`: 208 shares accepted after the reconnect; `control_failed` with a 19,460 ms stop |
| Unanswered | `control_failed` on the rerun, closing 4.4 s after the board's last share. The first run's reconnect, 0.1 s after the fault, reached the test pool's listener before it closed, and that lease mined on to its end. The test pool closes its listener after dropping the connection, so this is its race, not the board's |
| V2 fixture killed or stopped | `control_failed` in both |
| Silent and quiet pool Starts | As on `393f1714` |

The board ended paused on `1c398328`, with `mineOnBoot` 0, its core off, the pools configured and Wi-Fi up.

Non-claims:
- **Only the 205**, one BM1366 board, against test pools and fixtures. The 601 ran `be7c0895`, which holds the fix, in the next section.
- **The fix's image ran only the steps above.** The harness, acceptance, V2 noise and shares, the guards and the fan stop ran on `393f1714` alone.
- **No real pool was stalled**, and the 30 s answer limit wasn't tried against a slow but healthy pool.
- **V2 has no answer limit**, since its pools may acknowledge shares in batches. A frozen V2 fixture still ends on the record's 16-frame limit, as before.
- **Off a lease nothing changed**: upstream's board still keeps a pool that accepts and never answers.
- **Not run:** the restart guard's hold, the certificate-date refusal (host tests only), the startup mark-valid check on a fresh image, and the ASIC difficulty after a stop and restart.
- **The unanswered `reboot` and the first `local_input_invalid`** happened once each and weren't explained.

## The upstream merge on the 601

From 21:02 on 2026-11-27 to 00:01 the next day, the 601 ran the whole campaign on `be7c0895`, `master` with the stall fix (`1c398328`) and its record, built as for the 205 and flashed after a base-MAC match. It took 2 h 58 min, with the 205 off USB.

| Check | Result |
|---|---|
| Harness, 11 scenarios | Each ended at baseline, restoration `confirmed` or, for `connect`, not required. Start replies 10.3 to 10.5 s. `lease_stop` stopped in 47,971 ms, and mining took 20 accepted and 0 rejected, stopping in 47,471 ms |
| Close probe | 600 rounds, 0 failures |
| Restoration pages | 0 failures, `reboot` among them |
| Acceptance | All 7 plans passed, with 0 telemetry frames dropped in the cadence plan and the core-dump self-test `ready` then `complete` |
| V2 | Noise accepted, cancel cancelled, wrong authority rejected `authority_verified/authentication/wrong_authority`, and channel and share accepted, through the harness and the pages. The harness share submitted and acknowledged 3, the page's 2 |
| Crash-loop guard | Three interrupt-watchdog resets paused the board `crash_loop` at 19 mV. A lease from the hold started in 10.3 s and stopped in 48,126 ms, resume restored hashing, the streak cleared, and one more reset didn't pause. The guard check passed |
| Restart guard | Never held: 159 connections in 1,319 s and the ASIC powered once, as on the 205 |
| Fan stop | `zero_fan` ended the lease `unsafe_observation` after 12,856 ms |
| Pool lost once | Reconnected, and 193 shares were accepted after the fault |
| Pool lost, unanswered | `control_failed` in both, with stops of 47,775 and 47,901 ms |
| Pool stops reading and sending, twice | The board left the stalled connection 31 s after the fault, then three connections without work, and the lease ended `control_failed` about 110 s after the fault. Stops 47,652 and 47,699 ms |
| V2 fixture killed or stopped | `control_failed` in both, with stops of 48,011 and 48,627 ms |
| Silent and quiet pool Starts | Both refused "Lease did not reach work within 25000 ms", and the board ended paused |

The board ended paused on `be7c0895`, with `mineOnBoot` 0, its core at 19 mV, the pools configured and Wi-Fi up. This board's stops run about 48 s, against the 205's 20 to 33 s, as in earlier runs.

Non-claims:
- **One BM1370 board**, against test pools and fixtures. No real pool was stalled, and the 30 s answer limit wasn't tried against a slow but healthy pool.
- **The restart guard's hold wasn't exercised**, on either board.
- **Not run:** the certificate-date refusal (host tests only), the startup mark-valid check on a fresh image, and the ASIC difficulty after a stop and restart.
- **Off a lease nothing changed**, and V2 has no answer limit, as for the 205.

## The restart guard's hold on the 205

On 2026-11-28 the 205 ran the restart guard to its hold on `1c398328`, the image its pool steps left on it (`esp-miner.bin` SHA-256 `99387d46ffc28d98d2998e19d673153b48361d850a85332f849268af20a350b8`), whose firmware source is `master`'s at `2b46cbd0`. It took 19 min 35 s, with the 601 on USB beside it.

The earlier test pool sent no work, so after the merge it could cost the board one run and no more. This one gives work to the first connection after 15 s without any, drops that session 40 s later, and answers every other connection once, without work, before closing it. Both of the board's pools pointed at it, so each cycle was a real run that then lost its pools.

| Check | Result on `1c398328` |
|---|---|
| Five failed runs | The board's log counted them at 90, 186, 313, 499 and 836 s of uptime. The first four hashed on the pool's work for about 38 s each, and the core went off about 17 s after both pools were lost, the length of upstream's frequency ramp down. The pool took 145 shares in all |
| Backoff | The next run started 30.7, 61.0, 120.7 and 240.2 s after the first four failures, with no connection in between |
| Hold | The fifth failure read `pauseReason` `restart_guard`, `miningPaused` true and the core off, with "holding until resumed" in the log, after 38 connections, 6 of them with work. None came in the next 150 s |
| Lease from the hold | Started in 11,187 ms, renewed once and stopped in 19,617 ms, with restoration `confirmed`. The pause returned about 16 s after the stop, with the same reason |
| Resume | With the board's own pools restored, a resume cleared the reason and hashing returned in about 12 s |

The fifth run held two work sessions. The fallback pool's task connected first and took the work, and the primary's next probe, 30 s later, came after a quiet spell by the test pool's rule and took work too. The board switched back to the primary, as upstream does, hashed for about 69 s, and the run still counted once.

The board ended paused on `1c398328`, with `mineOnBoot` 0, its core off, its pools as they were before the run apart from the masked password, which the API doesn't show, and Wi-Fi up.

Non-claims:
- **Only the 205**, one BM1366 board, once. The 601 reached the hold later that day, in the next section.
- **A test pool, over V1, off a lease.** Its work is one fixed job that no chain would accept, it answers every share without checking it, and it drops sessions on a timer. No real pool failed here.
- **Not run on this merge:** the ten minutes of hashing that clears the count, and failed starts on a silent chip.
- **Times** come from the board's own log, read once at the hold, and from a 2 s poll after it. The count still lives in RAM, so a reboot starts it over.

## The restart guard's hold on the 601

On 2026-11-28 the 601 ran the same test on `be7c0895`, the image its campaign left on it (`esp-miner.bin` SHA-256 `102c7c69549be0a89032078e9c4372ffc069a32428a6bdb4cd08e45d88178975`), whose firmware source is `master`'s at `8694061b`. It took 19 min 59 s, against the test pool described above, with both boards on USB.

| Check | Result on `be7c0895` |
|---|---|
| Five failed runs | The board's log counted them at 89, 184, 339, 524 and 829 s of uptime. Four hashed on the pool's work for about 39 s each and the third for about 69 s, and the core went off about 15.5 s after both pools were lost. The pool took 125 shares in all |
| Backoff | The board's next pool line came 30.2, 60.1, 120.3 and 240.9 s after the first four failures, and the test pool saw no connection in between |
| Hold | The fifth failure read `pauseReason` `restart_guard`, `miningPaused` true and the core off, with "holding until resumed" in the log, after 37 connections, 6 of them with work. None came in the next 150 s |
| Lease from the hold | Started in 10,390 ms, renewed once and stopped in 47,419 ms, this board's usual stop, with restoration `confirmed`. The pause returned about 16 s after the lease ended, with the same reason |
| Resume | With the board's own pools restored, a resume cleared the reason within about 2 s and hashing returned in about 10 s |

The third run held the two work sessions here, where the 205's fifth did, for the same cause: the fallback took the work and the primary's probe 30 s later took work too. It still counted once.

The board ended paused on `be7c0895`, with `mineOnBoot` 0, its core at 19 mV, its pools as they were before the run apart from the masked password, and Wi-Fi up.

Non-claims:
- **One BM1370 board, once**, with the same test pool and the same limits as the 205's run: V1, off a lease, one fixed job, shares unchecked, sessions dropped on a timer.
- **Not run on this merge, on either board:** the ten minutes of hashing that clears the count, and failed starts on a silent chip.
- **Times** come from the board's own log, saved at the hold and after the resume, and from a 2 s poll. One poll just after the resume read the old reason beside `active`, and the next, 2 s later, read it cleared.

## The merge of upstream's `5878ab9f` on the 205

From 22:47 on 2026-12-10 to 01:33 the next day, the 205 ran the whole hardware campaign on `693fc3c3`, the tip of `sync-upstream-20261207`, which merges upstream's `5878ab9f` (`docs/project/upstream-merge-5878ab9f.md`). The image was built with ESP-IDF 6.0.3 from a fresh worktree with the test authority's trust (`esp-miner.bin` SHA-256 `964334e347fd22e5dd45af4636656f7112da1b2ce38468b78b43561c0e29ab09`) and flashed after a base-MAC match. It took 2 h 46 min, with the 601 off USB. The restart-guard step now runs the test that reaches the hold.

| Check | Result on `693fc3c3` |
|---|---|
| Harness, 11 scenarios | Each ended at baseline, restoration `confirmed` or, for `connect`, not required. Start replies 11.1 to 11.4 s. `lease_stop` stopped in 19,969 ms, and mining took 17 accepted and 0 rejected, stopping in 30,566 ms |
| Close probe | 600 rounds, 0 failures |
| Restoration pages | 0 failures, `reboot` among them |
| Acceptance | All 13 plans ended with 0 failures: the normal attempt twice, diagnostic, foreground, heartbeat, the 600 s soak and cadence passed, with 0 telemetry frames dropped, and the core-dump self-test ended `complete`. Its dump was read back afterwards, naming the self-test's own abort |
| V2 | Wrong authority rejected `authority_verified/authentication/wrong_authority`, cancel cancelled, and channel accepted, through the harness. The pages' Noise, channel and share were accepted. The harness share submitted and acknowledged 3, the page's 1. The first plain Noise run failed `fixture_not_ready` before it reached the board, as in the last campaign and for the same reason, an attempt id that began with a hyphen, and its rerun was accepted |
| Crash-loop guard | Three interrupt-watchdog resets paused the board `crash_loop` at 0 mV. A lease from the hold started in 11.1 s and stopped in 19,622 ms, resume restored hashing, the streak cleared, and one more reset didn't pause. The guard check passed |
| Restart guard | Held. The board's log counted five failed runs at 89, 185, 311, 497 and 804 s of uptime, each hashing for about 38 s, with the core off about 17 s after both pools were lost. Its next pool line came 30.3, 60.6, 120.1 and 240.6 s after the first four. The fifth read `pauseReason` `restart_guard` with the core off after 35 connections, 5 of them with work, and none came in the next 150 s. A lease from the hold started in 11,179 ms and stopped in 19,970 ms, the pause returned after it, and a resume with the board's own pools brought hashing back in about 12 s |
| Fan stop | `zero_fan` ended the lease `unsafe_observation` after 11,847 ms, and the settings were restored |
| Pool lost once | Reconnected, renewed 15 times, and 224 shares were accepted after the fault |
| Pool lost, unanswered | `control_failed` in both, within about 6 s of the fault, with stops of 19,670 and 20,109 ms |
| Pool stops reading and sending, twice | The board left the stalled connection 32 and 31 s after the fault, then three connections without work, and the lease ended `control_failed` about 112 s after the fault. Stops 26,347 and 26,799 ms |
| V2 fixture killed | `control_failed` as the fixture died, with a 19,168 ms stop |
| V2 fixture stopped | In the run the lease ended `lease_expired`, not `control_failed`: the attempt reached its 180 s limit having sent 15 shares, short of the count that ends it. Stop 26,685 ms. A rerun ended `control_failed` 137 s into the lease, closing as it sent its last share, with a 23,588 ms stop |
| Silent and quiet pool Starts | Both refused "Lease did not reach work within 25000 ms", with the chip ready and no work received, and the board ended paused with its core off |

A frozen V2 fixture has two ways to end, both the record's own: its 16 shares filling (`BWG_V2_MAX_SHARES`) or 180 s passing (`BWG_V2_SHARE_LIMIT_MS`). This board sends the fixture a share about every 9 s, so which comes first varies by run. The three runs before this merge closed on their last share 127 to 172 s into the lease, so the 180 s limit was never far off.

Upstream's new stop on 3 s without a temperature reading (#2058) never fired: the 40 board logs the run saved, holding 26 lease starts, have no "sensor not responding" line and no lease ended on a hardware fault.

The board ended paused on `693fc3c3`, with `mineOnBoot` 0, its core off, the pools matching the saved copy and Wi-Fi up.

**A correction.** The section on the `3a531c1` merge on the 205 said twice that the unanswered pool's lease ended "about 37 s after the fault". That figure subtracted the test's clock from the board's uptime. The board's log closed those leases 6.5 and 4.4 s after its last share, and the test's poll saw the first stopping within 6 s of the fault, as it saw this one. Those two lines now say so.

Non-claims:
- **Only the 205**, one BM1366 board, once, against test pools and fixtures. No real pool was stalled.
- **The unanswered fault wasn't produced as named.** The test host answered its own probe after the listener closed, as on this host before, so this shows a refused reconnect, not one that times out.
- **The restart guard's hold** used the test pool described above: V1, off a lease, one fixed job, shares unchecked, sessions dropped on a timer. The ten minutes of hashing that clears the count and failed starts on a silent chip weren't run.
- **Not run, from the merge note's list of new cases:** a V2 lease soon after boot, an OTA during a lease, a lease through a gap in temperature readings, and the Gate's limits on a board whose version name differs from its model.
- **Not run:** the certificate-date refusal (host tests only), the startup mark-valid check on a fresh image, and the ASIC difficulty after a stop and restart.

## The merge of upstream's `5878ab9f` on the 601

From 19:28 to 22:24 on 2026-12-18, the 601 ran the same campaign on the same image of `693fc3c3` (`esp-miner.bin` SHA-256 `964334e347fd22e5dd45af4636656f7112da1b2ce38468b78b43561c0e29ab09`), flashed after a base-MAC match over `be7c0895`. It took 2 h 56 min, with the 205 off USB. Every step passed on its first run, so nothing was rerun.

| Check | Result on `693fc3c3` |
|---|---|
| Harness, 11 scenarios | Each ended at baseline, restoration `confirmed` or, for `connect`, not required. Start replies 10.3 to 10.4 s. `lease_stop` stopped in 47,267 ms, and mining took 20 accepted and 0 rejected, stopping in 48,022 ms |
| Close probe | 600 rounds, 0 failures |
| Restoration pages | 0 failures, `reboot` among them |
| Acceptance | All 13 plans ended with 0 failures: the normal attempt twice, diagnostic, foreground, heartbeat, the 600 s soak and cadence passed, with 0 telemetry frames dropped, and the core-dump self-test ended `complete`. Its dump was read back afterwards, naming the self-test's own abort |
| V2 | Plain Noise accepted, wrong authority rejected `authority_verified/authentication/wrong_authority`, cancel cancelled, and channel accepted, through the harness. The pages' Noise, channel and share were accepted. The harness share submitted and acknowledged 1, as did the page's |
| Crash-loop guard | Three interrupt-watchdog resets paused the board `crash_loop` at 19 mV. A lease from the hold started in 10.3 s and stopped in 48,969 ms, resume restored hashing, the streak cleared, and one more reset didn't pause. The guard check passed |
| Restart guard | Held. The board's log counted five failed runs at 88, 183, 308, 493 and 798 s of uptime, each hashing for about 38 s, with the core off about 16 s after both pools were lost. Its next pool line came 30.0, 60.7, 120.1 and 240.6 s after the first four. The fifth read `pauseReason` `restart_guard` with the core off after 35 connections, 5 of them with work, and none came in the next 150 s. A lease from the hold started in 10,439 ms and stopped in 48,171 ms, the pause returned after it, and a resume with the board's own pools brought hashing back within about 13 s |
| Fan stop | `zero_fan` ended the lease `unsafe_observation` after 13,025 ms, and the settings were restored |
| Pool lost once | Reconnected, renewed 15 times, and 197 shares were accepted after the fault |
| Pool lost, unanswered | `control_failed` in both, within about 5 s of the fault, with stops of 47,500 and 47,520 ms |
| Pool stops reading and sending, twice | The board left the stalled connection 30.5 s after the fault both times, then three connections without work, and the lease ended `control_failed` about 110 s after the fault. Stops 48,144 and 47,666 ms |
| V2 fixture killed | `control_failed` as the fixture died, with a 47,928 ms stop |
| V2 fixture stopped | `control_failed` 77 s into the lease, closing as it sent its last share, with a 47,899 ms stop |
| Silent and quiet pool Starts | Both refused "Lease did not reach work within 25000 ms", with the chip ready and no work received, and the board ended paused with its core at 19 mV |

The frozen V2 fixture didn't come near the 180 s limit that the 205's run reached: this board filled the record's 16 shares 77 s into the lease.

Upstream's stop on 3 s without a temperature reading (#2058) never fired here either: the 37 board logs the run saved, holding 24 lease starts, have no "sensor not responding" line and no lease ended on a hardware fault.

The board ended paused on `693fc3c3`, with `mineOnBoot` 0, its core at 19 mV, the pools matching the saved copy and Wi-Fi up.

Non-claims:
- **Only the 601**, one BM1370 board, once, against test pools and fixtures. No real pool was stalled.
- **The unanswered fault wasn't produced as named.** The test host answered its own probe after the listener closed, as on the 205, so this shows a refused reconnect, not one that times out.
- **The restart guard's hold** used the same test pool as the 205's: V1, off a lease, one fixed job, shares unchecked, sessions dropped on a timer. The ten minutes of hashing that clears the count and failed starts on a silent chip weren't run.
- **Not run, from the merge note's list of new cases:** a V2 lease soon after boot, an OTA during a lease, a lease through a gap in temperature readings, and the Gate's limits on a board whose version name differs from its model.
- **Not run:** the certificate-date refusal (host tests only), the startup mark-valid check on a fresh image, and the ASIC difficulty after a stop and restart.

## The merge of upstream's `9024420a` on the 601

From 13:33 to 16:30 on 2026-12-19, the 601 ran the whole hardware campaign on `a01c3e56`, the tip of `sync-upstream-20261219`, which merges upstream's `9024420a` (`docs/project/upstream-merge-9024420a.md`). This is the first image built with ESP-IDF 6.1 to run on a board: built from a fresh worktree with the test authority's trust (`esp-miner.bin` SHA-256 `b18a9a66975be7a92838917c9b34e522affc1dd9424c48ef7cdb7a78cb9e3f8a`) and flashed after a base-MAC match over `693fc3c3`. The flash wrote the partition table and the app, so the board kept the bootloader it had. It took 2 h 57 min, with the 205 off USB. Every step ended with exit 0, but two V2 cases inside the Noise step never reached the board, and both passed when rerun at 16:32.

| Check | Result on `a01c3e56` |
|---|---|
| Harness, 11 scenarios | Each ended at baseline, restoration `confirmed` or, for `connect`, not required. Start replies 10.3 to 10.5 s. `lease_stop` stopped in 47,225 ms, and mining took 12 accepted and 0 rejected, stopping in 49,069 ms |
| Close probe | 600 rounds, 0 failures |
| Restoration pages | 0 failures across 8 scenarios, `reboot` among them |
| Acceptance | All 13 plans ended with 0 failures: the normal attempt twice, diagnostic, foreground, heartbeat, the 600 s soak and cadence passed, with 0 telemetry frames dropped, and the core-dump self-test ended `complete` after a panic reset. Its dump, 55,136 bytes, was read back afterwards and decoded, naming the self-test's own abort |
| V2 | Plain Noise accepted, wrong authority rejected `authority_verified/authentication/wrong_authority`, and channel accepted, through the harness. The pages' channel and share were accepted. The harness share submitted and acknowledged 1, as did the page's. Cancel and the page's Noise didn't start in the run, for the host tool's reason below. Rerun, cancel ended `cancelled` with `cleanup/authority_lost/cancel_requested` and the page's Noise was accepted |
| Crash-loop guard | Three interrupt-watchdog resets paused the board `crash_loop` at 19 mV. A lease from the hold started in 10.3 s and stopped in 48,017 ms, resume restored hashing, the streak cleared, and one more reset didn't pause. The guard check passed |
| Restart guard | Held. The board's log counted five failed runs at 88, 183, 308, 523 and 828 s of uptime, with the core off about 16 s after both pools were lost. Four hashed for about 38 s and the fourth for about 69 s. Its next pool line came 30.2, 60.6, 120.2 and 240.5 s after the first four. The fifth read `pauseReason` `restart_guard` with the core off after 38 connections, 6 of them with work, and none came in the next 150 s. A lease from the hold started in 10,382 ms and stopped in 47,520 ms, the pause returned after it, and a resume with the board's own pools brought hashing back within about 14 s |
| Fan stop | `zero_fan` ended the lease `unsafe_observation` after 12,904 ms, and the settings were restored |
| Pool lost once | Reconnected, renewed 15 times, and 214 shares were accepted after the fault |
| Pool lost, unanswered | `control_failed` in both, within about 6 s of the fault, with stops of 47,611 and 49,103 ms |
| Pool stops reading and sending, twice | The board left the stalled connection 31.1 and 30.5 s after the fault, then three connections without work, and the lease ended `control_failed` about 110 s after the fault. Stops 48,339 and 47,465 ms |
| V2 fixture killed | `control_failed` as the fixture died, with a 48,000 ms stop |
| V2 fixture stopped | `control_failed` about 86 s after its work arrived, closing as it sent its last share, with a 48,807 ms stop |
| Silent and quiet pool Starts | Both refused "Lease did not reach work within 25000 ms", with the chip ready and no work received, and the board ended paused with its core at 19 mV |

**A lease reaches its own pool.** The merge note names this as the first thing to check, since upstream now resolves the pool's address outside the clients. Each lease above connected to the pool its grant named: the test pools counted its connections and shares themselves, 247 of them in the lost-once run.

**The platform under ESP-IDF 6.1.** The board reports `idfVersion` `v6.1`. The checks closest to the platform passed: the core-dump self-test panicked, wrote a dump that decoded and booted again, the crash-loop guard counted real interrupt-watchdog resets, and the cadence qualification passed its idle, USB and mining phases. The 38 board logs the run and its rerun saved hold no panic, abort, assertion or brownout line, and their error lines carry the same three tags, in like numbers, as the last campaign's.

**The fourth restart-guard run was longer** because its work arrived on the fallback pool's session. The primary's probe failed once and succeeded 30 s later, and the board's log reads "Primary pool 0 received work! Switching from fallback.", so that run had two sessions with work where the others had one. Upstream's handover did that, off a lease, and the guard still counted the run as failed when both pools were lost.

**The two cases that didn't start, and a correction.** `tools/bwg_gate/v2_fixture.ts` hands the fixture a random base64url attempt id as a separate argument. About one id in 64 begins with a hyphen, which the argument parser of the fixture's Noise mode reads as an option and refuses, so the fixture exits before it listens and the host reports `fixture_not_ready`. That happened to cancel and to the page's Noise here, and the step still reported exit 0. The fixture's saved error output shows the same refusal for the 205's plain Noise run in both earlier merge campaigns, which their sections blamed on a slow first launch. Those two lines now give this cause. The tool wasn't fixed during the campaign, since its tools must match the image's commit until both boards have run. It was fixed later that day: the Noise mode now gets its id as `--attempt-id=<id>`, and the campaign's Noise step exits 1, naming the cases, when one doesn't start. Launched against the fixture itself, the Noise mode refused a hyphen-led id before the change and got ready with one after it, and the V2 mode, which reads its own arguments, got ready with one either way. On the 205 on `a01c3e56`, a harness Noise case and a page Noise case were then accepted with the fixed tool. No attempt on a board ran with a hyphen-led id.

Upstream's stop on 3 s without a temperature reading (#2058) never fired: the saved logs, holding 24 lease starts, have no "sensor not responding" line and no lease ended on a hardware fault.

The board ended paused on `a01c3e56`, with `mineOnBoot` 0, its core at 19 mV, the pools matching the saved copy and Wi-Fi up.

Non-claims:
- **Only the 601**, one BM1370 board, once, against test pools and fixtures. No real pool was stalled.
- **The bootloader is the board's earlier one.** A bootloader built with v6.1 hasn't run on a board, and neither has the startup mark-valid check on a fresh image or a rollback.
- **The IPv6 path wasn't exercised.** The campaign's pools are IPv4 addresses, so no lease resolved a host name, tried IPv6 or fell back from it.
- **The AxeOS password stayed unset,** so the campaign's API calls and the telemetry socket ran without the new authentication.
- **The unanswered fault wasn't produced as named.** The test host answered its own probe after the listener closed, as before, so this shows a refused reconnect, not one that times out.
- **The restart guard's hold** used the same test pool as before: V1, off a lease, one fixed job, shares unchecked, sessions dropped on a timer. The ten minutes of hashing that clears the count and failed starts on a silent chip weren't run.
- **Not run, from the merge note's list of new cases:** a lease to a host name with an AAAA record, the campaign's scripts against a board with a password set, a silent pool off a lease up to the hold, and a TLS pool against the new CA bundle.
- **Not run:** the certificate-date refusal (host tests only), and the ASIC difficulty after a stop and restart.

## The merge of upstream's `9024420a` on the 205

From 16:38 to 19:24 on 2026-12-19, the 205 ran the same campaign on the same image of `a01c3e56` (`esp-miner.bin` SHA-256 `b18a9a66975be7a92838917c9b34e522affc1dd9424c48ef7cdb7a78cb9e3f8a`), built with ESP-IDF 6.1 and flashed after a base-MAC match over `693fc3c3`. The flash wrote the partition table and the app, so the board kept the bootloader it had. It took 2 h 46 min, with the 601 off USB. Every step ended with exit 0 and, unlike on the 601, every V2 case started in the run. One case was rerun at 19:27, the frozen V2 fixture, for the reason in its row.

| Check | Result on `a01c3e56` |
|---|---|
| Harness, 11 scenarios | Each ended at baseline, restoration `confirmed` or, for `connect`, not required. Start replies 11.2 to 11.3 s. `lease_stop` stopped in 19,426 ms, and mining took 26 accepted and 0 rejected, stopping in 33,172 ms |
| Close probe | 600 rounds, 0 failures |
| Restoration pages | 0 failures across 8 scenarios, `reboot` among them |
| Acceptance | All 13 plans ended with 0 failures: the normal attempt twice, diagnostic, foreground, heartbeat, the 600 s soak and cadence passed, with 0 telemetry frames dropped, and the core-dump self-test ended `complete` after a panic reset. Its dump, 55,232 bytes, was read back afterwards and decoded, naming the self-test's own abort |
| V2 | Plain Noise accepted, wrong authority rejected `authority_verified/authentication/wrong_authority`, cancel cancelled with `cleanup/authority_lost/cancel_requested`, and channel accepted, through the harness. The pages' Noise, channel and share were accepted. The harness share submitted and acknowledged 1, as did the page's |
| Crash-loop guard | Three interrupt-watchdog resets paused the board `crash_loop` at 0 mV. A lease from the hold started in 11.1 s and stopped in 19,644 ms, resume restored hashing, the streak cleared, and one more reset didn't pause. The guard check passed |
| Restart guard | Held. The board's log counted five failed runs at 89, 185, 311, 497 and 803 s of uptime, each hashing for about 37 s, with the core off about 17 s after both pools were lost. Its next pool line came 30.3, 60.5, 120.2 and 240.5 s after the first four. The fifth read `pauseReason` `restart_guard` with the core off after 37 connections, 5 of them with work, and none came in the next 150 s. A lease from the hold started in 11,168 ms and stopped in 20,012 ms, the pause returned after it, and a resume with the board's own pools brought hashing back in about 12 s |
| Fan stop | `zero_fan` ended the lease `unsafe_observation` after 11,843 ms, and the settings were restored |
| Pool lost once | Reconnected, renewed 15 times, and 205 shares were accepted after the fault, of 235 with 0 rejected |
| Pool lost, unanswered | `control_failed` in both, within about 6 s of the fault, with stops of 19,934 and 19,673 ms |
| Pool stops reading and sending, twice | The board left the stalled connection 35.4 and 30.4 s after the fault, each 30 s after its first share went unanswered, then three connections without work, and the lease ended `control_failed` about 116 and 112 s after the fault. Stops 27,362 and 26,092 ms |
| V2 fixture killed | `control_failed` as the fixture died, with a 19,440 ms stop |
| V2 fixture stopped | In the run the lease ended `lease_expired`, not `control_failed`: the attempt reached its 180 s limit having sent 14 shares, short of the 16 that end it. Stop 28,760 ms. The rerun ended `control_failed` about 116 s after its work arrived, closing as it sent its last share, with a 21,547 ms stop |
| Silent and quiet pool Starts | Both refused "Lease did not reach work within 25000 ms", with the chip ready and no work received, and the board ended paused with its core off |

**A lease reaches its own pool** on this board too: the test pools counted each lease's connections and shares themselves, 235 of them in the lost-once run. Unlike the 601's, all five restart-guard runs here had one session with work, so upstream's handover from the fallback pool didn't come up.

**The platform under ESP-IDF 6.1.** The board reports `idfVersion` `v6.1`. The core-dump self-test panicked, wrote a dump that decoded and booted again, the crash-loop guard counted real interrupt-watchdog resets, and the cadence qualification passed its idle, USB and mining phases. The 41 board logs the run and its rerun saved hold no panic, abort, assertion or brownout line, and the error lines in them carry the same five tags as this board's last campaign, in like numbers, and one new pair, below.

**The display's writes failed four times, which no earlier log of this board shows.** Each is a pair of lines, `lcd_panel.io.i2c` "i2c transaction failed" then `lcd_panel.ssd1306` failing to draw. One is in the log of the crash-loop guard's lease at 18:06, during the frequency ramp. Three are in the board's own log as read in the restart-guard step: two in its oldest boots, at 15 and 36 s of uptime, and one 166 s into that step's boot, at about 18:28. The run's other saved logs and the board's log read at 19:35, covering its last ten boots, have none. Neither do the board's 538 earlier Gate logs or the 601's logs from this campaign on the same image. No other device on the bus logged an error and no check failed. This doesn't separate ESP-IDF 6.1's I2C driver from the board's display connector, which has been loose before (`task-loose-lcd-boot`), on a board plugged back in just before this run (`task-205-display-writes`).

Upstream's stop on 3 s without a temperature reading (#2058) never fired: the saved logs, holding 30 lease starts, have no "sensor not responding" line and no lease ended on a hardware fault.

The board ended paused on `a01c3e56`, with `mineOnBoot` 0, its core off, the pools matching the saved copy and Wi-Fi up.

Non-claims:
- **Only the 205**, one BM1366 board, once, against test pools and fixtures. No real pool was stalled.
- **The bootloader is the board's earlier one.** A bootloader built with v6.1 hasn't run on a board, and neither has the startup mark-valid check on a fresh image or a rollback.
- **The IPv6 path wasn't exercised.** The campaign's pools are IPv4 addresses, so no lease resolved a host name, tried IPv6 or fell back from it.
- **The AxeOS password stayed unset,** so the campaign's API calls and the telemetry socket ran without the new authentication.
- **The display wasn't looked at,** so the failed writes' effect on the screen isn't known, and the saved logs cover only part of the run.
- **The unanswered fault wasn't produced as named.** The test host answered its own probe after the listener closed, as before, so this shows a refused reconnect, not one that times out.
- **The restart guard's hold** used the same test pool as before: V1, off a lease, one fixed job, shares unchecked, sessions dropped on a timer. The ten minutes of hashing that clears the count and failed starts on a silent chip weren't run.
- **Not run, from the merge note's list of new cases:** a lease to a host name with an AAAA record, the campaign's scripts against a board with a password set, a silent pool off a lease up to the hold, and a TLS pool against the new CA bundle.
- **Not run:** the certificate-date refusal (host tests only), and the ASIC difficulty after a stop and restart.

## Differences from Rust

By decision:

- **Pause during a lease:** ends the lease here. Rust keeps mining until the lease ends. A pause is the operator's direct request, so it stops the work.
- **Resume during a lease from a paused board:** the pause still returns afterwards, because the resume can't be told apart from the lease's own running state.
- **A Start's readiness:** here the board waits for its first work, up to 25 s, and a pool that authorizes and sends no job fails the Start. From its source, Rust reports running once a V1 pool authorizes or a V2 channel opens, without waiting for work, but Rust wasn't run against such a pool. The owner kept this on 2026-11-03, since first work proves the pool and chip path.

Not in this image, and required by no Gate path:

- **Cadence schema:** this image reports `worker-telemetry-cadence-v1`, and Rust reports v2. The Gate accepts both. v2 adds only `maximumLiveStagesUs` and `worstInterval`, whose 11 stages are those of Rust's telemetry loop. This loop has one stage, so they would read 0.
- **Startup diagnostics:** `allocation_failure_context`, `statistics_startup`, `storage_http_*`, `wifi_startup_failure`, `usb_memory_checkpoint`, `bwg_worker_start_failure` and non-ready `usb_startup` stages aren't emitted. Rust emits some of these on healthy boots too. Only Rust's install judges read them, and those bind Rust's source. Adding them would touch `main.c`, `filesystem.c`, `http_server.c` and Wi-Fi.
- **Mining progress counters:** `stale_completion`, `duplicate_candidates`, the core and address-interval discards, and the blocked `wrong_session`, `job_lookup`, `work_stale` and `target_mismatch` counts always read 0. The expected filter is a software expectation, not a reading of the chip's mask.
- **Regulator temperature:** a `vr_temperature` fact in `worker_revocation_detail` is dropped by the Gate's grammar, which doesn't list it. Rust's has the same label and the same drop.
- **Panic receipt:** `rust_panic_receipt` describes a Rust panic, so it has no meaning here.

By construction, each small and stated so nobody relies on it:

- **Pool retries in a lease:** here 3 attempts come 2 s apart, and a connection that had work clears the count. From its source, Rust waits 5 s between 3 attempts, about 15 s when refused, and its count carries across connections. Rust wasn't run this way. Rust also blocks dispatch as soon as the pool is lost, where this chip keeps hashing the old job until the stop, with its shares refused.
- **V2 record times:** the revoked, shutdown and cooled event times are when the owner task noted them. The true times are in the qualification atoms.
- **Block check:** `is_block` is masked during an attempt, since the fixture's target is easy.
- **Act One:** it's built inside the handshake after connect, where Rust builds it before connect.
- **Frame deadline:** a frame's header and payload each get 10 s here, where Rust gives the frame one 10 s.
- **Noise session loss:** maps to `session_replaced`, with no separate `heartbeat_expired`.
- **Cooling limit:** a board stuck at the limit stays in the proof and reports overdue at 120 s, where Rust fails at 120 s. It stays stopped either way.

Local mining policy, where it differs from Rust's:

- **What counts:** only a pool failure ending a run and a failed start count. The owner limited device limits to a lease, so local mining has no unsafe stop to count.
- **Probe order:** the first run after a boot or a resume powers the chip before probing, as upstream does. Rust probes first. Later runs probe first in both.
- **Fault latch:** upstream's `hardware_fault` lasts until a reboot and also refuses leases, where Rust's latch covers local mining only. This is stricter.
- **Overheat recovery:** upstream's, which isn't limited to the catalog. Rust's stays inside it. Device limits apply only during a lease here.

## Non-claims

- **Hardware run once:** a pulled cable, a power loss and a real chip overheat ran on the 601 only, once each, and on no other board. See "Faults at the board".
- **Trust:** this image holds a test authority. "Reference firmware under the owner's capability" has the build that holds the owner's.
- **Judges:** Rust's full operator and install judges bind Rust's source, and nothing C-aware replaces them yet, so `noise_judge.mjs` and `v2_judge.mjs` use only its pure protocol judges and prove less. Rust's share judge predates ADR-0037's amendment, so `v2_judge.mjs` shows it the reported headroom minus the old 15,550 ms reserve.
- **Restart guard:** its count lives in RAM, so a reboot starts over. Its hashing clock can include time spent cooling after an overheat. After a backoff ends, the next run can wait up to one more probe interval.
- **Duration:** the longest lease here is the 600 s soak. Nothing supports a claim about unbounded mining.
- **Core dumps:** a dump holds task stacks, which may hold pool credentials, in on-device flash. `CONFIG_ESP_COREDUMP_FLASH_NO_OVERWRITE` refuses a second dump until the partition is erased. Devices updated over the air keep their old 64K partition, because the partition table doesn't change that way. The owner kept dumps in flash on 2026-11-03.
- **Heartbeats before activation:** a lease whose heartbeats stop just before it activates can close sooner than 2,800 ms after activation, because activation counts as a heartbeat stamp and the link's poll counts from the earlier real one. It's an early, safe close.
- **Overheat detail:** a chip overheat and a stopped fan ran once each on the 601, as "Faults at the board" says. The regulator's overheat and the other `unsafe_sample` facts of `worker_revocation_detail` are host-tested only.
- **Secrets:** the pool client's transient copies of grant credentials are not wiped. Grant fields over 255 bytes are refused, although the signed limit is 512.
- **Reasons:** after a local stop, the device's status reads `connectivity_lost`. The `qualification` block carries its reason, and an operator's pause reads `unsafe_observation` there.
- **Boot:** the Gate link starts after Wi-Fi, the NTP wait and ASIC initialization, and not at all if a cold ASIC initialization fails. A panic before that updates no receipt and doesn't count a boot.
- **Ledgers:** the budget ledgers have no cap but the largest safe integer, and `watchdog_alive` is read by the owner task itself.
