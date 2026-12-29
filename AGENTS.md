# ESP-Miner Development Guide for Agents

Welcome to the ESP-Miner repository. This document provides a high-level overview of the project structure, build instructions, and CI setup to help you navigate and contribute effectively.

## Project Overview
ESP-Miner is the firmware powering the Bitaxe open-source Bitcoin ASIC miners. It is built on the ESP-IDF framework (v5.x+) for the ESP32-S3 and includes a modern web interface (Axe-OS) built with Angular.

## Repository Structure

```text
.
├── .github/workflows/          # CI/CD pipelines (GitHub Actions)
├── bootloader_components/      # Custom components for the 2nd stage bootloader
├── components/                 # Shared application components (asic, stratum, etc.)
├── main/                       # Main application source code
│   └── http_server/            # C-based HTTP server logic
│       └── axe-os/             # Axe-OS Angular Frontend
├── configs/                    # Hardware-specific NVS configuration files
├── partitions.csv              # Flash partition layout
└── sdkconfig                   # Project-wide ESP-IDF configuration
```

## Build Instructions

### 1. Firmware (Main Project)
The project uses the standard ESP-IDF build system. Ensure you are using ESP-IDF v6.0.3.

**Prerequisites:**
- ESP-IDF v6.0.3 environment sourced.
- Node.js (v22+) and npm for the frontend bundle.

**Commands:**
```bash
# Source the environment
. ~/esp/v6.0.3/esp-idf/export.sh

# Build the project (automatically builds Axe-OS and generates binaries)
idf.py build

# Flash to device
idf.py build flash
```
*Note: The Axe-OS frontend is automatically built, gzipped, and embedded directly into the firmware (`esp-miner.bin`) as static C arrays as part of the main `idf.py build` process. The default build no longer generates a separate `www.bin` file.*

### 2. Axe-OS (Frontend)
The frontend is a standalone Angular application located in `main/http_server/axe-os`.

**Commands:**
```bash
cd main/http_server/axe-os
npm install

# Build only the frontend
npm run build

# Run local development server
npm run start
```

## Testing

### Internal C Components (Unity & QEMU)
Backend firmware unit tests use the Unity test framework and run under QEMU emulation (`esp32s3` machine target) in CI.

**Execution:**
```bash
bash tools/run_qemu_tests.sh
```
*Note: Test cases tagged with `[not-on-qemu]` (such as hardware-specific ASIC nonce tests) are automatically skipped in QEMU emulation.*

### Axe-OS Frontend
Angular unit tests use Karma and Jasmine. We use a specific CI command for CI environments which ensures consistent reporting and uses a headless browser.

**Execution:**
```bash
cd main/http_server/axe-os
npm run test:ci
```

**Key Points:**
- `npm run test:ci` automatically runs `npm run generate:api` before executing `ng test`.
- It uses a custom `ChromeHeadlessCI` launcher (defined in `karma.conf.js`) with `--no-sandbox` to ensure stability in containerized CI environments.
- Unit tests are highly isolated. **Reminder:** Components with many dependencies (like `HomeComponent`) must have all services, pipes, and sub-components explicitly declared or provided in the `TestBed`.

## CI/CD Setup

We use GitHub Actions for automated testing and releases.

### Key Workflows:
- **`unittest.yml`**: Runs both backend and frontend unit tests in parallel.
- **`build.yml`**: Verifies that the project compiles for all primary configurations.
- **`release.yml`**: Handles automated releases and binary packaging.

## AI Agent Tips
- **API Generation**: If you modify `openapi.yaml`, you **must** run `npm run generate:api` in the `axe-os` directory to update the TypeScript services. This is also automatically handled by `npm run build` and `npm run test:ci`.
- **Node Environment**: If `node` or `npm` are not in your global path, check for local installations in `~/.nvm`. You can source them using `export PATH=~/.nvm/versions/node/v[version]/bin:$PATH`.
- **Modern Angular Testing**: Use functional providers like `provideRouter([])` and `provideHttpClient()` instead of deprecated class-based modules like `RouterTestingModule`.
- **PSRAM**: Bitaxe heavily relies on PSRAM. Always check `esp_psram_is_initialized()` before allocating large buffers in the backend.
- **Mock Data Parity**: When updating `openapi.yaml` and regenerating the API, you **must** update the mock data in `main/http_server/axe-os/src/app/services/system.service.ts`. The TypeScript compiler will fail if properties are missing from the `of()` calls used for development.
- **API Type Safety**: The `SystemInfo` API uses a numeric 0/1 pattern for many boolean-like status fields (e.g., `overclockEnabled`, `overheat_mode`). In the backend, use `cJSON_AddNumberToObject(root, "key", val ? 1 : 0)` to maintain parity with the `integer` types in OpenAPI and support strict equality checks (`=== 1`) in the Angular frontend.
- **Reduce Verbosity**: Use one paragraph to describe changes. No headings, no "What this changes", no multi-line comments.
- **Reuse Existing Code**: Avoid refactoring and making large changes on your own. If a large change or refactor is required, refuse to make any further changes and alert your operator.
- **Minimize Scope**: If it's a contained feature, go for a PR and isolate the changes to that feature, minimizing the scope of the PR. If you have a restructuring of refactoring in mind, open an issue first to align it with ongoing changes.
<!-- BEGIN Bright Builds fork section: everything above is upstream's, keep it on merges. -->
## Bright Builds Fork

This is `bright-builds-llc/bitaxe-esp-miner-c`: upstream's firmware plus the owner's extensions, chiefly Bitcoin Work Gate interoperability, with as small a difference from upstream as possible. Read `docs/project/c-fork-handoff.md` before any work on the Gate, an upstream fix, a fork-only extension or moving a device. It holds the ordered steps, the protocol summary and the hazards. `TASKS.md` lists open work, deferred items and unexplained results, one line each with a pointer to the detail; update it when one of these starts, ends or changes.

### Owner Decisions (2026-10-30)
- **Base:** fork work lands on `master`, on top of upstream's `master`, at `bb4fd0c` until the owner had `3a531c1` merged on 2026-11-27, at `5878ab9f` from 2026-12-19, and at `9024420a` since later that day. This replaces the handoff's recommendation of a separate branch from `v2.15.4`. Pull requests to upstream start from `upstream/master`, so they carry none of the fork's commits.
- **Web UI:** keep AxeOS and add what the Gate needs.
- **Device limits:** the catalog range and the target-power stop apply only while a Gate lease is active.
- **BLE:** off in fork builds until the secured design (`task-secured-ble-provisioning`) exists.
- **Device identity:** keep the `bwg_worker` NVS key names and formats, so devices keep their identity.
- **Licence:** GPL-3.0 as a whole, with upstream's notices kept. Code or text moved from the Rust repository keeps its MIT notice. Review source and notice obligations before distributing an image.
- **Core dumps (2026-11-03):** keep them in on-device flash, although a dump's task stacks may hold pool credentials.
- **Start readiness (2026-11-03):** a Start reports running only after first work, up to 25 s, where Rust reports it once a pool authorizes.
- **Reference firmware (2026-11-03):** a reference image embeds the owner's public trust and signed capabilities. Only the owner signs, and agents never use the owner's private keys.
- **Upstream fonts (2026-11-20):** ship Nippo (the web UI) and Angel Wish (the display's logo) as upstream does, as a known risk, although their terms may not allow redistribution. Revisit with `task-upstream-font-licences`; see `reference/README.md`.
- **Upstream merge defaults (2026-11-28):** while a lease is active there is no fallback pool, a lease reads its work and shares from the primary pool's session, a lease's start and hand-back reset every pool's session, and both SV2 certificate-date checks stay, the fork's first. The port of `3a531c1` took these without the owner, who accepted them once both boards had run them. See `docs/project/upstream-merge-3a531c1.md`.
- **ESP-IDF 6.1 (2026-12-19):** follow upstream's workflows to ESP-IDF v6.1, which arrives with the merge of `9024420a`, although upstream's build instructions above still say v6.0.3. See `docs/project/upstream-merge-9024420a.md`.

### Sync Policy
- Update [the fork feature manifest](docs/project/fork-features.md) alongside each addition, change or removal. Reconcile it against the new base after an upstream merge.
- Put extensions in new components, such as `components/bwg_worker`, with narrow hooks in upstream files.
- Merge `upstream/master`; history and evidence stay stable that way. Review what each merge brings in and name the checks it invalidates.
- Send a change upstream in preference to carrying it, and follow upstream's conventions in `main/` and `components/`.
- Use upstream's build, adding only the host test harness the fork needs.
- List every upstream file the fork touches below, with the reason, so a merge conflict lands only in this list:
  - `main/display.h` and `main/display_oled.c`: select partial refresh support and forward changed OLED pages while preserving driver rotation and blocking completion.
  - `AGENTS.md`: this section and the managed Bright Builds Rules block.
  - `readme.md`: the managed Bright Builds Rules badge block and fork feature manifest link.
  - `main/screen.c`, `main/CMakeLists.txt`, `main/tasks/power_management_task.c`, `main/tasks/fan_controller_task.c`, `test/main/test_headless_boot.c`: build, drive and exercise the shared display heartbeat.
  - `main/nvs_config.c`, `main/nvs_config.h`, `main/http_server/{http_server.c,system_api_json.c,openapi.yaml}`: persist, validate and expose the heartbeat style, target frame rate and speed.
  - Under `main/http_server/axe-os/src/app/`, `components/edit/edit.component.{ts,html,spec.ts}`, `components/home/home.component.spec.ts` and `services/system.service.ts`: select heartbeat styles and keep mocks current.
  - `components/asic/asic_submit.c`, `components/asic/CMakeLists.txt`: refuse work once authority is revoked (`docs/project/revocation-design.md`).
  - `components/asic/frequency_transition_bmXX.c`: abandon an upward ramp once revoked, so a stop can begin within its limit.
  - `components/asic/asic_job_slot.c`: tell a V2 share attempt which job slot its work took, so its record can name the dispatch.
  - `components/asic/include/asic_common.h`: carry a result's job slot, so a V2 record can tie a nonce to its dispatch.
  - `components/stratum_v2/sv2_noise.c`, `components/stratum_v2/include/sv2_noise.h`, `components/stratum_v2/test/CMakeLists.txt`: check a certificate's validity window, and let a caller observe a connection and read why it failed, timing a frame from its first byte.
  - `main/tasks/stratum_v2_client.c`: use a V2 lease's pool, refuse work once revoked, and report its frames and timings to the attempt's record.
  - `main/display.c`, `main/display_oled.c`: bound synchronous OLED writes and prevent a missing I2C completion from blocking LVGL.
  - `main/tasks/stratum_task.c`: refuse shares and stay off the pool once revoked, resolve a lease's own pool and use its protocol, note a V2 lease's worker after each run, forget which pools fell back from IPv6 when sessions start over, keep the fallback pool off while a lease is active, leave a lease's connection after a failed send, and count a lease's session that brought no work as failed, while `main/bwg/bwg_mining.c` leaves one that brings none within 25 s or answers no share for 30 s.
  - `main/CMakeLists.txt`: build the Gate's sources, including its onboarding commands and startup check, wrap the panic and core-dump seams its fatal path uses, and install the web UI's dependencies from its lockfile with `npm ci`.
  - `main/http_server/axe-os/package-lock.json`: synced with `package.json`, so `npm ci` installs exactly it.
  - `main/tasks/stratum_v1_client.c`: use a lease's pool, and leave the pool once revoked.
  - `main/tasks/power_management_task.c`: start and report the stop, end a lease on a local stop, lost pools or overheat with its reading, tick the crash-loop guard, skip chip commands when a guard-paused boot never initialized it, record a lease's preparation, start the proof variant, and pace local restarts by the restart guard (`main/bwg/bwg_local_guard.c`), powering down after a failed start.
  - `main/http_server/system_api_json.c`, `main/http_server/openapi.yaml`, `main/http_server/axe-os/src/app/services/system.service.ts`, `main/http_server/axe-os/src/app/components/home/home.component.spec.ts`: report `miningActivity`, `pauseReason` and `mineOnBoot`.
  - `main/tasks/fan_controller_task.c`: hold the fan the stop or the fan qualification asks for, report when it applied, and keep the Gate's readings fresh while the stop has the power task.
  - `main/tasks/create_jobs_task.c`: forget earlier work once revoked.
  - `main/tasks/asic_result_task.c`, `components/asic/asic_common.c`: count a lease's nonces and what the ASIC path observed, record a V2 attempt's nonces by job slot, and treat none of them as a block, since the fixture's target is easy.
  - `main/http_server/websocket_api.c`, `main/http_server/websocket.c`, `main/http_server/websocket.h`: time the telemetry loop for the Gate's cadence qualification, and report whether a send succeeded.
  - `main/http_server/http_server.c`: run the telemetry loop on the CPU and priority the Gate's cadence contract names.
  - `main/main.c`: start the Gate and the crash-loop guard, leave the ASIC off on a boot the guard paused, keep an allocation failure's receipt, name the board's pins for the panic cutoff, and replace the unconditional mark-valid with the startup check (`main/bwg/bwg_mark_valid.c`).
  - `partitions.csv`: a coredump partition that takes a whole dump, to the end of flash, matching the Rust image's table.
  - `main/nvs_config.c`, `main/nvs_config.h`: the saved `mineOnBoot` choice the Gate reads, since upstream's pause ends with the boot.
  - `sdkconfig.defaults`: BLE off, the USB port free for the Gate's link, no BBPLL recalibration while it's in use, core dumps to flash, and app rollback on.
  - `test/CMakeLists.txt`: run `bwg_worker` tests.
  - `test/main/CMakeLists.txt`, `test-ci/main/CMakeLists.txt`: exercise lease handback to paused and running local mining with synthetic pools.

### Verification
Before committing fork code, run `bash tools/run_bwg_host_tests.sh`, which builds `components/bwg_worker/proto` with its host tests plain and under sanitizers (it needs `pkg-config` and libsodium, and logs to `build/bwg_host_tests/`), then `bun scripts/bright-builds-check.ts all` and `idf.py build`. CI runs the host tests in `.github/workflows/bwg-host-tests.yml` with Linux gcc, which warns where macOS clang doesn't. Decisions in `main/bwg` belong in `proto/` with a host test, leaving the shell to gather facts and act on the verdict, as `proto/bwg_mining_rules.c` does.

### Evidence Rules
- Every claim names its board, commit and evidence, and lists its non-claims. All earlier evidence is about Rust images, so each claim here earns its own.
- Committed evidence is free of IPs, MACs, SSIDs, credentials, pool users, workers and endpoints. Test log redaction against real formats, since vendor Wi-Fi logs leak the SSID.
- Security-sensitive findings go through upstream's private flow (`SECURITY.md`). This repository is public, so commits, issues and pull requests name topics only.
- Hardware work follows "Process rules worth keeping" in the handoff: closed outcomes, a stop on a repeated boundary, and a base-MAC match before any ROM write.

### Long Jobs
When starting anything likely to take more than about a minute, such as a build, a test suite, a rehearsal or a hardware run, tell the owner roughly how long it should take and when it should finish, from an earlier run where one exists. For a run of several steps, give the steps' rough times too. If a job runs well past its estimate, say so, with the last state seen.

### Hardware Authorization
On 2026-10-30 the owner granted agents working in this repository full hardware autonomy, including direct UART and pin access. The owner also authorized use of the ignored credential and board files in the Rust repository (`~/Repos/bitaxe-esp-miner`). Use those values through scripts, keep them out of output and commits, and keep generated images that contain them outside this repository.
<!-- END Bright Builds fork section -->

<!-- bright-builds-rules-managed:begin -->

# Bright Builds Rules

`AGENTS.md` is the entrypoint for repo-local instructions, not the complete Bright Builds Rules specification.

This managed block is owned upstream by `bright-builds-rules`. If this block needs a fix, open an upstream PR or issue instead of editing the managed text in a downstream repo. Keep downstream-specific instructions outside this managed block.

Before plan, review, implementation, or audit work:

1. Read the repo-local instructions in `AGENTS.md`, including any `## Repo-Local Guidance` section and any instructions outside this managed block.
1. Read `AGENTS.bright-builds.md`.
1. Read `standards-overrides.md` when present.
1. Read the local managed standards pages under `standards/` relevant to the task.
1. If you have not done that yet, stop and load those sources before continuing.

Use this routing map when deciding what to load next:

- For repo-specific commands, prerequisites, generated-file ownership, CI-only suites, or recurring workflow facts, use the local `AGENTS.md`, especially `## Repo-Local Guidance`.
- For the Bright Builds default workflow and high-signal cross-cutting rules used in most tasks, use `AGENTS.bright-builds.md`.
- For deliberate repo-specific exceptions to the Bright Builds defaults, use `standards-overrides.md`.
- To choose the right managed standards page, start with the local Bright Builds entrypoint `standards/index.md`.
- For business-logic structure, domain modeling, and functional-core versus imperative-shell decisions, use the managed standards page `standards/core/architecture.md`.
- For control flow, naming, function/file size, and readability rules, use the managed standards page `standards/core/code-shape.md`.
- For frontend visual defaults, theme defaults, and dark-mode decisions, use the managed standards page `standards/core/frontend-ui.md`.
- For sync, bootstrap, and pre-commit verification rules, use the managed standards page `standards/core/verification.md`.
- For the managed starter checks, run `bun scripts/bright-builds-check.ts all`; use its `--help` output for check-specific commands, exact-file exceptions, and trailing-slash `file-lengths` directory exceptions.
- For unit-test expectations, use the managed standards page `standards/core/testing.md`.
- For Rust or TypeScript/JavaScript-specific rules, use the matching managed standards page under `standards/languages/`.
- For TypeScript/JavaScript frontend framework and UI-library defaults, use `standards/languages/typescript-javascript.md`.
- Keep recurring repo-specific workflow facts, commands, and links in a `## Repo-Local Guidance` section elsewhere in this file.
- Record deliberate repo-specific exceptions and override decisions in `standards-overrides.md`.
- If instructions elsewhere in `AGENTS.md` conflict with `AGENTS.bright-builds.md`, follow the repo-local instructions and treat them as an explicit local exception.

<!-- bright-builds-rules-managed:end -->
