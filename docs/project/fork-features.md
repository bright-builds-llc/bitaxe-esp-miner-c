# Bright Builds fork features

This manifest compares the firmware in this tree with [ESP-Miner at 9024420a](https://github.com/bitaxeorg/ESP-Miner/commit/9024420af7a65daf5d787698fb698c98c30618d0), the last upstream merge base. A listing describes source behavior. Check the linked evidence before assuming a particular board or release has it.

## On the miner

| Feature               | What changes                                                                                                        | Source or checks                                                                                    |
| --------------------- | ------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| System heartbeat      | A selectable indicator tracks power and fan task progress on all shared displays.                                   | [Settings and signals](#system-heartbeat)                                                           |
| OLED transfers        | Sends changed pages, bounds synchronous I²C writes and recovers after missing callbacks or failed writes.           | [Transfer tests](../../test/oled_flush/README.md)                                                   |
| Local mining controls | Adds a persistent mining-on-boot choice and reports mining activity and pause reason separately.                    | [System API](../../main/http_server/openapi.yaml)                                                   |
| Restart protection    | Pauses after repeated abnormal boots, backs off after failed local starts and holds repeated failures until resume. | [Boot guard](../../main/bwg/bwg_boot_guard.c) and [restart guard](../../main/bwg/bwg_local_guard.c) |
| Trial updates         | Confirms a new application after startup checks. Rollback needs a compatible bootloader and another valid slot.     | [Startup checks](../../main/bwg/bwg_mark_valid.c)                                                   |
| Fault handling        | Adds a panic cutoff and stores core dumps in a dedicated flash partition. Treat dumps as sensitive.                 | [Cutoff](../../main/bwg/bwg_panic_cutoff.c) and [partitions](../../partitions.csv)                  |

## Provisioned builds and tooling

| Feature                   | What changes                                                                                                                                                                                     | Source or checks                                                                                                                          |
| ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------- |
| Bitcoin Work Gate         | Adds persistent device identity, USB onboarding, proof of possession, signed work leases and evidence of work. Requires matching trust and capabilities.                                         | [Worker](../../components/bwg_worker/) and [integration evidence](gate-integration-evidence.md)                                           |
| Lease controls            | Isolates the lease pool, exits stalled sessions, applies board limits and stops dispatch on revocation. Verifies cooling and restores local control.                                             | [Stop design](revocation-design.md) and [handback tests](../../test/main/test_bwg_handback.c)                                             |
| Stratum and telemetry     | Tracks V2 job provenance, connection and share timing, and WebSocket delivery.                                                                                                                   | [Mining integration](../../main/bwg/bwg_mining.c) and [cadence checks](../../main/bwg/bwg_telemetry_cadence.c)                            |
| Optional fleet monitoring | Adds USB pairing and read-only outbound reporting. Builds with a pinned relay synchronize time and require TLS for V1 leases.                                                                    | [Monitoring and opt-in](monitoring-relay.md)                                                                                              |
| Build and release         | Disables BLE, reserves USB for Gate communications, installs AxeOS from its lockfile and adds reference image, source and notice checks. An optional system-font build replaces inherited fonts. | [Defaults](../../sdkconfig.defaults), [reference inputs](../../reference/README.md) and [font staging](../../tools/stage_system_fonts.ts) |

## System heartbeat

In AxeOS, open **Settings → Display → System heartbeat**, choose a style and save. It takes effect at the next screen update and persists across restarts. Choose **Off** to hide the indicator, including its warning. It respects display sleep. The factory self-test runs its own control sequence and suppresses the indicator.

| System API `displayHeartbeat` | Style                      |
| ----------------------------- | -------------------------- |
| 0                             | Off                        |
| 1                             | Rotating spinner (default) |
| 2                             | Breathing dot              |
| 3                             | Traveling dot              |
| 4                             | Pixel heartbeat            |
| 5                             | Wave                       |
| 6                             | Spiral                     |
| 7                             | Barred spiral galaxy       |

Wave travels across the tile. Spiral has one winding arm. Barred spiral galaxy draws two opposing arms joined by a rotating bar. The OLED uses bright strokes on the same background as the status text.

**Refresh rate** sets the target number of animation samples per second. Automatic targets 30 FPS on the SSD1306, SSD1309, SH1107 and ST7789 displays and 10 FPS on full-frame fallback displays. You can select 2, 5, 10, 15, 20 or 30 FPS. Actual frame delivery depends on load. Identical pixels need no new write.

**Animation speed** sets the time for one visual cycle. Slow takes 2.4 seconds, Normal takes 1.6 seconds and Fast takes 1 second. The [pixel renderer](../../main/heartbeat_pixels.h) draws an 8×8 tile, doubled on large displays. Changing the sample rate leaves the cycle duration alone.

Read the integer fields with `GET /api/system/info` and write them with `PATCH /api/system`. A saved `displayHeartbeat` takes precedence over [`HEARTBEAT_DEFAULT`](../../main/display_heartbeat.h). Set `heartbeatFps` to 0 for Automatic or an explicit rate above. Set `heartbeatSpeed` to 0, 1 or 2 for Slow, Normal or Fast. Defaults are Automatic and Normal.

- **Dash** means the display is waiting for initial reports. Each control has up to 15 seconds to start.
- **Motion** means the display is refreshing and both controls have reported within their deadlines. The screen checks health every half second, including at zero hashrate. This does not measure mining, pool connectivity, fan speed or sensor accuracy.
- **Flashing !** means a report is overdue. Both tasks normally have three seconds. Power management allows eight seconds between overheat cooling checks and up to 30 seconds during ASIC transitions. Motion resumes when both controls report fresh progress.
- **Frozen frame** means the visible updates have stopped. A display or bus fault can look like a stalled controller. Check AxeOS uptime and logs before diagnosing the device.

The [shared overlay](../../main/display_heartbeat.c) is observational. It never restarts the miner or changes power and fan settings. [Emulator checks](../../test/main/test_headless_boot.c) cover paused operation, missed deadlines and display behavior.

## Maintaining the manifest

Update the relevant row and its evidence link with each fork change. At each upstream merge, refresh the base above, compare `git diff --stat 9024420a HEAD` using the new base and remove features upstream now supplies. Git history preserves earlier versions. [Sync policy](../../AGENTS.md#sync-policy) tracks individual upstream files. [Open tasks](../../TASKS.md) and [upstream proposals](upstream-candidates.md) track work outside this inventory.
