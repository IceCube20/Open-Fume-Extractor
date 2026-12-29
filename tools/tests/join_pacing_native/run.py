"""Run production solicited discovery schedulers without ESP firmware builds."""

import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
OUT = ROOT / "tools/tests/build-checks/join-pacing-native"
MODULES = (
    "FanIoModule", "FanIoProModule", "JbcBusModule", "WellerZeroSmogModule",
    "JbcUsbModule", "UniversalRs232Module", "ModbusRtuModule",
    "DisplayModule_320x480", "DisplayModule_ST7796_320x480",
    "DisplayModule_800x480", "DisplayModule_P4_800x480",
)


def function(source, name):
    match = re.search(r"^static (?:void|uint32_t) " + re.escape(name) + r"\([^\n]*\) \{", source, re.M)
    if not match:
        raise ValueError(f"Missing function: {name}")
    end = source.index("{", match.start()) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    generated = ['#include <cstdint>\n#include <cstdio>\n#include <stdexcept>\n#include "NodeDiscoveryPolicy.h"\nusing namespace jbc_rs485;\n']
    baseline = (ROOT / "Module" / MODULES[0] / "src/NodeDiscoveryPolicy.h").read_bytes()
    for name in MODULES:
        source = (ROOT / "Module" / name / (name + ".ino")).read_text(encoding="utf-8-sig")
        assert (ROOT / "Module" / name / "src/NodeDiscoveryPolicy.h").read_bytes() == baseline, name
        assert '#include "src/NodeDiscoveryPolicy.h"' in source, name
        for forbidden in ("join_announce", "announce_join", "join_delay_ms", "NodeBootJoin"):
            assert forbidden not in source, (name, forbidden)
        assert "discover_response_started_ms = millis();" in source, name
        assert "discover_response_due_ms = discover_response_started_ms + discover_delay_ms(req);" in source, name
        display = name.startswith("DisplayModule_")
        schedule = "schedule_discover_response" if display else "rs485_discover" if name in ("JbcUsbModule", "JbcBusModule") else "handle_discover"
        generated.extend((f"namespace {name} {{\n", '''
static uint32_t clock_ms = 0;
static uint32_t millis() { return clock_ms; }
static uint64_t module_uid() { return 0x2000F4D9961CB2B0ULL; }
static bool discover_response_pending = false;
static uint32_t discover_response_started_ms = 0, discover_response_due_ms = 0;
static uint8_t discover_response_dst = 1, discover_response_seq = 0;
static unsigned sent = 0;
static constexpr uint8_t ADDR_MASTER = 1;
static bool fw_update_active = false;
static struct { bool update_active = false; } status;
static struct {
  bool acknowledged = false;
  bool uidDiscoveryAcknowledged() const { return acknowledged; }
} bus;
static void send_join_announce() { ++sent; }
static void send_discover_response(uint8_t, uint8_t) { ++sent; }
''', function(source, "discover_delay_ms"), "\n", function(source, schedule), "\n",
            function(source, "poll_pending_discover_response"),
            f"\nstatic void schedule_test(const Frame& request) {{ {schedule}(request); }}\n",
            f"static constexpr bool is_display = {'true' if display else 'false'};\n",
            '#include "test.inc.h"\n}\n'))
    generated.append("int main() { unsigned failed = 0;\n")
    for name in MODULES:
        generated.append(f'''try {{ {name}::run(); std::printf("PASS {name}\\n"); }}
catch (const std::exception& e) {{ ++failed; std::printf("FAIL {name}: %s\\n", e.what()); }}
''')
    generated.append("return failed ? 1 : 0; }\n")
    cpp = OUT / "test.cpp"
    cpp.write_text("".join(generated), encoding="utf-8")
    vc = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207")
    sdk = Path("C:/Program Files (x86)/Windows Kits/10")
    version = "10.0.26100.0"
    env = dict(os.environ)
    env["INCLUDE"] = ";".join(str(p) for p in (vc / "include", sdk / f"Include/{version}/ucrt",
                                                  sdk / f"Include/{version}/shared", sdk / f"Include/{version}/um"))
    env["LIB"] = ";".join(str(p) for p in (vc / "lib/x64", sdk / f"Lib/{version}/ucrt/x64",
                                              sdk / f"Lib/{version}/um/x64"))
    exe = OUT / "test.exe"
    subprocess.run([str(vc / "bin/Hostx64/x64/cl.exe"), "/nologo", "/EHsc", "/std:c++17", "/W3", "/O2",
                    "/I" + str(ROOT / "tools/tests/display_hybrid_native/stubs"),
                    "/I" + str(ROOT / "Module" / MODULES[0] / "src"),
                    "/I" + str(HERE), str(cpp), "/Fo" + str(OUT) + "/", "/Fe" + str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
