#!/usr/bin/env bun
// Export a modified source tree for private rehearsal. Never edit the default checkout.
import { execFileSync } from "node:child_process";
import { lstatSync, mkdirSync, readFileSync, readdirSync, realpathSync, rmSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { createHash } from "node:crypto";
import { gunzipSync } from "node:zlib";

const root = resolve(import.meta.dir, "..");
const ui = "main/http_server/axe-os/src";
const layout = ui + "/app/layout/styles/layout";
const excluded = [
  ui + "/assets/fonts/Nippo-Regular.woff2",
  "main/images/fonts/ui_font_AngelWish40.c",
  "main/images/fonts_originals/AngelWish.ttf",
  "main/http_server/axe-os/Angel Wish License.pdf",
];
const forbidden = /nippo|angel[ _-]?wish/i;

function git(args: string[], cwd = root): Buffer {
  return execFileSync("git", args, { cwd, maxBuffer: 128 * 1024 * 1024 });
}

function exportTree(repo: string, revision: string, path: string, exclusions: string[] = []) {
  const paths = exclusions.map((entry) => ":(exclude)" + entry);
  const input = git(["archive", "--format=tar", revision, "--", ".", ...paths], repo);
  execFileSync("tar", ["-xf", "-", "-C", path], { input });
}

function edit(dir: string, relative: string, pattern: RegExp, replacement = "") {
  const path = join(dir, relative);
  if (realpathSync(path) !== path) throw new Error("Unexpected source link in " + relative);
  const before = readFileSync(path, "utf8");
  const matches = before.match(pattern);
  if (matches?.length !== 1) throw new Error("Review profile substitutions for " + relative);
  writeFileSync(path, before.replace(pattern, replacement));
}

function replaceFonts(dir: string) {
  edit(dir, "main/CMakeLists.txt", /^ +"images\/fonts\/ui_font_AngelWish40\.c"\n/gm);
  edit(dir, "main/screen.c", /^extern const lv_font_t ui_font_AngelWish40;\n/gm);
  edit(dir, "main/screen.c", /15, 31, 105, 42, &ui_font_AngelWish40, "Bitaxe", LV_TEXT_ALIGN_LEFT/g,
    '15, 43, 105, 18, &ui_font_OpenSansBold14, "Bitaxe", LV_TEXT_ALIGN_CENTER');
  edit(dir, "test/main/test_headless_boot.c", /^const lv_font_t ui_font_AngelWish40 = \{0\};\n/gm);
  edit(dir, ui + "/styles.scss", /^@font-face \{\n +font-family: 'Nippo-Regular';[^}]*\}\n\n/gm);
  edit(dir, ui + "/index.html", /^ +<link rel="prefetch" href="\/assets\/fonts\/Nippo-Regular\.woff2"[^>]*>\n/gm);
  for (const name of ["_theme.scss", "_axe-os.scss"]) {
    edit(dir, layout + "/" + name, /--font-family: 'Nippo-Regular';/g, "--font-family: system-ui, sans-serif;");
  }
}

function updateNotices(dir: string) {
  const path = "reference/notices/vendored.txt";
  for (const name of ["Nippo", "Angel Wish"]) {
    edit(dir, path, new RegExp("^-{3} " + name + " ---\\n(?:[^\\n]+\\n)+", "gm"));
  }
  edit(dir, "reference/README.md", /^## Inherited fonts\n[\s\S]*?(?=^## |(?![\s\S]))/gm,
    "## System font profile\n\nThis modified tree uses system UI text and the existing Open Sans bitmap. See PROFILE.txt.\n\n");
  edit(dir, "AGENTS.md", /^- \*\*Upstream fonts .*Nippo.*Angel Wish.*$/gm,
    "- This private source export uses the system font profile described in PROFILE.txt.");
  edit(dir, "TASKS.md", /^- `task-upstream-font-licences`: Nippo and Angel Wish.*\n/gm);
}

/** Scan the clean export, including nested submodule sources, before building in a separate copy. */
export function checkInventory(dir: string) {
  for (const entry of readdirSync(dir, { withFileTypes: true, recursive: true })) {
    const path = join(entry.parentPath, entry.name);
    const unlisted = /\.(woff2?|otf|ttf)$/i.test(entry.name) && entry.name !== "primeicons.woff2";
    if (entry.name === ".git" || forbidden.test(entry.name) || unlisted) throw new Error("Unexpected source file: " + entry.name);
    if (entry.isFile() && forbidden.test(readFileSync(path, "latin1"))) {
      throw new Error("Inherited font reference in " + entry.name);
    }
  }
}

/** Stage one exact local Git revision with its pinned submodules, refusing existing destinations. */
export function stage(commit: string, destination: string) {
  if (!/^[a-f0-9]{40}$/.test(commit) || git(["cat-file", "-t", commit]).toString().trim() !== "commit") {
    throw new Error("Expected a full firmware commit SHA");
  }
  mkdirSync(destination, { mode: 0o700 });
  const dir = realpathSync(destination);
  try {
    exportTree(root, commit, dir, [...excluded, "tools/stage_system_fonts.ts", "tools/stage_system_fonts.test.ts"]);
    const submodules = git(["ls-tree", "-r", commit]).toString().split("\n").filter((line) => line.startsWith("160000 "));
    if (submodules.length !== 2) throw new Error("Review the submodule set");
    for (const line of submodules) {
      const [ref, relative] = line.split("\t");
      const path = join(dir, relative);
      if (!lstatSync(path).isDirectory() || realpathSync(path) !== path) throw new Error("Invalid submodule directory");
      exportTree(join(root, relative), ref.split(" ")[2], path);
    }
    replaceFonts(dir);
    updateNotices(dir);
    writeFileSync(join(dir, "version.txt"), "system-fonts-" + commit.slice(0, 12) + "\n", { flag: "wx" });
    writeFileSync(join(dir, "PROFILE.txt"), [
      "Private modified source only. No authorization to distribute or install.",
      "Base firmware commit " + commit,
      "AxeOS uses system-ui. The stats label uses the existing Open Sans Bold 14 bitmap.",
      "Only the exported tree contains these changes. The base commit alone cannot reproduce them.",
      ...submodules, "",
    ].join("\n"), { flag: "wx" });
    checkInventory(dir);
  } catch (error) {
    rmSync(dir, { recursive: true });
    throw error;
  }
}

/** Check the source and actual emitted web payload, firmware, symbol table and notices together. */
export function checkBuild(source: string, output: string, web: string) {
  checkInventory(source);
  const app = readFileSync(join(output, "esp-miner.bin"));
  const version = readFileSync(join(source, "version.txt"), "utf8").trim();
  if (!/^system-fonts-[0-9a-f]{12}$/.test(version) || !app.subarray(48, 80).includes(version)) {
    throw new Error("Wrong image profile");
  }
  const commit = readFileSync(join(source, "PROFILE.txt"), "utf8").match(/^Base firmware commit ([0-9a-f]{40})$/m)?.[1];
  if (!commit || !version.endsWith(commit.slice(0, 12))) throw new Error("Wrong source revision");
  for (const path of excluded) {
    const original = git(["show", commit + ":" + path]);
    if (app.includes(original)) throw new Error("Inherited file embedded in image");
  }
  const elf = join(output, "esp-miner.elf");
  const digest = createHash("sha256").update(readFileSync(elf)).digest();
  if (!app.subarray(176, 208).equals(digest)) throw new Error("ELF does not match the application");
  const symbols = execFileSync("xtensa-esp-elf-nm", ["-g", "--defined-only", elf], { encoding: "utf8", maxBuffer: 8_388_608 });
  if (forbidden.test(symbols) || !symbols.includes(" ui_font_OpenSansBold14")) throw new Error("Unexpected display font");
  const notices = readFileSync(join(output, "THIRD_PARTY_NOTICES.txt"), "utf8");
  if (forbidden.test(notices) || !notices.includes("--- Open Sans Bold ---") || !notices.includes("--- PrimeIcons ---")) {
    throw new Error("Unexpected font notices");
  }
  let systemFont = false;
  for (const file of readdirSync(web, { recursive: true, encoding: "utf8" })) {
    if (forbidden.test(file)) throw new Error("Unexpected web asset");
    if (!file.endsWith(".gz")) continue;
    const packed = readFileSync(join(web, file));
    if (!app.includes(packed)) throw new Error("AxeOS file missing from the image: " + file);
    const bytes = gunzipSync(packed);
    if (forbidden.test(bytes.toString("latin1"))) throw new Error("Inherited web font reference");
    if (file.endsWith(".css.gz") && /--font-family:\s*system-ui,\s*sans-serif/.test(bytes.toString())) systemFont = true;
  }
  if (!systemFont) throw new Error("System font CSS missing");
}

if (import.meta.main) {
  const args = process.argv.slice(2);
  if (args.length === 2) stage(args[0], args[1]);
  else if (args.length === 4 && args[0] === "--check") checkBuild(args[1], args[2], args[3]);
  else throw new Error("Usage: bun tools/stage_system_fonts.ts COMMIT NEW_DIRECTORY | --check SOURCE OUTPUT WEB_DIST");
}
