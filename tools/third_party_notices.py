#!/usr/bin/env python3
"""Writes the notices that go with a reference image: the GPL, and every built component's and
bundled npm package's licence, so a distributed binary carries what its licences ask for.

Usage: third_party_notices.py --build-dir DIR --web-dir DIR --commit SHA --source-url URL
       (--output FILE | --verify-private-archive DIR |
        --verify-offline-archive DIR --source-sha256 HEX --inventory-sha256 HEX)
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Literal, Optional

Origin = Literal["esp-idf", "project", "third-party"]

LICENCE_PREFIXES = ("license", "licence", "copying", "notice")
SKIPPED_DIRECTORIES = {"test", "tests", "test_apps", "examples", "docs", "node_modules", ".git"}
SEARCH_DEPTH = 2
FONT_SUFFIXES = {".woff", ".woff2", ".ttf", ".otf"}
HEADER_LINES = 40
COPYRIGHT_HEADER = re.compile(r"^\s*(?:/\*+|\*|//|#|<!--)?\s*(?:Copyright\b|SPDX-FileCopyrightText|SPDX-License-Identifier)", re.IGNORECASE)
# lv_font_conv records its source font in an "Opts:" line, and the converted glyphs keep that font's licence.
CONVERTED_FONT = re.compile(r"^\s*\*?\s*Opts:.*--font\s")
PRIVATE_SCOPE = "Isolated regtest preflight only. This image has no production authorization."


@dataclass(frozen=True)
class Component:
    name: str
    directory: Path
    origin: Origin


@dataclass(frozen=True)
class NpmPackage:
    name: str
    version: str
    directory: Path
    declared_licence: Optional[str]


class MissingLicence(Exception):
    """A third-party component or npm package that ships no licence we can pass on."""


def licence_files(directory: Path) -> list[Path]:
    """Licence-like files in a directory and up to two levels below it, skipping test and example trees."""
    found: list[Path] = []
    pending = [(directory, 0)]
    while pending:
        current, depth = pending.pop()
        for entry in current.iterdir():
            if entry.is_dir():
                if depth < SEARCH_DEPTH and entry.name.lower() not in SKIPPED_DIRECTORIES:
                    pending.append((entry, depth + 1))
            elif entry.name.lower().startswith(LICENCE_PREFIXES):
                found.append(entry)
    return sorted(found)


def unlisted_vendored_files(project: Path, tracked: list[str], vendored_text: str) -> list[str]:
    """Tracked files that carry a copyright header or are fonts, and that the vendored notices don't name."""
    unlisted = []
    for relative in tracked:
        path = project / relative
        if path.suffix.lower() in FONT_SUFFIXES:
            needs_notice = True
        else:
            lines = path.read_text(errors="replace").splitlines()[:HEADER_LINES]
            needs_notice = any(COPYRIGHT_HEADER.match(line) or CONVERTED_FONT.match(line) for line in lines)
        if needs_notice and relative not in vendored_text:
            unlisted.append(relative)
    return unlisted


def missing_sections(text: str, required: list[str]) -> list[str]:
    """Required section headings (or heading prefixes) that no `== ... ==` line of the notices starts with."""
    headings = [line for line in text.splitlines() if line.startswith("== ")]
    return [wanted for wanted in required if not any(heading.startswith(wanted) for heading in headings)]


def _header(commit: str, source_url: str) -> str:
    return (
        "Third-party notices for the Bitaxe ESP-Miner reference image (Bright Builds fork)\n\n"
        f"This firmware is free software under the GNU General Public License, version 3 (GPL-3.0),\n"
        f"built from commit {commit}. Its Corresponding Source is at:\n{source_url}\n"
        "It comes with no warranty; see section 15 of the licence below.\n"
        "The licences of the components and packages built into it follow the GPL's text.\n\n"
    )


def _section(title: str, files: list[Path]) -> str:
    texts = [f"--- {path.name} ---\n{path.read_text(errors='replace').rstrip()}\n" for path in files]
    return f"\n== {title} ==\n" + "".join(texts)


def _component_section(component: Component) -> str:
    files = licence_files(component.directory)
    if files:
        return _section(f"component {component.name}", files)
    if component.origin == "third-party":
        raise MissingLicence(f"third-party component {component.name} has no licence file")
    return ""


def _npm_section(package: NpmPackage) -> str:
    title = f"npm {package.name} {package.version}"
    files = licence_files(package.directory)
    if files:
        return _section(title, files)
    # A declared licence alone carries no copyright line or licence text, which MIT and the like require.
    declared = package.declared_licence or "none"
    raise MissingLicence(
        f"npm package {package.name} {package.version} has no licence file (declared: {declared})"
    )


def collect_notices(
    *,
    gpl_licence: Path,
    commit: str,
    source_url: str,
    components: list[Component],
    npm_packages: list[NpmPackage],
    extra_notices: list[Path],
) -> str:
    """The whole notices text: header, the GPL, the extra notices, then one section per licensed item."""
    parts = [_header(commit, source_url), gpl_licence.read_text()]
    parts += [_section(f"notice {path.name}", [path]) for path in extra_notices]
    parts += [_component_section(component) for component in sorted(components, key=lambda c: c.name)]
    parts += [_npm_section(package) for package in sorted(npm_packages, key=lambda p: (p.name, p.version))]
    return "".join(parts)


def _origin(directory: Path, project: Path, idf: Path) -> Origin:
    if directory.is_relative_to(idf):
        return "esp-idf"
    if directory.is_relative_to(project / "managed_components") or not directory.is_relative_to(project):
        return "third-party"
    return "project"


def components_from_build(build_dir: Path) -> tuple[list[Component], Path, Path]:
    """The built components named by ESP-IDF's project description, with the project and IDF roots."""
    description = json.loads((build_dir / "project_description.json").read_text())
    project = Path(description["project_path"]).resolve()
    idf = Path(description["idf_path"]).resolve()
    components = []
    for name, info in description["build_component_info"].items():
        directory = Path(info["dir"]).resolve()
        components.append(Component(name, directory, _origin(directory, project, idf)))
    return components, project, idf


def _npm_package(directory: Path) -> NpmPackage:
    manifest = json.loads((directory / "package.json").read_text())
    declared = manifest.get("license")
    if isinstance(declared, dict):
        declared = declared.get("type")
    return NpmPackage(manifest["name"], manifest["version"], directory, declared)


def npm_packages_from_web(web_dir: Path, bundled_dev_packages: list[str]) -> list[NpmPackage]:
    """Production npm packages per `npm ls`, plus dev packages whose code still ships in the bundle."""
    listing = subprocess.run(
        ["npm", "ls", "--omit=dev", "--all", "--parseable"],
        cwd=web_dir, check=True, capture_output=True, text=True,
    ).stdout.split()
    directories = {Path(line).resolve() for line in listing} - {web_dir.resolve()}
    directories |= {(web_dir / "node_modules" / name).resolve() for name in bundled_dev_packages}
    return [_npm_package(directory) for directory in sorted(directories)]


def _listed(path: Path) -> list[str]:
    lines = path.read_text().splitlines()
    return [line.rstrip() for line in lines if line.strip() and not line.startswith("#")]


def _tracked_files_needing_review(project: Path) -> list[str]:
    """Tracked files that ship or build into the image, leaving out submodules, tests, docs and licence files."""
    submodules = subprocess.run(
        ["git", "config", "-f", ".gitmodules", "--get-regexp", "path"],
        cwd=project, check=True, capture_output=True, text=True,
    ).stdout.split()[1::2]
    tracked = subprocess.run(["git", "ls-files"], cwd=project, check=True, capture_output=True, text=True).stdout.split("\n")
    skipped_parts = {"host_test", "test", "tests", "test_apps"}
    return [
        relative for relative in tracked
        if relative
        and not any(relative.startswith(f"{module}/") or relative == module for module in submodules)
        and not skipped_parts & set(Path(relative).parts)
        and not relative.startswith("reference/notices/")
        and not relative.endswith(".md")
        and not Path(relative).name.lower().startswith(LICENCE_PREFIXES)
    ]


def verify_private_archive(archive: Path, build: Path, project: Path, commit: str, source_url: str, notices: str) -> None:
    """Match the private handoff to this build and its regenerated notices without changing either."""
    if not re.fullmatch(r"[0-9a-f]{40}", commit) or (archive / "COMMIT").read_text().strip() != commit:
        raise MissingLicence("private archive commit mismatch")
    if source_url != f"https://github.com/bright-builds-llc/bitaxe-esp-miner-c/tree/{commit}":
        raise MissingLicence("expected the exact firmware source URL")
    source = (archive / "SOURCE.txt").read_text().splitlines()
    if source[:2] != [PRIVATE_SCOPE, f"Source {source_url}"]:
        raise MissingLicence("private archive lacks the isolated-regtest scope or exact source")
    _compare_build(archive, build, project, notices)


BUILD_FILES = ("esp-miner.bin", "esp-miner.elf", "bootloader/bootloader.bin",
               "partition_table/partition-table.bin", "sdkconfig")


def _compare_build(archive: Path, build: Path, project: Path, notices: str) -> None:
    if (archive / "THIRD_PARTY_NOTICES.txt").read_bytes() != notices.encode("utf-8"):
        raise MissingLicence("archive notices differ from those generated from the build")
    if (archive / "dependencies.lock").read_bytes() != (project / "dependencies.lock").read_bytes():
        raise MissingLicence("archive dependencies differ from the build")
    for name in BUILD_FILES:
        if (archive / name).read_bytes() != (build / name).read_bytes():
            raise MissingLicence(f"archive differs from build for {name}")


def _check_source(project: Path, web: Path, commit: str) -> None:
    if web.resolve() != (project / "main/http_server/axe-os").resolve():
        raise MissingLicence("use the UI from this build's source tree")
    _check_revision(project, commit)


def _check_revision(project: Path, commit: str) -> None:
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=project, text=True).strip()
    if head != commit or subprocess.check_output(["git", "status", "--porcelain"], cwd=project):
        raise MissingLicence("private verification requires the exact clean checkout used for the build")


OFFLINE_FILES = {
    "COMMIT", "SOURCE.txt", "THIRD_PARTY_NOTICES.txt", "dependencies.lock", "IDF_VERSION", "NODE_VERSION",
    *BUILD_FILES, "public-trust/trust.json", "public-trust/capability-601.json", "public-trust/capability-205.json",
}


def _digest(path: Path) -> str:
    if path.is_symlink() or not path.is_file():
        raise MissingLicence(f"expected a regular file for {path.name}")
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _check_inventory(archive: Path, expected: str) -> None:
    listing = archive / "SHA256SUMS"
    if _digest(listing) != expected:
        raise MissingLicence("offline inventory digest mismatch")
    members = {p.relative_to(archive).as_posix() for p in archive.rglob("*") if p.is_file() or p.is_symlink()}
    if members != OFFLINE_FILES | {"SHA256SUMS"}:
        raise MissingLicence("unexpected offline archive contents")
    remaining = OFFLINE_FILES.copy()
    for line in listing.read_text().splitlines():
        value, _, relative = line.partition("  ")
        if relative not in remaining:
            raise MissingLicence("unexpected or duplicate offline inventory entry")
        remaining.remove(relative)
        path = archive / relative
        if path.parent.is_symlink() or _digest(path) != value:
            raise MissingLicence(f"offline inventory mismatch for {relative}")
    if remaining:
        raise MissingLicence("incomplete offline inventory")


def verify_offline_archive(archive: Path, build: Path, project: Path, commit: str, source_url: str,
                           notices: str, source_sha256: str, inventory_sha256: str) -> None:
    """Verify a private regtest source bundle against independent pins without extracting or publishing it."""
    if source_url != "../SOURCE.tar" or not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise MissingLicence("expected a full offline revision and the fixed sibling source archive")
    if archive.is_symlink():
        raise MissingLicence("expected an unlinked offline archive directory")
    _check_revision(project, commit)
    _check_inventory(archive, inventory_sha256)
    if (archive / "COMMIT").read_text().strip() != commit:
        raise MissingLicence("offline commit mismatch")
    if _digest(archive.parent / "SOURCE.tar") != source_sha256:
        raise MissingLicence("offline source archive digest mismatch")

    # Recreate exactly the tar stream from the build checkout. Never unpack the supplied bundle.
    git = ["git", "--no-replace-objects", "-C", str(project)]
    tree = subprocess.check_output([*git, "rev-parse", "HEAD^{tree}"], text=True).strip()
    source = (archive / "SOURCE.txt").read_text().splitlines()
    if source[:5] != [PRIVATE_SCOPE, f"Source {source_url}", f"Local source commit {commit}",
                     f"Local tree {tree}", f"Source archive SHA-256 {source_sha256}"]:
        raise MissingLicence("offline source statement mismatch")
    export = subprocess.check_output([*git, "archive", "--format=tar", commit])
    if hashlib.sha256(export).hexdigest() != source_sha256:
        raise MissingLicence("source archive does not reproduce from the build commit")
    image = (archive / "esp-miner.bin").read_bytes()
    elf = bytes.fromhex(_digest(archive / "esp-miner.elf"))
    if commit.encode() not in image or image[176:208] != elf or b"regtest.bitaxe.brightbuildsllc.us\0" not in image:
        raise MissingLicence("offline application identity mismatch")
    _compare_build(archive, build, project, notices)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--output", type=Path)
    mode.add_argument("--verify-private-archive", type=Path, help="Read-only comparison, never distribution clearance")
    mode.add_argument("--verify-offline-archive", type=Path, help="Private regtest source comparison only")
    parser.add_argument("--source-sha256", help="Independent SHA-256 pin for the offline source tar")
    parser.add_argument("--inventory-sha256", help="Independent SHA-256 pin for the offline SHA256SUMS")
    for option in ("--build-dir", "--web-dir"):
        parser.add_argument(option, type=Path, required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--source-url", required=True)
    arguments = parser.parse_args(argv)

    pins = (arguments.source_sha256, arguments.inventory_sha256)
    if arguments.verify_offline_archive:
        if not all(value and re.fullmatch(r"[0-9a-f]{64}", value) for value in pins):
            parser.error("offline verification requires both independent SHA-256 pins")
    elif any(value is not None for value in pins):
        parser.error("offline pins are only valid with --verify-offline-archive")

    components, project, idf = components_from_build(arguments.build_dir)
    if arguments.verify_private_archive or arguments.verify_offline_archive:
        _check_source(project, arguments.web_dir, arguments.commit)
    notice_dir = project / "reference/notices"
    vendored = notice_dir / "vendored.txt"
    unlisted = unlisted_vendored_files(project, _tracked_files_needing_review(project), vendored.read_text())
    if unlisted:
        raise MissingLicence(f"files with their own copyright or font licence aren't in {vendored.name}: {', '.join(unlisted)}")
    text = collect_notices(
        gpl_licence=project / "LICENSE",
        commit=arguments.commit,
        source_url=arguments.source_url,
        components=components,
        npm_packages=npm_packages_from_web(arguments.web_dir, _listed(notice_dir / "bundled-dev-packages.txt")),
        extra_notices=[idf / "LICENSE", idf / "docs" / "en" / "COPYRIGHT.rst", notice_dir / "bitaxe-esp-miner.txt", vendored],
    )
    missing = missing_sections(text, _listed(notice_dir / "required-sections.txt"))
    if missing:
        raise MissingLicence(f"the notices lack required sections: {', '.join(missing)}")
    if arguments.verify_private_archive:
        verify_private_archive(arguments.verify_private_archive, arguments.build_dir, project,
                               arguments.commit, arguments.source_url, text)
        print("Private archive matches source, build and notices. Distribution rights remain unverified.")
    elif arguments.verify_offline_archive:
        verify_offline_archive(arguments.verify_offline_archive, arguments.build_dir, project,
                               arguments.commit, arguments.source_url, text, *pins)
        print("Private offline source, build and notices matched. No distribution or installation approval.")
    else:
        arguments.output.write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
