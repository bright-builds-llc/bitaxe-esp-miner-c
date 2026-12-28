import { expect, test } from "bun:test";
import { execFileSync } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

import { checkInventory, stage } from "./stage_system_fonts.ts";

function temporary(run: (dir: string) => void) {
  const dir = mkdtempSync(join(tmpdir(), "bwg-font-check-"));
  try {
    run(dir);
  } finally {
    rmSync(dir, { recursive: true });
  }
}

const commit = execFileSync("git", ["rev-parse", "HEAD"], { cwd: import.meta.dir, encoding: "utf8" }).trim();

test("exports only the private profile and preserves the other notices", () => {
  temporary((dir) => {
    // Arrange
    const source = join(dir, "source");
    const text = (relative: string) => readFileSync(join(source, relative), "utf8");

    // Act
    stage(commit, source);

    // Assert
    expect(existsSync(join(source, ".git"))).toBe(false);
    expect(text("version.txt")).toContain(commit.slice(0, 12));
    expect(text("main/screen.c")).toContain('&ui_font_OpenSansBold14, "Bitaxe"');
    expect(text("test/main/test_headless_boot.c")).toContain("ui_font_OpenSansBold14");
    expect(text("reference/notices/vendored.txt")).toContain("--- Open Sans Bold ---");
    expect(text("reference/notices/vendored.txt")).toContain("--- Mozilla CA certificate bundle ---");
    for (const theme of ["_axe-os.scss", "_theme.scss"]) {
      const path = "main/http_server/axe-os/src/app/layout/styles/layout/" + theme;
      expect(text(path)).toContain("--font-family: system-ui, sans-serif");
    }
  });
}, 30_000);

test("refuses to overwrite or remove an existing destination", () => {
  temporary((dir) => {
    // Arrange
    const marker = join(dir, "marker");
    writeFileSync(marker, "keep");

    // Act / Assert
    expect(() => stage(commit, dir)).toThrow();
    expect(readFileSync(marker, "utf8")).toBe("keep");
  });
});

test("rejects an inherited prefetch even if its font file is gone", () => {
  temporary((dir) => {
    writeFileSync(join(dir, "index.html"), '<link href="Nippo-Regular.woff2">');
    expect(() => checkInventory(dir)).toThrow("Inherited font reference");
  });
});

test("rejects an unused original font in the source tree", () => {
  temporary((dir) => {
    writeFileSync(join(dir, "AngelWish.ttf"), "");
    expect(() => checkInventory(dir)).toThrow("Unexpected source file");
  });
});

test("rejects a Git tree masquerading as a source commit", () => {
  temporary((dir) => {
    // Arrange
    const tree = execFileSync("git", ["rev-parse", "HEAD^{tree}"], { cwd: import.meta.dir, encoding: "utf8" }).trim();
    const output = join(dir, "source");

    // Act / Assert
    expect(() => stage(tree, output)).toThrow("Expected a full firmware commit SHA");
    expect(existsSync(output)).toBe(false);
  });
});
