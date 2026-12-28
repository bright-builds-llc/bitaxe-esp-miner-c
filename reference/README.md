# Reference image inputs

`tools/build_reference_image.sh` builds the reference image, the one the owner's signed firmware
package carries, from a pushed commit. Everything it reads is in this tree, so the commit is the
image's Corresponding Source.

- `trust/`: the deployment trust and the two boards' signed capabilities that the image embeds. They
  hold only public keys and owner-signed claims. The capabilities name the firmware version, the
  board and the Worker Serial manifest, not a commit, so they can sit in the tree they describe. A
  new firmware version needs new capabilities, signed by the owner and committed here, before its
  build.
- `notices/`: the MIT notice for content moved from the Rust implementation, the terms of code and
  fonts vendored into the tree, the npm dev packages whose code still ships in the web UI, and the
  sections every notices file must hold. `tools/third_party_notices.py` reads them all.

Before an image goes to anyone but the owner, publish its source release: tag the commit, and put
the build's `SOURCE.txt`, `dependencies.lock` and `THIRD_PARTY_NOTICES.txt` beside the image, where
whoever receives the image can find them. Keep the commit and the release reachable for as long as
the image is offered.

## Inherited fonts

Two fonts the image carries come from upstream, and their terms may not allow the image to be
redistributed with them. The owner accepted this as a known risk on 2026-11-20, inheriting
upstream's position, since upstream's releases ship both the same way:

- Nippo (`main/http_server/axe-os/src/assets/fonts/Nippo-Regular.woff2`), the web UI's typeface, is
  under the ITF Free Font License v2.0, which permits use but forbids redistributing the font files
  or converting their format without the foundry's consent. The image carries the file itself.
- Angel Wish draws the "Bitaxe" logo on the display from seven glyphs converted to a bitmap
  (`main/images/fonts/ui_font_AngelWish40.c`). Its file (`main/images/fonts_originals/AngelWish.ttf`)
  says "All rights reserved" by Stringlabs and names no licence. A source release carries that file
  whole.

`notices/vendored.txt` records both, which grants nothing. `task-upstream-font-licences` in
`TASKS.md` tracks revisiting them: replace them (Angel Wish needs only seven glyphs; Nippo changes
the web UI's look, so it belongs upstream), ask the rights holders, or take advice.

## Check a private regtest archive before removing the build tree

Keep the original clean firmware checkout and build directory available. From the repository
containing the verifier, set `TREE` to that checkout, `BUILD` to its ESP-IDF build directory
and `ARCHIVE` to the private archive. Use the revision recorded in the candidate manifest for
`COMMIT`. Run this check before discarding the checkout or its installed UI dependencies.

```bash
python3 tools/third_party_notices.py \
  --build-dir "$BUILD" --web-dir "$TREE/main/http_server/axe-os" \
  --commit "$COMMIT" \
  --source-url "https://github.com/bright-builds-llc/bitaxe-esp-miner-c/tree/$COMMIT" \
  --verify-private-archive "$ARCHIVE"
```

This read-only check regenerates notices in memory and compares them with the archive. It checks
the private-use statement, source URL, revision, dependency lock, app, ELF, bootloader, partition
table and SDK configuration against that build. Verify archive digests, embedded trust, board
capabilities and recovery compatibility separately. A pass gives no distribution clearance.
The inherited fonts above still require review.

## Private system-font rehearsal

This opt-in source export uses the system UI font stack and the existing Open Sans Bold 14
bitmap for the display label. It excludes the two inherited font assets described above, their
converted logo and the separate license document. It edits only a new export, keeps the other
font notices and gives this build its own version. The checkout and the normal image stay intact.

Use an existing empty private directory for `WORK` and the approved ESP-IDF dependency lock for
`LOCK`, both absolute paths. Start in the firmware repository with ESP-IDF 6.1, Bun and Node 22
or later available. The base commit and pinned submodules must be available locally.

```bash
set -euo pipefail
umask 077
base=$(git rev-parse HEAD)
src="$WORK/source"
tree="$WORK/tree"
build="$WORK/build"
bun tools/stage_system_fonts.ts "$base" "$src"
cp -R "$src" "$tree"
git -C "$tree" init --quiet
git -C "$tree" add -A
cp "$LOCK" "$tree/dependencies.lock"
(
  cd "$tree"
  unset BWG_TRUST_DIR GITHUB_ACTIONS
  idf.py -B "$build" -D SDKCONFIG="$build/sdkconfig" -D BWG_RELAY_HOST= build
  cmp dependencies.lock "$LOCK"
  python3 tools/third_party_notices.py --build-dir "$build" --web-dir "$tree/main/http_server/axe-os" \
    --commit "$base (base with system-font profile modifications)" --source-url ../source/ \
    --output "$build/THIRD_PARTY_NOTICES.txt"
)
bun tools/stage_system_fonts.ts --check "$src" "$build" "$tree/main/http_server/axe-os/dist/axe-os"
```

The temporary Git index lets the notice generator enumerate the source. Keep the clean modified
`source/` directory alongside the results. The base commit alone omits the profile changes.
The check compares the version, ELF digest and font symbols, embedded web files, system CSS and
generated notices. Run `bun test tools/stage_system_fonts.test.ts` for staging regression tests.

This image is **unprovisioned**. A provisioned image requires an exact source commit. Monitoring
requires provisioning. Keep both off for this export. Do not flash, sign, distribute or use it
as the admitted regtest image. Separate review of the modified source, notices, display and
provisioning remains open.
