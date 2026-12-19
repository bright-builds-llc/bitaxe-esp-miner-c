# Upstream at `9024420a`: review before a merge

On 2026-12-19 `upstream/master` stood at `9024420a`, tagged `v2.16.0rc0`: 7 commits past the merge at `5878ab9f`, from #2132 to #2105 (72 files, 5,357 lines added and 147 removed, 3,016 of them a CA bundle). This note names what they touch in the fork, where a merge conflicts and which checks it would invalidate, as the sync policy asks. Nothing is merged: `master` is at `04f26956`, and whether and when to merge is the owner's call.

**Evidence:** an in-memory trial merge (`git merge-tree`) of `upstream/master` into `master` at `04f26956`, upstream's diffs where the fork's hooks sit, and a search of the fork's own code for the calls upstream changed. **Non-claims:** the review built and ran nothing, on a host or a board, so a break that only a compiler finds isn't listed; "Trial build" has what a host build found later that day. The resolutions below are proposals. Upstream's web UI changes weren't read beyond the two files the fork touches, and its pull requests were read at their state on that date.

## Conflicts

Two files conflict, in one hunk each. Thirteen other files the fork touches merge without one: both stratum clients, `http_server.c`, the websocket files, `nvs_config.c` and its header, `openapi.yaml`, the two web UI files, `main/CMakeLists.txt`, `sdkconfig.defaults` and `readme.md`. Upstream left the ASIC files, `sv2_noise.c`, the power, fan, job and result tasks, `main.c` and `partitions.csv` alone. It changed `test_sv2.c` again (#2168), which no longer conflicts now that the fork's V2 tests have their own file.

- **`main/tasks/stratum_task.c` (#2105):** upstream now resolves the pool's address in `run_pool_session` and hands it to the driver, where each client resolved its own. The fork's two lines there, the lease's protocol and the note that a V2 worker returned, sit on the lines upstream rewrote. This is the one that takes thought, and "What a clean merge would hide" says why.
- **`main/http_server/system_api_json.c` (#2132):** both sides added an include on the same line. Keep both.

## What a clean merge would hide

- **Whose address a lease connects to (#2105):** upstream resolves `gs->SYSTEM_MODULE.pools[pool_idx]`, the board's own pool, and both clients now connect to the address they are given. The clients still take a lease's host name, port and credentials from the fork's hook. Taking upstream's side of the conflict as written would send a lease's session to the board's own pool's address. The resolution has to resolve `bwg_mining_pool_or(...)`, and this is the first thing to check on a board.
- **A session can run the driver twice (#2105):** a host name with an AAAA record the board can reach is tried over IPv6 first. If that run fails before any work arrives, the same session runs again over IPv4, and IPv6 is skipped for that pool index for 5 minutes. The fork's V2 note has to follow each run. The 25 s a lease has to reach work keeps running through a failed IPv6 run, which can take up to 5 s for a connect that times out and 30 s for a pool that connects and stays silent.
- **The IPv6 memory is kept by pool index (#2105):** a lease's pool and the board's own share an index, so one's failure would steer the other for 5 minutes. A lease's start and hand-back reset every pool's session, and they should clear this too. Upstream clears it only when a pool's settings change.
- **V1 receive timeouts (#2164):** a V1 session now ends after 30 s without a message until its first job, and after 180 s without one from then on. A send that fails during setup ends the session, and a rejected subscribe or authorize ends it at once where it used to wait. The fork's limits for a lease are shorter (25 s to reach work, 30 s for an unanswered share), so they still decide first. Off a lease, a pool that connects and stays silent now counts as lost, which gives the restart guard a new way to reach its hold.
- **ESP-IDF 6.1 (#2175):** upstream's workflows build with v6.1, where the fork's evidence is all on v6.0.3. The fork's workflows are upstream's files, so a merge moves CI to v6.1. The build machine had v6.0.2 and v6.0.3 only until the trial build below added v6.1 beside them, and `tools/build_reference_image.sh` and `tools/run_qemu_tests.sh` name v6.0.3. The fork wraps the panic and core-dump seams and sets options in `sdkconfig.defaults` (the USB port, BBPLL recalibration, core dumps to flash, rollback), and none of these has run on a board built with v6.1. Following upstream or holding the fork at v6.0.3 is the owner's choice. Holding means carrying six workflow files.
- **Pinned CA bundle (#2042):** TLS in system-certificate mode now trusts only a bundle of 118 roots in `certificates/`, and CMake stops the build if `sdkconfig` says otherwise. The checkout's own `sdkconfig` is ignored by git and predates this, so a build there fails until its seven bundle settings match the defaults or the file is regenerated. A fresh worktree, which the campaign's images use, isn't affected. The bundle is under MPL-2.0, which the reference image's notices would need to carry. CI gains a job that checks the bundle.
- **AxeOS password (#1750):** the HTTP API and the websocket can now require HTTP Basic authentication. It is off until a password is set, and then covers writes, and reads too if `authReadRequired` is on, except while the board's own access point is up after a button press. Changing either closes every websocket client, the telemetry one included. `nvs_config_set_string` now returns whether it stored the value. The Gate's link is USB, so it is unaffected, and the campaign's scripts call the API without a password, so they work only while none is set. Upstream's own comment in `http_auth.c` names the design's limits.
- **Plain-text pool warning (#2132):** `stratumInsecure` is reported for the board's own pools. A lease's pool isn't among them.
- **V2 group channel 0 (#2168):** a message for group channel 0 is now accepted. The fork's fixture and records don't use a group channel.
- **Handover order (#2164):** when the primary pool returns, the fallback's session is reset before its connection is aborted, where it was after. The fork keeps the fallback off during a lease, so this is the local path only.

## Checks a merge would invalidate

- **Everything, if the fork follows upstream to ESP-IDF 6.1:** the whole campaign on both boards, with the core-dump self-test, the crash-loop guard's panic path and the cadence qualification the first to watch, since they sit closest to the platform.
- **Pool path, V1 and V2:** a lease reaching its own pool, the 25 s to reach work, leaving a stalled or workless pool, the lease ending on lost pools, and the restart guard's hold.
- **Web API:** the `miningActivity`, `pauseReason` and `mineOnBoot` fields beside upstream's new ones, and the telemetry loop's timing with the authentication check on each websocket connection.
- **New to try:** a lease to a host name that has an AAAA record, on a network with IPv6 and on one where IPv6 fails; the campaign's scripts against a board with a password set; a silent pool off a lease, up to the restart guard's hold; and a TLS pool in system-certificate mode against the new bundle.

The campaign's pools are IPv4 addresses, which resolve as given, so the campaign as it stands wouldn't exercise the IPv6 path. Upstream left the ASIC path, the Noise frames, the fan path and the stop alone.

## Trial build

Later on 2026-12-19 ESP-IDF v6.1 was installed beside v6.0.3, and `upstream/master` at `9024420a` was merged into `master` at `8e10c86c` in a local worktree, on the unpushed branch `trial/upstream-9024420a`, left uncommitted. `stratum_task.c` takes upstream's side with the pool read through `bwg_mining_pool_or(...)` and each of its three driver runs followed by the V2 note, through one small helper, and `system_api_json.c` keeps both includes. On that tree the firmware built with v6.1 (`esp-miner.bin` 3,013,312 bytes, 28% of the slot free) and with v6.0.3 (2,999,152 bytes). With v6.1, QEMU ran 325 tests with 0 failures, on the newer QEMU that v6.1 asks for. The host tests passed plain and sanitized (699), the web UI's tests passed (149), and the merged lockfile passed `npm ci --dry-run` under npm 11.6.2 and 11.9.0 as it is. The rules check failed on one file: upstream's `stratum_rx_stream.c` grew to 633 lines, so a merge adds it to `.bright-builds-rules-checks.tsv`. The v6.1 build's `sdkconfig` holds the fork's options as set (rollback on, core dumps to flash, no secondary console, BBPLL recalibration off, BLE off), and v6.1 defines and calls the six wrapped panic and core-dump functions in the same files as v6.0.3.

**Non-claims:** no image was flashed or run, so every check above stays invalidated until a board runs it. The wraps linked and were read, not fired. This tree doesn't clear the IPv6 memory at a lease's start or hand-back. `run_qemu_tests.sh` and `build_reference_image.sh` still name v6.0.3, and CI didn't run this tree.

## Upstream's stalled-pool pull requests

- **#2115 and #1965, both closed unmerged:** they covered a pool that goes silent, which #2164's receive timeouts above now do.
- **The fork's case is still uncovered:** a pool that stops reading while it keeps sending jobs never goes 180 s without a message. `stratum_submit_share` is unchanged, so the deferred pull request in `upstream-candidates.md` still applies as written, and its branch still needs rebasing.

## What this changes in the candidates

Nothing closes. None of the seven commits changes the thermal, fan, upload-erase or stop code the open rows describe, and upstream's `sdkconfig.defaults` gained only the CA bundle settings, so the rollback row and the mark-valid offer stand.
