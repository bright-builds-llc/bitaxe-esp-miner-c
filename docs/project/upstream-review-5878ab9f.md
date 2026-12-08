# Upstream at `5878ab9f`: review before a merge

On 2026-12-07 `upstream/master` stood at `5878ab9f`, 27 commits past the merge at `3a531c1` (99 files, 5,491 lines added and 1,011 removed). The first 18, to `e3503232`, were reviewed before upstream merged nine more that day, #2121 among them, and the review was then extended. It names what they touch in the fork, where a merge conflicts and which checks it would invalidate, as the sync policy asks. Nothing is merged: `master` is at `3e6a73a8`, and whether and when to merge is the owner's call.

**Evidence:** an in-memory trial merge (`git merge-tree`) of `upstream/master` into `master` at `3e6a73a8`, upstream's diffs where the fork's hooks sit, and a search of the fork's own code for what upstream's headers dropped. **Non-claims:** nothing was built or run on a host or a board, the resolutions below are proposals, upstream's web UI and documentation changes weren't read beyond the conflicting files, and the two pull requests were read at their state on that date.

## Conflicts

Nine files conflict, in 15 hunks. Thirteen other files the fork touches merge without one, `stratum_v2_client.c` among them, and upstream left `stratum_task.c`, `fan_controller_task.c`, the websocket files and `partitions.csv` alone.

- **`components/asic/asic_common.c` (#2021):** upstream rewrote `receive_work` as a parser that gathers partial reads under one 10 s deadline and seeks the next preamble after a bad frame. The fork's five progress notes sat on the old straight-line checks. They need new places, and the invalid-length discard no longer exists as its own case, so what the progress counts mean changes with the port. This is the one conflict that takes thought.
- **`main/tasks/create_jobs_task.c` (#2113):** upstream renamed `sched` to `job_scheduler_state`. The revocation hook follows the rename.
- **`components/stratum_v2/sv2_noise.c`, `sv2_noise.h`, `test/test_sv2.c` (#2107):** upstream now sends and reads a frame's payload in Noise chunks, as the V2 specification says, and decrypts in place. The fork's observer hooks sat on the old single write and single read, in four hunks, and `noise_recv_exact` lost the context argument the fork gave it. The frame timings and the attempt's record need porting onto the chunked path. This takes as much thought as the ASIC one. The header and the test conflict only where both sides added lines.
- **`main/tasks/power_management_task.c` (#2113, #2058):** upstream removed `ASIC_set_nonce_space`, so the fork's guard for a boot that never initialized the chip stays around `ASIC_set_frequency` alone. Upstream's new sensor-loss stop lands where the fork decides a local stop, and its place relative to that decision matters.
- **`main/http_server/axe-os/package-lock.json` (#2156):** upstream replaced `moment` with `date-fns`. Regenerate the lockfile from the merged `package.json`, since the fork installs with `npm ci`.
- **`main/http_server/system_api_json.c`, `axe-os/src/app/services/system.service.ts` (#1861, #2055):** both sides added fields in the same place. Keep both.

## What a clean merge would hide

- **A call that no longer exists (#2113):** `main/bwg/bwg_stop.c` calls `ASIC_set_nonce_space`, so the merge doesn't compile until that line goes. `ASIC_set_frequency` now applies the nonce layout itself.
- **Board identity (#2069):** `board_version` becomes a display name an operator can set, and the new `board_model` picks the board's definition. The fork chooses its limits and provisioning by `board_version` in five places (`bwg_cooling.c`, `bwg_gate.c` twice, `bwg_gate_budget.c`, `bwg_mining.c`). With `boardmodel` unset the two hold the same value, so the owner's boards behave as before, but a 205 with a custom version name would find no limits. The lookups should move to `board_model`.
- **NTP at boot (#2134):** boot no longer waits up to 30 s for a first sync. It waits 5 s, and only when a configured pool uses TLS or V2. A lease's pool comes from the Gate, so that test doesn't see it, and the fork's certificate-date check refuses a connection while the clock isn't set. A V2 lease soon after boot is the case to try.
- **OTA unlock (#2055):** a firmware upload, a web UI upload and a boot-partition switch answer 403 until someone presses BOOT, which opens 120 s. The setting defaults to on, and turning it off also needs a press. The fork's campaigns flash over USB, so they aren't affected, but any check that installs by OTA now needs a hand at the board.
- **OTA and mining (#1861):** an upload is held in PSRAM first, then mining is paused through the operator's flag while flash is written, and the flag is cleared if the write fails. The fork ends a lease on a local stop, so an OTA during a lease ends it. Nothing has tried an OTA during a lease, or a failed one against the fork's pause reasons.
- **Job timing (#2113):** the hash counting number and the job interval are now computed from the chip layout for every BM13xx, the BM1366 and BM1370 included, and a frequency change tells the job task to refresh its work.
- **Sensor loss (#2058):** while the chip runs, 3 s of failed temperature reads now raise a hardware fault and stop mining. The fork ends a lease on a hardware fault, so a lease now ends on a dead sensor, which is the right outcome, and on any 3 s gap in readings, which needs a look at a lease's start on both boards.
- **V2 job slots and frames (#2107):** a V2 job no longer always takes the slot its number names, since upstream steps past the active and last-notified slots. The fork's V2 record ties a nonce to its dispatch by slot, so that link needs checking against the new choice. Frames can now exceed one Noise chunk in both directions.
- **V1 receive path (#2088):** a per-connection stream replaces the line buffer, jobs rotate through three slots where they used two, the per-message `rx:` log line is gone, and the TCP window grows to 128 KB with scaling. #2122 changes how a custom TLS certificate reaches the transport, beside the fork's hooks in `stratum_v1_client.c`.

## Checks a merge would invalidate

- **Pool path, V1:** a lease reaching work within 25 s, its share counts, leaving a stalled or workless pool, the lease ending on lost pools, and the restart guard's hold, which runs against a V1 test pool.
- **ASIC path:** the nonce and progress counts a lease reports, revocation refusing work and shares, and the stop within its limit on both boards.
- **V2 path:** the attempt records (frames, timings, nonces by job slot), the authority-key handshake under the observer, and the certificate-date refusal, since the frame code around all three changed.
- **Platform:** the telemetry cadence qualification (larger TCP buffers, the PSRAM held during an upload), and the crash-loop guard and startup check, since boot order changed around Wi-Fi and SNTP.
- **New to try:** a V2 lease soon after boot, an OTA during a lease, a lease through a gap in temperature readings, and the Gate's limits on a board whose version name differs from its model.

Upstream left the fan path alone, and its certificate-date check is unchanged, so the fan qualification stands.

## Upstream's stalled-pool pull requests

- **#2115, open:** gives up on a V1 pool that sends nothing for 120 s. It conflicts with `master` since #2088 replaced the function it patches, and it has one tester's comment and no review. It covers a pool that goes silent, as open #1965 does, untouched since 2026-10-29.
- **#2121, merged on 2026-12-07 as `da713af7`:** a 5 s deadline on a TLS connect that never completes. It is in the connect phase, so it doesn't overlap, and it touches no file the fork does.
- **The fork's case is still uncovered:** a pool that stops reading while it keeps sending jobs. `stratum_submit_share` is where it was, so the deferred pull request in `upstream-candidates.md` still applies as written, though its branch `fix/leave-stalled-pool` sits on `bb4fd0c` and needs rebasing.

## What this changes in the candidates

- **`www` upload offset:** #1861 rewrote the upload to write from offset 0, so that row closes with the merge.
- **Failed sensor reads:** #2058, which that row waited on, is merged, so the row closes with the merge.
- **Manual fan after recovery:** #2076 adds a comment calling it intended, as the maintainer said when closing #2073. No action.
- **Mark-valid offer:** `offer/mark-valid-after-startup` still merges onto `5878ab9f` in a trial merge, although #2134 changed `main.c` near it. Upstream's `sdkconfig.defaults` still has no rollback setting, so the offer's premise holds. It wasn't rebuilt.
