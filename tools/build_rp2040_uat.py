#!/usr/bin/env python3
"""Build the RP2040 bring-up UAT matrix; never flash a connected board."""
import argparse
import os
import re
from pathlib import Path
import shlex
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BOARDS = ("M1P1", "M2P1", "OPP1", "Z0P1")
PREFIX = {"M1P1": "m1p1", "M2P1": "m2p1", "OPP1": "OPp1", "Z0P1": "z0p1"}


def cmake_definitions(args):
    """Recognize both -Dname=value and -Dname:TYPE=value."""
    definitions = {}
    for arg in args:
        match = re.fullmatch(r"-D([^:=]+)(?::[^=]+)?=(.*)", arg)
        if match:
            definitions[match[1]] = match[2]
    return definitions


def cached_sdk_path(build):
    cache = build / "CMakeCache.txt"
    if cache.is_file():
        match = re.search(r"^PICO_SDK_PATH:[^=]+=(.+)$",
                          cache.read_text(encoding="utf-8", errors="replace"), re.M)
        if match:
            return match[1].strip()
    return None


def sdk_version(sdk):
    if not sdk:
        return None
    version_file = Path(sdk) / "pico_sdk_version.cmake"
    if not version_file.is_file():
        return None
    contents = version_file.read_text(encoding="utf-8")
    parts = []
    for part in ("MAJOR", "MINOR", "REVISION"):
        match = re.search(r"^\s*set\(PICO_SDK_VERSION_" + part + r"\s+(\d+)\s*\)",
                          contents, re.M)
        if not match:
            return None
        parts.append(match[1])
    prerelease = re.search(r"^\s*set\(PICO_SDK_VERSION_PRE_RELEASE_ID\s+([^\s)]+)\s*\)",
                           contents, re.M)
    return ".".join(parts) + ("-" + prerelease[1].strip('"') if prerelease else "")


def host_tool_args(cmake_args, build, build_root):
    """Reuse the Pico VS Code packages; otherwise share Picotool per SDK version."""
    explicit = cmake_definitions(cmake_args)
    sdk = (explicit.get("PICO_SDK_PATH") or cached_sdk_path(build)
           or os.environ.get("PICO_SDK_PATH"))
    if sdk and not Path(sdk).is_absolute():
        sdk = build / sdk
    version = sdk_version(sdk)
    home = Path.home() / ".pico-sdk"
    extra = []
    for tool in ("picotool", "pioasm"):
        key = tool + "_DIR"
        if key in explicit:
            continue
        override = os.environ.get(key)
        if override:
            extra.append(f"-D{key}:PATH={override}")
        elif version:
            # The same package locations as pico-vscode.cmake.
            directory = home / ("picotool" if tool == "picotool" else "tools") / version / tool
            if any((directory / name).is_file() for name in
                   (f"{tool}Config.cmake", f"{tool}-config.cmake")):
                extra.append(f"-D{key}:PATH={directory.as_posix()}")
    # SDK's supported shared-install directory avoids one source build per
    # variant even on a machine without Pico VS Code's prebuilt Picotool.
    fetch = "PICOTOOL_FETCH_FROM_GIT_PATH"
    if (version and "picotool_DIR" not in explicit
            and not any(arg.startswith("-Dpicotool_DIR:") for arg in extra)
            and fetch not in explicit and not os.environ.get(fetch)):
        shared = build_root / "_host-tools" / "picotool" / version
        extra.append(f"-D{fetch}:PATH={shared.as_posix()}")
    return extra


def variants(board):
    yield "hello", "hello", []
    yield "flash", "flash", []
    yield "video-hdmi", "video", ["-DFRANK_VIDEO_OUT=hdmi", "-DFRANK_HDMI_BACKEND=pio", "-DFRANK_HDMI_DVI=OFF"]
    yield "video-dvi", "video", ["-DFRANK_VIDEO_OUT=hdmi", "-DFRANK_HDMI_BACKEND=pio", "-DFRANK_HDMI_DVI=ON"]
    yield "video-murm", "video", ["-DFRANK_VIDEO_OUT=hdmi", "-DFRANK_HDMI_BACKEND=murm"]
    if board != "Z0P1":
        yield "video-vga", "video", ["-DFRANK_VIDEO_OUT=vga", "-DFRANK_VGA_BACKEND=pio"]
    if board in ("M1P1", "M2P1"):
        yield "video-ntsc", "video", ["-DFRANK_VIDEO_OUT=composite", "-DFRANK_TEST_COMPOSITE_PAL=OFF"]
        yield "video-pal", "video", ["-DFRANK_VIDEO_OUT=composite", "-DFRANK_TEST_COMPOSITE_PAL=ON"]


def audio_variants(board):
    yield "audio-pwm", "audio", ["-DFRANK_TEST_AUDIO_OUT=pwm"]
    if board != "OPP1":
        yield "audio-i2s", "audio", ["-DFRANK_TEST_AUDIO_OUT=i2s"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--board", action="append", type=str.upper, choices=BOARDS,
                        help="repeat to select boards; default: all four")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build-rp2040-uat")
    parser.add_argument("--output-dir", type=Path, default=ROOT / "uat-rp2040")
    parser.add_argument("--cmake-arg", action="append", default=[],
                        help="extra configure argument, e.g. --cmake-arg=-DPICO_SDK_PATH=...")
    stage = parser.add_mutually_exclusive_group()
    stage.add_argument("--audio", action="store_true", help="build only the analog audio tests")
    stage.add_argument("--sd", action="store_true", help="build only the SPI microSD tests")
    stage.add_argument("--input", action="store_true", help="build PS/2 and NES tests (USB CDC console)")
    stage.add_argument("--input-usb", action="store_true", help="build native USB HID tests (UART console)")
    stage.add_argument("--input-pio-usb", action="store_true",
                       help="experimental Z0P1 PIO-USB host test (USB CDC console)")
    stage.add_argument("--diag", action="store_true", help="integration: HDMI, audio, SD, PS/2 and NES")
    stage.add_argument("--diag-usb", action="store_true", help="integration with native USB HID and UART")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    build_root = args.build_dir.resolve()
    output = args.output_dir.resolve()
    count = 0
    boards = args.board or (("Z0P1",) if args.input_pio_usb else BOARDS)
    if args.input_pio_usb and any(board != "Z0P1" for board in boards):
        parser.error("--input-pio-usb is supported only on Z0P1")
    for board in dict.fromkeys(boards):
        prefix = board.lower()
        if args.input_pio_usb:
            matrix = [("input-pio-usb", "input", ["-DFRANK_USB_HOST=pio", "-DFRANK_TEST_USB_ONLY=OFF"])]
        elif args.input:
            matrix = [("input", "input", ["-DFRANK_USB_HOST=none"])]
        elif args.input_usb:
            matrix = [("input-usb", "input", ["-DFRANK_USB_HOST=native", "-DFRANK_TEST_USB_ONLY=ON"])]
        elif args.diag:
            matrix = [("diag", "diag", ["-DFRANK_USB_HOST=none", "-DFRANK_DIAG_USB_ONLY=OFF",
                                         "-DFRANK_VIDEO_OUT=hdmi", "-DFRANK_HDMI_BACKEND=pio", "-DFRANK_HDMI_DVI=OFF"])]
        elif args.diag_usb:
            matrix = [("diag-usb", "diag", ["-DFRANK_USB_HOST=native", "-DFRANK_DIAG_USB_ONLY=ON",
                                             "-DFRANK_VIDEO_OUT=hdmi", "-DFRANK_HDMI_BACKEND=pio", "-DFRANK_HDMI_DVI=OFF"])]
        elif args.sd:
            matrix = [("sd", "sd", [])]
        elif args.audio:
            matrix = audio_variants(board)
        else:
            matrix = variants(board)
        for name, example, options in matrix:
            build = build_root / f"{prefix}-{name}"
            target = output / f"{PREFIX[board]}-{name}.uf2"
            configure = ["cmake", "-S", str(ROOT / "examples" / example), "-B", str(build),
                         "-G", "Ninja", *host_tool_args(args.cmake_arg, build, build_root),
                         *args.cmake_arg, f"-DFRANK_BOARD={board}",
                         f"-DFRANK_CONSOLE={'uart' if args.input_usb or args.diag_usb else 'usb'}", *options]
            compile_cmd = ["cmake", "--build", str(build)]
            print(f"\n--- {target.name} ---", flush=True)
            for cmd in (configure, compile_cmd):
                print(shlex.join(cmd), flush=True)
                if not args.dry_run:
                    subprocess.run(cmd, check=True)
            if not args.dry_run:
                source = build / f"{prefix}_{example}.uf2"
                output.mkdir(parents=True, exist_ok=True)
                # On Windows a copy to a differently cased name can retain
                # the old directory entry spelling. Replace that legacy file
                # only after the new UF2 has been copied successfully.
                if PREFIX[board] != prefix:
                    legacy = output / f"{prefix}-{name}.uf2"
                    temporary = target.with_suffix(".uf2.tmp")
                    shutil.copyfile(source, temporary)
                    if any(entry.name == legacy.name for entry in output.iterdir()):
                        legacy.unlink()
                    temporary.replace(target)
                else:
                    shutil.copyfile(source, target)
            count += 1
    print(f"{count} {'planned' if args.dry_run else 'built'} UF2 images in {output}")


if __name__ == "__main__":
    main()
