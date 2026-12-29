"""Extract the production discovery reservation and wait loop for fake-clock tests."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[3]
source = (root / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MasterScheduler.cpp").read_text(encoding="utf-8")
header = (root / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MasterScheduler.h").read_text(encoding="utf-8")


def function(name, result="void"):
    start = source.index(result + " MasterScheduler::" + name + "(")
    pos = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[pos] == "{") - (source[pos] == "}")
        pos += 1
    return source[start:pos]


constant = re.search(r"^#define HOTPLUG_DISCOVERY_WINDOW_MS .+$", header, re.M)[0]
bus_header = (root / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/bus/Rs485PeripheralBus.h").read_text(encoding="utf-8-sig")
join_constant = re.search(r"^static constexpr uint8_t UID_DISCOVERY_JOIN_WINDOW_MS = .+$", bus_header, re.M)[0]
assert "link_.setPhysicalSendGuard(this" in function("begin")
assert "waitForDiscoveryWindow();" in function("begin")
Path(sys.argv[1]).write_text(
    "\n\n".join((constant, join_constant, function("reserveDiscoveryWindow"), function("reserveJoinWindow"), function("waitForDiscoveryWindow"))),
    encoding="utf-8",
)
Path(sys.argv[1]).with_name("generated_display_reply.inc.h").write_text(
    function("handleAsyncDisplayFrame", "bool"), encoding="utf-8"
)
