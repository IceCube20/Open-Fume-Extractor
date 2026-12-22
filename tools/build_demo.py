"""Build the static demo from reviewed public UI sources, without firmware builds."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import tempfile
from export_demo_native import export as export_native_pages

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src"


def read(name):
    return (SRC / name).read_text(encoding="utf-8-sig")


def raw(name, tag):
    match = re.search(r'R"' + tag + r'\(([\s\S]*?)\)' + tag + '"', read(name))
    if not match:
        raise ValueError(f"Missing raw UI asset {name}: {tag}")
    return match[1]


def build(destination):
    destination.mkdir(parents=True, exist_ok=True)
    assets = destination / "assets"
    assets.mkdir(exist_ok=True)
    typography = json.loads(re.search(r'#define OFE_WEB_TYPOGRAPHY_STYLE ("[^\n]+?") OFE_WEB_FORM_STYLE', read("WebTypography.h"))[1])
    styles = typography + raw("WebFormStyles.h", "FORM") + raw("WebHeaderStyles.h", "HEADER") + raw("WebTheme.h", "THEME")
    macros = {"OFE_WEB_TYPOGRAPHY_STYLE": styles,
              "OFE_TRANSPORT_HEADER_HTML": raw("WebTransportIcons.h", "ICON"),
              "MASTER_MCU_MODEL": "MCU-P4"}
    def resolve(text):
        def replace(match):
            if match[1] not in macros:
                raise ValueError("Unreviewed UI macro: " + match[1])
            return macros[match[1]]
        result = re.sub(r'\)HTML" (\w+) R"HTML\(', replace, text)
        if ')HTML"' in result:
            raise ValueError("Unresolved C++ expression in demo UI")
        return result
    parts = re.findall(r'static const char html[12]\[\] PROGMEM = R"HTML\(([\s\S]*?)\)HTML";', read("WebStatus.inc.h"))
    if len(parts) != 2:
        raise ValueError("Status UI layout changed; review demo extraction")
    first, second = map(resolve, parts)
    shared = raw("WebTransportIcons.h", "ICONS") + raw("WebShell.inc.h", "JS")
    automation = raw("WebAutomationSignals.h", "HTML")
    prefix = first[:first.index("<main>") + len("<main>")]
    logic_source = read("WebLogic.inc.h").split("static void web_handle_logic() {", 1)[1]
    logic = re.search(r'html \+= F\(R"HTML\(([\s\S]*?)\)HTML"\);', logic_source)[1]
    shell_css = json.loads(re.search(r'html \+= F\(("</title><style>[^\n]+?") OFE_WEB_TYPOGRAPHY_STYLE', read("WebShell.inc.h"))[1])
    shell_css = re.search(r"<style>([\s\S]*?)</style>", shell_css)[1]
    pages = {
        "status": first + shared + automation + second,
        "prefix": prefix.replace("<main>", "<style>" + shell_css + "</style><main>") + shared,
        "logic": prefix + shared + automation + logic + "</main></body></html>",
        "usb": prefix + shared + '<section class="panel" id="usb-storage" data-usb-purpose="browser"></section><script src="/usb/ui.js"></script></main></body></html>',
    }
    pages["native"] = export_native_pages()
    source_files = [
        "WebStatus.inc.h", "WebFormStyles.h", "WebHeaderStyles.h", "WebTheme.h",
        "WebTypography.h", "WebTransportIcons.h", "WebShell.inc.h", "WebAutomationSignals.h",
        "WebLogic.inc.h", "WebLogicResponsive.h", "WebLogicConnections.h", "WebUsbStorageUi.h",
        "MasterBuildConfig.h",
        "WebConfig.inc.h", "WebUpdate.inc.h", "WebDiagnostics.inc.h",
        "WebHardwareInfo.h", "WebAudio.inc.h", "WebAudioClipUi.h",
        "WebHostedC6.inc.h", "HostedC6WebUi.h", "HostedC6CatalogUi.h",
        "HostedC6UpstreamUi.h", "WebDiagnosticExports.h", "WebRs485Quality.h",
    ]
    config = read("MasterBuildConfig.h")
    firmware = ".".join(re.search(r"#define MASTER_FW_" + part + r"\s+(\d+)", config)[1] for part in ("MAJOR", "MINOR", "PATCH")) + "RC"
    info = {"schema": 1, "firmware": firmware, "sources": {
        name: hashlib.sha256((SRC / name).read_bytes()).hexdigest() for name in source_files
    }}
    info["display_sources"] = {name: hashlib.sha256((ROOT / "Module/DisplayModule_P4_800x480" / name).read_text(encoding="utf-8-sig").encode("utf-8")).hexdigest()
        for name in ("DisplayModule_P4_800x480.ino", "src/OfeDisplayUi.h", "src/OfeDisplaySettingsUi.inc.h",
                     "src/OfeDisplayBridgeHomeUi.inc.h", "src/OfeDisplayModuleCardsUi.inc.h", "src/OfeDisplayHeaderUi.h", "src/OfeFanIcon.h")}
    info["host_fixture"] = {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest()
        for name in ("tools/export_demo_native.py", "tools/demo_native/fixture.h")}
    fan_source = (ROOT / "Module/DisplayModule_P4_800x480/src/OfeFanIcon.h").read_text(encoding="utf-8-sig")
    fan_array = re.search(r"fan_icon_map\[\] = \{([\s\S]*?)\};", fan_source)[1]
    fan = [int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", fan_array)]
    if len(fan) != 21 * 21:
        raise ValueError("Display fan raster changed; review demo rendering")
    eco = re.search(r'id="master_eco_icon"[^>]*>(<svg[\s\S]*?</svg>)', read("WebStatus.inc.h"))[1]
    payload = json.dumps({"meta": info, "pages": pages, "icons": {"fan": fan, "eco": eco}}, ensure_ascii=False, separators=(",", ":")) + "\n"
    (destination / "pages.json").write_text(payload, encoding="utf-8", newline="\n")
    for filename, tag, output in (
        ("WebLogicResponsive.h", "LOGICCSS", "responsive.css"),
        ("WebLogicResponsive.h", "LOGICUI", "responsive.js"),
        ("WebLogicConnections.h", "LOGICWIRE", "connections.js"),
        ("WebUsbStorageUi.h", "USBJS", "usb-ui.js"),
    ):
        data = raw(filename, tag).replace("import('/logic/router.mjs')", "import(new URL('assets/router.js', document.baseURI).href)")
        data = data.replace("AvoidLib.load('/logic/libavoid.wasm')", "AvoidLib.load(new URL('assets/libavoid.wasm', document.baseURI).href)")
        (assets / output).write_text(data, encoding="utf-8", newline="\n")
    vendor = ROOT / "assets/vendor/libavoid"
    for filename in ("index.js", "libavoid.wasm", "LICENSE", "README.md"):
        shutil.copyfile(vendor / filename, assets / ("router.js" if filename == "index.js" else filename))
    (assets / "router.mjs").unlink(missing_ok=True)
    shutil.copyfile(ROOT / "assets/IceCube20_96.png", assets / "logo.png")
    for filename in ("soldering-iron.svg", "car-brake-parking.svg"):
        shutil.copyfile(ROOT / "assets" / filename, assets / filename)
    font = assets / "montserrat"
    font.mkdir(exist_ok=True)
    for filename in ("montserrat-latin-500-normal.woff2", "LICENSE", "README.md"):
        shutil.copyfile(ROOT / "assets/vendor/montserrat" / filename, font / filename)
    print(f"Built demo UI: {len(source_files)} public source hashes, {len(pages)} templates")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "demo")
    parser.add_argument("--check", action="store_true", help="Compare generated assets without changing the published demo")
    args = parser.parse_args()
    if args.check:
        with tempfile.TemporaryDirectory(prefix="ofe-demo-") as temporary:
            generated = Path(temporary)
            build(generated)
            different = [str(file.relative_to(generated)) for file in generated.rglob("*") if file.is_file() and
                         (not (args.out / file.relative_to(generated)).is_file() or file.read_bytes() != (args.out / file.relative_to(generated)).read_bytes())]
            if different:
                raise SystemExit("Demo assets stale: " + ", ".join(different) + "; run tools/build_demo.py")
        print("Generated demo assets are current")
    else:
        build(args.out)
