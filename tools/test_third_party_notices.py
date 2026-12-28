"""Tests for tools/third_party_notices.py, run by tools/run_bwg_host_tests.sh."""

import hashlib
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from third_party_notices import (  # noqa: E402
    Component,
    MissingLicence,
    NpmPackage,
    collect_notices,
    licence_files,
    missing_sections,
    unlisted_vendored_files,
    verify_private_archive,
    verify_offline_archive,
    PRIVATE_SCOPE,
    OFFLINE_FILES,
)


class NoticesTestCase(unittest.TestCase):
    def setUp(self) -> None:
        self._temporary = tempfile.TemporaryDirectory()
        self.root = Path(self._temporary.name)
        self.gpl = self.write("LICENSE", "GNU GENERAL PUBLIC LICENSE\nVersion 3, 29 June 2007\n")

    def tearDown(self) -> None:
        self._temporary.cleanup()

    def write(self, relative: str, text: str) -> Path:
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        return path

    def notices(self, components=(), npm_packages=(), extra_notices=()) -> str:
        return collect_notices(
            gpl_licence=self.gpl,
            commit="0123456789abcdef0123456789abcdef01234567",
            source_url="https://example.invalid/source",
            components=list(components),
            npm_packages=list(npm_packages),
            extra_notices=list(extra_notices),
        )


class HeaderTests(NoticesTestCase):
    def test_header_names_gpl_commit_and_source(self) -> None:
        # Act
        text = self.notices()

        # Assert
        header = text.split("GNU GENERAL PUBLIC LICENSE")[0]
        self.assertIn("GPL-3.0", header)
        self.assertIn("0123456789abcdef0123456789abcdef01234567", header)
        self.assertIn("https://example.invalid/source", header)
        self.assertIn("section 15", header)

    def test_includes_full_gpl_text(self) -> None:
        # Act
        text = self.notices()

        # Assert
        self.assertIn("GNU GENERAL PUBLIC LICENSE\nVersion 3, 29 June 2007\n", text)


class ComponentTests(NoticesTestCase):
    def test_third_party_component_licence_appears_under_its_name(self) -> None:
        # Arrange
        self.write("lwip/lwip/COPYING", "Copyright (c) 2001 Swedish Institute\n")
        component = Component("lwip", self.root / "lwip", "third-party")

        # Act
        text = self.notices(components=[component])

        # Assert
        section = text.split("== component lwip ==")[1]
        self.assertIn("Copyright (c) 2001 Swedish Institute", section)

    def test_rejects_third_party_component_without_licence(self) -> None:
        # Arrange
        (self.root / "mystery").mkdir()
        component = Component("mystery", self.root / "mystery", "third-party")

        # Act / Assert
        with self.assertRaisesRegex(MissingLicence, "mystery"):
            self.notices(components=[component])

    def test_project_component_needs_no_licence(self) -> None:
        # Arrange
        (self.root / "bwg_worker").mkdir()
        component = Component("bwg_worker", self.root / "bwg_worker", "project")

        # Act
        text = self.notices(components=[component])

        # Assert
        self.assertNotIn("bwg_worker", text)


class NpmTests(NoticesTestCase):
    def test_rejects_npm_package_without_licence_file(self) -> None:
        # Arrange
        (self.root / "node_modules/zone.js").mkdir(parents=True)
        package = NpmPackage("zone.js", "0.15.0", self.root / "node_modules/zone.js", "MIT")

        # Act / Assert
        with self.assertRaisesRegex(MissingLicence, "zone.js"):
            self.notices(npm_packages=[package])


class LicenceSearchTests(NoticesTestCase):
    def test_licence_search_skips_test_directories(self) -> None:
        # Arrange
        self.write("component/test/LICENSE", "test fixture licence\n")
        self.write("component/LICENSE.md", "the component's licence\n")

        # Act
        found = licence_files(self.root / "component")

        # Assert
        self.assertEqual(found, [self.root / "component/LICENSE.md"])

    def test_licence_search_reaches_two_levels(self) -> None:
        # Arrange
        self.write("component/a/b/COPYING", "two levels down\n")
        self.write("component/a/b/c/COPYING", "three levels down\n")

        # Act
        found = licence_files(self.root / "component")

        # Assert
        self.assertEqual(found, [self.root / "component/a/b/COPYING"])


class VendoredTests(NoticesTestCase):
    def test_rejects_unlisted_file_with_copyright_header(self) -> None:
        # Arrange
        self.write("components/stratum/base58.c", "/*\n * Copyright 2012-2014 Luke Dashjr\n */\nint x;\n")

        # Act
        unlisted = unlisted_vendored_files(self.root, ["components/stratum/base58.c"], "")

        # Assert
        self.assertEqual(unlisted, ["components/stratum/base58.c"])

    def test_accepts_file_named_in_vendored_notices(self) -> None:
        # Arrange
        self.write("components/stratum/base58.c", "/* Copyright 2012-2014 Luke Dashjr */\n")
        vendored = "Files: components/stratum/base58.c\n"

        # Act
        unlisted = unlisted_vendored_files(self.root, ["components/stratum/base58.c"], vendored)

        # Assert
        self.assertEqual(unlisted, [])

    def test_rejects_unlisted_font(self) -> None:
        # Arrange
        (self.root / "assets").mkdir()
        (self.root / "assets/Face.woff2").write_bytes(b"wOF2")

        # Act
        unlisted = unlisted_vendored_files(self.root, ["assets/Face.woff2"], "")

        # Assert
        self.assertEqual(unlisted, ["assets/Face.woff2"])

    def test_rejects_unlisted_converted_font(self) -> None:
        # Arrange
        self.write("main/images/fonts/ui_font_Face40.c", "/*\n * Size: 40 px\n * Opts: --bpp 1 --size 40 --font Face.ttf --format lvgl\n */\n")

        # Act
        unlisted = unlisted_vendored_files(self.root, ["main/images/fonts/ui_font_Face40.c"], "")

        # Assert
        self.assertEqual(unlisted, ["main/images/fonts/ui_font_Face40.c"])

    def test_ignores_copyright_in_running_text(self) -> None:
        # Arrange
        self.write("tools/example.py", 'TEXT = "Copyright (c) 2001 Someone"\n')

        # Act
        unlisted = unlisted_vendored_files(self.root, ["tools/example.py"], "")

        # Assert
        self.assertEqual(unlisted, [])


class RequiredSectionTests(NoticesTestCase):
    def test_missing_sections_names_absent_ones(self) -> None:
        # Arrange
        text = "\n== component lwip ==\nlicence\n== npm tailwindcss 4.3.2 ==\nlicence\n"

        # Act
        missing = missing_sections(text, ["== component lwip ==", "== npm tailwindcss ", "== component mbedtls =="])

        # Assert
        self.assertEqual(missing, ["== component mbedtls =="])


class PrivateArchiveTests(NoticesTestCase):
    def setUp(self) -> None:
        super().setUp()
        self.commit = "a" * 40
        self.url = f"https://github.com/bright-builds-llc/bitaxe-esp-miner-c/tree/{self.commit}"
        self.write("archive/COMMIT", self.commit)
        self.write("archive/SOURCE.txt", "Isolated regtest preflight only. This image has no production authorization.\n"
                                         f"Source {self.url}\n")
        self.write("archive/THIRD_PARTY_NOTICES.txt", "complete notices")
        self.write("archive/dependencies.lock", "pinned")
        self.write("dependencies.lock", "pinned")
        for name in ("esp-miner.bin", "esp-miner.elf", "bootloader/bootloader.bin", "partition_table/partition-table.bin", "sdkconfig"):
            self.write("archive/" + name, name)
            self.write("build/" + name, name)

    def verify(self) -> None:
        verify_private_archive(self.root / "archive", self.root / "build", self.root,
                               self.commit, self.url, "complete notices")

    def test_matching_private_handoff(self) -> None:
        self.verify()

    def test_rejects_different_revision(self) -> None:
        self.write("archive/COMMIT", "b" * 40)
        with self.assertRaisesRegex(MissingLicence, "commit mismatch"):
            self.verify()

    def test_requires_private_scope(self) -> None:
        self.write("archive/SOURCE.txt", f"Source {self.url}\n")
        with self.assertRaisesRegex(MissingLicence, "isolated-regtest"):
            self.verify()

    def test_rejects_truncated_notices_without_repairing_them(self) -> None:
        # Arrange
        path = self.write("archive/THIRD_PARTY_NOTICES.txt", "incomplete")

        # Act / Assert
        with self.assertRaisesRegex(MissingLicence, "notices differ"):
            self.verify()
        self.assertEqual(path.read_text(), "incomplete")

    def test_rejects_replaced_lock(self) -> None:
        self.write("archive/dependencies.lock", "other lock")
        with self.assertRaisesRegex(MissingLicence, "dependencies differ"):
            self.verify()

    def test_rejects_mismatched_elf(self) -> None:
        self.write("archive/esp-miner.elf", "stale")
        with self.assertRaisesRegex(MissingLicence, "esp-miner.elf"):
            self.verify()


class OfflineSourceTests(NoticesTestCase):
    def setUp(self) -> None:
        super().setUp()
        self.project = self.root / "tree"
        self.archive = self.root / "private"
        self.write("tree/dependencies.lock", "pinned")
        self.write("tree/app.c", "source")
        self.git("init", "-q")
        self.git("add", "-f", ".")
        self.git("-c", "user.email=builder@example.invalid", "-c", "user.name=Fixture",
                 "commit", "--no-gpg-sign", "-qm", "fixture")
        self.commit = self.git("rev-parse", "HEAD").decode().strip()
        self.tree = self.git("rev-parse", "HEAD^{tree}").decode().strip()
        for name in OFFLINE_FILES:
            self.write("private/" + name, name)
        self.write("private/COMMIT", self.commit)
        self.write("private/dependencies.lock", "pinned")
        self.set_source(self.git("archive", "--format=tar", self.commit))
        elf = hashlib.sha256((self.archive / "esp-miner.elf").read_bytes()).digest()
        (self.archive / "esp-miner.bin").write_bytes(
            bytes(176) + elf + self.commit.encode() + b"regtest.bitaxe.brightbuildsllc.us\0")
        self.seal()

    def git(self, *args: str) -> bytes:
        return subprocess.check_output(["git", *args], cwd=self.project)

    def set_source(self, content: bytes) -> None:
        (self.root / "SOURCE.tar").write_bytes(content)
        self.source_hash = hashlib.sha256(content).hexdigest()
        self.write("private/SOURCE.txt", f"{PRIVATE_SCOPE}\nSource ../SOURCE.tar\nLocal source commit {self.commit}\n"
                   f"Local tree {self.tree}\nSource archive SHA-256 {self.source_hash}\n")

    def seal(self) -> None:
        entries = [f"{hashlib.sha256((self.archive / f).read_bytes()).hexdigest()}  {f}\n"
                   for f in sorted(OFFLINE_FILES)]
        listing = self.write("private/SHA256SUMS", "".join(entries))
        self.inventory = hashlib.sha256(listing.read_bytes()).hexdigest()

    def verify(self) -> None:
        verify_offline_archive(self.archive, self.archive, self.project, self.commit, "../SOURCE.tar",
                               "THIRD_PARTY_NOTICES.txt", self.source_hash, self.inventory)

    def test_exact_source_tar(self) -> None:
        self.verify()

    def test_existing_url_rule_is_unchanged(self) -> None:
        with self.assertRaisesRegex(MissingLicence, "exact firmware source URL"):
            verify_private_archive(self.archive, self.archive, self.project, self.commit, "../SOURCE.tar",
                                   "THIRD_PARTY_NOTICES.txt")

    def test_changed_source(self) -> None:
        self.write("SOURCE.tar", "substitution")
        with self.assertRaisesRegex(MissingLicence, "source archive digest"):
            self.verify()

    def test_resealed_unrelated_tar_cannot_match_the_git_commit(self) -> None:
        self.set_source(b"other source")
        self.seal()
        with self.assertRaisesRegex(MissingLicence, "does not reproduce"):
            self.verify()

    def test_dirty_build_tree(self) -> None:
        self.write("tree/app.c", "changed")
        with self.assertRaisesRegex(MissingLicence, "exact clean checkout"):
            self.verify()

    def test_replaced_application(self) -> None:
        self.write("private/esp-miner.bin", "replaced")
        with self.assertRaisesRegex(MissingLicence, "inventory mismatch"):
            self.verify()

    def test_resealed_unbound_image(self) -> None:
        self.write("private/esp-miner.bin", "unbound")
        self.seal()
        with self.assertRaisesRegex(MissingLicence, "application identity"):
            self.verify()

    def test_resealed_wrong_notices(self) -> None:
        self.write("private/THIRD_PARTY_NOTICES.txt", "stale")
        self.seal()
        with self.assertRaisesRegex(MissingLicence, "notices differ"):
            self.verify()

    def test_wrong_inventory_pin(self) -> None:
        self.inventory = "0" * 64
        with self.assertRaisesRegex(MissingLicence, "inventory digest"):
            self.verify()

    def test_incomplete_inventory(self) -> None:
        listing = self.archive / "SHA256SUMS"
        listing.write_bytes(listing.read_bytes().split(b"\n", 1)[1])
        self.inventory = hashlib.sha256(listing.read_bytes()).hexdigest()
        with self.assertRaisesRegex(MissingLicence, "incomplete"):
            self.verify()

    def test_source_symlink(self) -> None:
        tar = self.root / "SOURCE.tar"
        tar.rename(self.root / "other")
        tar.symlink_to("other")
        with self.assertRaisesRegex(MissingLicence, "regular file"):
            self.verify()


if __name__ == "__main__":
    unittest.main()
