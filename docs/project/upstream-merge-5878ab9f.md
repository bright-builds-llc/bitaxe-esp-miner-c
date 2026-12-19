# Upstream merge at `5878ab9f`

Branch `sync-upstream-20261207` merges `upstream/master` at `5878ab9f` into the fork at `b48fa48e`: 27 upstream commits past the merge at `3a531c1`, from #2122 to #2058 (99 files, 5,491 lines added and 1,011 removed). This note names what they touch in the fork, how the port resolved it and which checks it invalidates, as the sync policy asks. The owner had the branch merged into `master` on 2026-12-19, once both boards had passed the campaign on it.

**Evidence:** on the merged tree, on macOS on 2026-12-07, the BWG host tests passed plain and under sanitizers (699 run, 699 passed), the firmware built on ESP-IDF 6.0.3 (`esp-miner.bin` 3,000,816 bytes, 28% of the 4 MiB app slot free), the unit-test firmware built with every test file in it and no warnings, the web UI's unit tests passed (137 of 137), and the Bright Builds checks passed. CI on the branch passed all four workflows at `320b0126`, and again at `693fc3c3` after the fork's V2 tests moved: the firmware build, the unit tests under QEMU (311 tests, no failures, none ignored), the web UI's tests (137 of 137), the BWG host tests with Linux gcc and the Bright Builds checks. Both boards then passed the whole hardware campaign on `693fc3c3`, the 205 on 2026-12-10 and the 601 on 2026-12-18; see the two sections on this merge in `gate-integration-evidence.md` and "What the campaign covered" below. **Non-claims:** each board ran the campaign once, against test pools and fixtures, and the four new cases below weren't tried. The unit tests ran only in CI, since QEMU isn't installed on the build machine. Upstream's web UI and documentation changes weren't read beyond the conflicting files, and upstream's pull requests were read at their state on 2026-12-07.

## Conflicts and how the port resolved them

Nine files conflicted, in 15 hunks. Thirteen other files the fork touches merged without one, `stratum_v2_client.c` among them, and upstream left `stratum_task.c`, `fan_controller_task.c`, the websocket files and `partitions.csv` alone.

- **`components/asic/asic_common.c` (#2021):** upstream rewrote `receive_work` as a parser that gathers partial reads under one 10 s deadline and seeks the next preamble after a bad frame, so one poll can now discard a frame and still return the next. The progress notes moved onto it: a preamble or CRC discard is counted where the parser drops the frame, and a poll that ends with no frame is counted once, by a new rule in `proto/bwg_progress.c` with host tests. The rule counts it idle, or as a poll without a frame when it discarded one or its deadline cut one short, which is a length discard. The unexplained-empty-poll count now subtracts polls by their outcome, where it subtracted frame discards.
- **`components/stratum_v2/sv2_noise.c`, `sv2_noise.h`, `test/test_sv2.c` (#2107):** upstream now sends and reads a frame's payload in Noise chunks, as the V2 specification says, and decrypts in place. The observer hooks moved onto the three send paths and the chunked read: each chunk is an observed read and an observed decrypt, and a frame of several chunks is one observed write. The header and the test conflicted only where both sides added lines. The fork's six tests have since moved to their own file, `test/test_sv2_noise_extensions.c`, on the owner's word, so upstream's `test_sv2.c` is untouched and the next merge has nothing to reconcile there.
- **`main/tasks/create_jobs_task.c` (#2113):** upstream renamed `sched` to `job_scheduler_state`, and the revocation hook follows the rename.
- **`main/tasks/power_management_task.c` (#2113, #2058):** upstream removed `ASIC_set_nonce_space`, so the fork's guard for a boot that never initialized the chip stays around `ASIC_set_frequency` alone. Upstream's sensor-loss stop sits where upstream put it, after the fork decides a local stop.
- **`main/http_server/axe-os/package-lock.json` (#2156):** upstream replaced `moment` with `date-fns`. The lockfile is upstream's with five nested `readdirp` entries added, because two npm 11 releases disagree about it: CI's 11.9.0 accepts upstream's file as it is, and the build machine's 11.6.2 refuses it without those entries. `npm ci` accepts the result under both. The branch's first lockfile, 11.6.2's full install, passed on the build machine and failed CI's `npm ci`, which wanted two `@emnapi` packages 11.6.2 leaves out.
- **`main/http_server/system_api_json.c`, `axe-os/src/app/services/system.service.ts` (#1861, #2055):** both sides added fields in the same place, and both are kept.

## What a clean merge hid

- **Calls and names that no longer exist (#2113, #2107):** `main/bwg/bwg_stop.c` called `ASIC_set_nonce_space`, which `ASIC_set_frequency` now does itself, and `main/bwg/bwg_v2_gate.c` used `SV2_MAX_FRAME_SIZE`, now split into a send and a receive size. Its receive buffer also grew by a tag's length, since a frame is now decrypted in place, as did the buffer in the fork's observer tests.
- **Board identity (#2069):** `board_version` becomes a display name an operator can set, and the new `board_model` picks the board's definition. The fork's seven lookups of limits and provisioning, in five files under `main/bwg`, now read `board_model`. With `boardmodel` unset the two hold the same value, so the owner's boards behave as before.
- **NTP at boot (#2134):** boot no longer waits up to 30 s for a first sync. It waits 5 s, and only when a configured pool uses TLS or V2. A lease's pool comes from the Gate, so that test doesn't see it, and the fork's certificate-date check refuses a connection while the clock isn't set. A V2 lease soon after boot is the case to try.
- **OTA unlock (#2055):** a firmware upload, a web UI upload and a boot-partition switch answer 403 until someone presses BOOT, which opens 120 s. The setting defaults to on, and turning it off also needs a press. The fork's campaigns flash over USB, so they aren't affected, but any check that installs by OTA now needs a hand at the board.
- **OTA and mining (#1861):** an upload is held in PSRAM first, then mining is paused through the operator's flag while flash is written, and the flag is cleared if the write fails. The fork ends a lease on a local stop, so an OTA during a lease ends it. Nothing has tried an OTA during a lease, or a failed one against the fork's pause reasons.
- **Sensor loss (#2058):** while the chip runs, 3 s of failed temperature reads now raise a hardware fault and stop mining. The fork ends a lease on a hardware fault, as a local stop, so a lease now ends on a dead sensor, which is the right outcome, and on any 3 s gap in readings, which needs a look at a lease's start on both boards.
- **Job timing (#2113):** the hash counting number and the job interval are now computed from the chip layout for every BM13xx, the BM1366 and BM1370 included, and a frequency change tells the job task to refresh its work.
- **V2 jobs and frames (#2107):** a V2 job no longer always takes the pool slot its number names. The fork's record ties a nonce to its dispatch by the ASIC job store's slot, which is a different slot, so that link is untouched. Frames can now exceed one Noise chunk on the way in, up to 68 KiB.
- **V1 receive path (#2088):** a per-connection stream replaces the line buffer, jobs rotate through three slots where they used two, the per-message `rx:` log line is gone, and the TCP window grows to 128 KB with scaling. #2122 changes how a custom TLS certificate reaches the transport, beside the fork's hooks in `stratum_v1_client.c`.

## Checks this merge invalidates

- **Pool path, V1:** a lease reaching work within 25 s, its share counts, leaving a stalled or workless pool, the lease ending on lost pools, and the restart guard's hold, which runs against a V1 test pool.
- **ASIC path:** the nonce and progress counts a lease reports, whose rule changed, revocation refusing work and shares, and the stop within its limit on both boards.
- **V2 path:** the attempt records (frames, timings, nonces by job slot), the authority-key handshake under the observer, and the certificate-date refusal, since the frame code around all three changed.
- **Platform:** the telemetry cadence qualification (larger TCP buffers, the PSRAM held during an upload), and the crash-loop guard and startup check, since boot order changed around Wi-Fi and SNTP.
- **New to try:** a V2 lease soon after boot, an OTA during a lease, a lease through a gap in temperature readings, and the Gate's limits on a board whose version name differs from its model.

Upstream left the fan path alone, and its certificate-date check is unchanged, so the fan qualification stands.

### What the campaign covered

Both boards ran the campaign on `693fc3c3`, and every step passed. On the 205 the plain Noise attempt and the frozen V2 fixture each needed a rerun, for the test's reasons its section gives.

- **Pool path, V1:** rerun on both. Leases reached work and took shares with none rejected, a silent and a quiet pool were refused at 25 s, a stalled pool was left, lost pools ended the lease, and the restart guard held after five failed runs.
- **ASIC path:** the leases, their stops and the acceptance plans reran on both, with stops of 19 to 31 s on the 205 and 47 to 49 s on the 601, in line with the last campaign. Nothing fed the chip's receive path a bad frame, so the new rule for a poll without a frame has its host tests only.
- **V2 path:** the Noise handshake, the wrong authority, cancel, channel and share records reran on both, as did a killed and a frozen fixture. The certificate-date refusal has its host tests only, and nothing sent a frame of more than one Noise chunk on purpose.
- **Platform:** the cadence qualification passed with no frame dropped, and the crash-loop guard paused and recovered, on both. The startup check on a fresh image and an upload's hold on PSRAM weren't run.
- **New to try:** none of the four was run. The sensor-loss stop (#2058) never fired in either board's logs, across 50 lease starts.

## Upstream's stalled-pool pull requests

- **#2115, open:** gives up on a V1 pool that sends nothing for 120 s. It conflicts with `master` since #2088 replaced the function it patches, and it has one tester's comment and no review. It covers a pool that goes silent, as open #1965 does, untouched since 2026-10-29.
- **#2121, merged on 2026-12-07 as `da713af7`:** a 5 s deadline on a TLS connect that never completes. It is in the connect phase, so it doesn't overlap, and it touches no file the fork does.
- **The fork's case is still uncovered:** a pool that stops reading while it keeps sending jobs. `stratum_submit_share` is where it was, so the deferred pull request in `upstream-candidates.md` still applies as written, though its branch `fix/leave-stalled-pool` sits on `bb4fd0c` and needs rebasing.

## What this changes in the candidates

- **`www` upload offset:** #1861 rewrote the upload to write from offset 0, so that row closed when this reached `master`.
- **Failed sensor reads:** #2058, which that row waited on, is merged, so the row closed with it.
- **Manual fan after recovery:** #2076 adds a comment calling it intended, as the maintainer said when closing #2073. No action.
- **Mark-valid offer:** `offer/mark-valid-after-startup` still merges onto `5878ab9f` in a trial merge. Upstream's `sdkconfig.defaults` still has no rollback setting, so the offer's premise holds. It wasn't rebuilt.
