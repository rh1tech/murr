"""frank-sdk checks that need no board: the board generator, the docs server,
the scaffolder, the ELF lint. `pytest mcp/tests` (the ELF test builds hello for
M2 and needs the Pico SDK; it is skipped without one)."""
import copy
import json
import re
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest
import yaml

SDK = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(SDK / "tools"))
import gen_boards  # noqa: E402

from frank_mcp import docs_server, lint, scaffold  # noqa: E402


def load(bid):
    return yaml.safe_load((SDK / "boards" / f"{bid.lower()}.yaml").read_text())


def test_generated_files_are_current():
    r = subprocess.run([sys.executable, str(SDK / "tools/gen_boards.py"), "--check"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr


@pytest.mark.parametrize("bid", ["M1", "M2", "NA", "NB", "SL", "FZ", "FN", "Z0", "OP", "GA", "GB", "XT", "PB", "PA", "MF", "MN", "MC", "ZF", "OS", "C2", "ZX",
                                 "M1P1", "M2P1", "OPP1", "Z0P1"])
def test_every_board_checks(bid):
    b = load(bid)
    gen_boards.check(b, gen_boards.pin_claims(b))


def rp2040_board_fixture():
    # A generator test, not a production pin/PIO assignment.
    return {"id": "TEST2040", "name": "RP2040 test", "mcu": "rp2040",
            "role": "single", "flash": {"bytes": "2M"},
            "clocks": {"cpu_mhz": 252, "vreg": 1.30, "flash_mhz": 63},
            "video": {"hdmi": {"backend": "pio", "base": 6, "clk": 6, "data": 8}},
            "pio": {"video": 1}}


def test_rp2040_header():
    b = rp2040_board_fixture()
    bases, owner = gen_boards.check(b, gen_boards.pin_claims(b))
    h = gen_boards.header(b, bases)
    assert "pico_board_cmake_set(PICO_PLATFORM, rp2040)" in h
    assert "#define PICO_FLASH_SPI_CLKDIV 4" in h
    assert "PICO_RP2350" not in h
    assert "FRANK_PSRAM" not in h
    assert "PSRAM:** none" in gen_boards.doc(b, owner, bases)


@pytest.mark.parametrize("change, error", [
    (lambda b: b["pio"].update(video=2), "instance must be 0 or 1"),
    (lambda b: b["video"]["hdmi"].update(backend="hstx"), "no HSTX"),
    (lambda b: b.update(psram={"cs": 19}), "no memory-mapped PSRAM"),
    (lambda b: b["clocks"].update(vreg=1.35), "must not exceed 1.30 V"),
    (lambda b: b.update(led={"plain": 30}), "does not exist"),
    (lambda b: b.update(runtime=True), "runtime board fleet"),
])
def test_rp2040_invalid_capabilities(change, error):
    b = rp2040_board_fixture()
    change(b)
    with pytest.raises(gen_boards.BoardError, match=error):
        gen_boards.check(b, gen_boards.pin_claims(b))


def test_pin_conflict_is_refused():
    b = load("M2")
    b["led"] = {"plain": 14}           # an HDMI pin
    with pytest.raises(gen_boards.BoardError, match="GPIO14 claimed"):
        gen_boards.check(b, gen_boards.pin_claims(b))


def test_shared_pins_are_allowed():
    b = load("M2")                     # UART and PS/2 mouse share GPIO0/1
    gen_boards.check(b, gen_boards.pin_claims(b))


def test_pin_beyond_package_is_refused():
    b = load("SL")                     # an RP2350A has GPIO0-29
    b["led"] = {"plain": 40}
    with pytest.raises(gen_boards.BoardError, match="does not exist"):
        gen_boards.check(b, gen_boards.pin_claims(b))


def test_pio_window_is_checked():
    b = load("NA")
    b["pio"]["sd"] = 2                 # SD on GPIO0-7 with the link up to GPIO42
    with pytest.raises(gen_boards.BoardError, match="32-pin window"):
        gen_boards.check(b, gen_boards.pin_claims(b))


def test_docs_tools():
    assert {b["id"] for b in docs_server.list_boards()} >= {"M1", "M2", "NA", "NB", "SL", "FZ", "Z0", "OP"}
    assert "link" in docs_server.pin("NA", 43)
    assert "free" in docs_server.pin("NA", 45) or "console" in docs_server.pin("NA", 45)
    assert docs_server.gotchas("QPI")
    assert all(g["id"] != "README" for g in docs_server.gotchas())
    assert "help" in docs_server.console_commands()["builtins"]
    assert "video" in docs_server.api()["headers"]
    assert "hello" in docs_server.example()["examples"]


def test_scaffold(tmp_path):
    r = scaffold.new_firmware(str(tmp_path / "fw"), "frank-test-fw", ["NA", "z0"], 'a "test"',
                              features=["video"], sdk="local")
    d = Path(r["path"])
    cm = (d / "CMakeLists.txt").read_text()
    assert "frank_video" in cm and "{{" not in cm
    assert "frank_init(FW_NAME, FW_VERSION)" in (d / "src/main.c").read_text()
    assert (d / "frank-sdk").resolve() == SDK
    fw = json.loads((d / "frank/firmware.json").read_text())
    assert fw["slug"] == "frank-test-fw" and fw["text"]["en"]["excerpt"] == 'a "test"'
    assert (d / ".github/workflows/frank-catalog.yml").exists()
    assert json.loads((d / ".mcp.json").read_text())["mcpServers"]["frank-dev"]
    for p in d.rglob("*"):
        if p.is_file() and "frank-sdk" not in p.parts and ".git" not in p.parts:
            assert not re.search(r"\{\{[A-Z0-9_]+\}\}", p.read_text(errors="ignore")), p


def test_scaffold_refuses_video_without_hdmi(tmp_path):
    with pytest.raises(Exception, match="no HDMI"):
        scaffold.new_firmware(str(tmp_path / "fw"), "fw", ["SL"], features=["video"], sdk="local")


@pytest.mark.skipif(not shutil.which("arm-none-eabi-gcc") or not Path(os.environ.get(
    "PICO_SDK_PATH", Path.home() / "pico/pico-sdk")).is_dir(), reason="no toolchain / Pico SDK")
def test_lint_on_hello(tmp_path):
    b = tmp_path / "b"
    sdk = os.environ.get("PICO_SDK_PATH", str(Path.home() / "pico/pico-sdk"))
    subprocess.run(["cmake", "-S", str(SDK / "examples/hello"), "-B", str(b), "-G", "Ninja",
                    "-DFRANK_BOARD=M2", f"-DPICO_SDK_PATH={sdk}"], check=True, capture_output=True)
    subprocess.run(["cmake", "--build", str(b)], check=True, capture_output=True)
    r = lint.check(str(b / "m2_hello.elf"), ["frank_stall_isr_c"])
    assert r["ok"], r["findings"]


def _fake_elf(tmp_path, monkeypatch, syms):
    elf = tmp_path / "fw.elf"
    elf.write_bytes(b"")
    monkeypatch.setattr(lint, "_nm", lambda e: [(a, 0, "T", n) for n, a in syms.items()])
    return str(elf)


RECOVERY = {"frank_reboot": 0x10000100, "frank_safe_mode_if_hung": 0x10000200}


def test_lint_stack_rules(tmp_path, monkeypatch):
    # frank-sdk's layout (top at 0x20080000): 8 KB from frank_linker_script is fine
    s = dict(RECOVERY, frank_boot_guard=0x10000300, __StackLimit=0x2007E000, __StackTop=0x20080000)
    assert lint.check(_fake_elf(tmp_path, monkeypatch, s))["ok"]
    s.update(__StackLimit=0x2007F800)   # 2 KB: too small anywhere
    assert [f["rule"] for f in lint.check(_fake_elf(tmp_path, monkeypatch, s))["findings"]] == ["stack-small"]
    # the SDK's layout (SCRATCH_Y): under 32 KB runs into core 1's stack
    s.update(__StackLimit=0x20081800, __StackTop=0x20082000)
    assert [f["rule"] for f in lint.check(_fake_elf(tmp_path, monkeypatch, s))["findings"]] == ["stack-small"]


def test_lint_boot_guard_optional_at_run_time(tmp_path, monkeypatch):
    s = dict(RECOVERY)
    assert any("frank_boot_guard" in f["detail"] for f in lint.check(_fake_elf(tmp_path, monkeypatch, s))["findings"])
    s["frank_runtime_board"] = 0x10000400
    assert lint.check(_fake_elf(tmp_path, monkeypatch, s))["ok"]


def test_lint_sram_calls_flash_clone(tmp_path, monkeypatch):
    # frank-amiga 2.02: build_line (SRAM) called tl_active.constprop.0 in flash
    s = dict(RECOVERY, frank_boot_guard=0x10000300, build_line=0x20009398,
             **{"tl_active.constprop.0": 0x10021504, "__tl_active.constprop.0_veneer": 0x20019168,
                # a named function in flash, called on purpose (a cold path): not flagged
                "cia_int": 0x10030000, "__cia_int_veneer": 0x20019170,
                # a clone in SRAM, or a veneer in flash (flash calling SRAM): not flagged
                "copy.part.0": 0x2000A000, "__copy.part.0_veneer": 0x20019178,
                "w.isra.0": 0x10031000, "__w.isra.0_veneer": 0x10031100})
    r = lint.check(_fake_elf(tmp_path, monkeypatch, s))
    assert [f["rule"] for f in r["findings"]] == ["sram-calls-flash-clone"]
    assert "tl_active.constprop.0" in r["findings"][0]["detail"]


def test_console_falls_back_to_the_probe_uart(monkeypatch):
    from frank_mcp import bench
    ports = [{"device": "/dev/cdc", "serial": "BOARD", "probe": False},
             {"device": "/dev/probe-uart", "serial": "PROBE", "probe": True}]
    monkeypatch.setattr(bench, "serial_ports", lambda: ports)
    cfg = {"serial": "BOARD", "probe": "PROBE"}
    assert bench.uart_port(cfg) == "/dev/probe-uart"
    assert bench.uart_port({"serial": "BOARD"}) is None
    assert bench.console_port("BOARD") == "/dev/cdc"
    ports.pop(0)   # the board's CDC gone: only the probe's UART is left
    assert bench.console_port("BOARD") is None and bench.uart_port(cfg) == "/dev/probe-uart"


def _bench(monkeypatch, ports, boards):
    from frank_mcp import bench
    monkeypatch.setattr(bench, "serial_ports", lambda: ports)
    monkeypatch.setattr(bench, "config", lambda: {"boards": boards})
    monkeypatch.setattr(bench, "in_bootsel", lambda s: False)
    monkeypatch.setattr(bench.time, "sleep", lambda s: None)
    return bench


def test_probe_on_another_board_is_not_used(monkeypatch):
    ports = [{"device": "/dev/cdc-b", "serial": "B", "probe": False},
             {"device": "/dev/uart", "serial": "PROBE", "probe": True}]
    boards = {"A": {"serial": "A", "probe": "PROBE"}, "B": {"serial": "B", "probe": "PROBE"}}
    bench = _bench(monkeypatch, ports, boards)
    monkeypatch.setattr(bench, "console_port", lambda s, wait=0: "/dev/cdc-b" if s == "B" and len(ports) > 1 else None)
    assert bench.probe_taken(boards["A"]) == "B" and bench.probe_taken(boards["B"]) is None
    with pytest.raises(bench.BenchError, match="probe is on B"):
        bench._console_port("A")
    with pytest.raises(bench.BenchError, match="probe is on B"):
        bench.debug("A")
    ports.pop(0)   # B gone from USB (a release image, say): the UART is all there is
    assert bench._console_port("B") == "/dev/uart"


def test_wait_console_reports_the_uart_boot_log(monkeypatch):
    bench = _bench(monkeypatch, [], {})
    clock = iter(range(1000))
    monkeypatch.setattr(bench.time, "time", lambda: next(clock))

    class Uart:
        said = [b"\r\n==== fw 1.0 on M2 (UART con", b"sole) ====\r\nboot: ok\r\n"]

        def read(self, n):
            return self.said.pop(0) if self.said else b""
    port, text = bench._wait_console("A", Uart())
    assert port is None and "boot: ok" in text
    assert bench._wait_console("A", None) == (None, "")


def test_parse_debug():
    from frank_mcp import bench
    out = ("core 0\n0xe000edf0: 01100001 \n0xe000ed04: 00000003 \n"
           "0xe000ed28: 00008200 40000000 00000000 e000ed34 11000000 \n"
           "0xe000101c: 10001234 \n0xe000101c: 10001234 \n0xe000101c: 00000088 \n"
           "core 1\n0xe000edf0: 01140001 \n0xe000ed04: 00000000 \n"
           "0xe000ed28: 00000000 00000000 00000000 00000000 00000000 \n0xe000101c: ffffffff \n")
    c = bench.parse_debug(out)["cores"]
    assert c["0"]["exception"] == "HardFault" and c["0"]["fault"]["bfar"] == "0x11000000"
    assert c["0"]["pc"] == {"0x10001234": 2, "0x00000088 boot ROM": 1} and c["0"]["state"] == "running"
    assert c["1"]["state"] == "asleep" and "fault" not in c["1"]
    with pytest.raises(bench.BenchError):
        bench.parse_debug("Error: unable to connect")


def test_scaffold_full_features(tmp_path):
    r = scaffold.new_firmware(str(tmp_path / "fw"), "fw-full", ["M2", "NA"], features=["video", "audio", "storage", "input"], sdk="local")
    d = Path(r["path"])
    cm = (d / "CMakeLists.txt").read_text()
    for lib in ("frank_video", "frank_audio", "frank_storage", "frank_input"):
        assert lib in cm
    assert "frank_sd_mount" in (d / "src/main.c").read_text()


def test_link_only_on_pairs(tmp_path):
    with pytest.raises(Exception, match="no link"):
        scaffold.new_firmware(str(tmp_path / "fw"), "fw", ["M2"], features=["link"], sdk="local")


# ---- the fleet (frank-test's run-time table) ----
sys.path.insert(0, str(SDK / "tools" / "fleet"))
import fleetlib  # noqa: E402
import gen_fleet  # noqa: E402


def _targets():
    return {b["id"]: b for b in gen_boards.load_all()}


def test_fleet_validates_and_cross_checks():
    files, errs = gen_fleet.render(_targets())
    assert not errs, errs
    assert "frank_board_table[]" in files["boards/gen/frank_fleet.c"]


def test_fleet_cross_check_catches_drift(tmp_path, monkeypatch):
    boards, fb = gen_fleet.load()
    nx = next(d for d in boards if d["slug"] == "next")
    bad = copy.deepcopy(nx)
    bad["pins"]["sd_clk"] = 9
    errs = gen_fleet.cross_check(bad, _targets())
    assert any("sd_clk" in e for e in errs), errs


@pytest.mark.skipif(not shutil.which("cc"), reason="no host C compiler")
def test_fleet_c_round_trip(tmp_path):
    """the generated C, compiled and dumped, says what the YAML says"""
    boards, fb = gen_fleet.load()
    unit = tmp_path / "both.c"
    unit.write_text(f'#include "{SDK / "boards/gen/frank_fleet.c"}"\n#include "{SDK / "fleet/fleet.c"}"\n')
    dumped = fleetlib.dump(unit)
    assert len(dumped["table"]) == len(boards)
    fields = fleetlib.pin_fields()
    for d, e in zip(boards, dumped["table"]):
        assert e["slug"] == d["slug"] and e["name"] == d["name"]
        for typ, n in fields:
            assert e["pins"][n] == d.get("pins", {}).get(n, -1 if typ == "int8_t" else 0), (d["slug"], n)
        assert [p for p, _ in e["sig"]] == [int(p) for p in (d.get("signature") or {})]
        assert e["manual_note"] == d.get("manual_note")
