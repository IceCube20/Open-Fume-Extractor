"""Export original Arduino HTML renderers with host-only, fictional UI data."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src"
OUT = ROOT / "tools/tests/build-checks/demo-native"


def literals(text):
    """C++ lexical string/comment spans, including raw literals with embedded JS."""
    index = 0
    while index < len(text):
        start = index
        raw = re.match(r'(?:u8|u|U|L)?R"([^ ()\\\t\r\n]{0,16})\(', text[index:])
        if raw:
            end = text.find(")" + raw[1] + '"', index + raw.end())
            if end < 0:
                raise ValueError("Unterminated C++ raw string")
            index = end + len(raw[1]) + 2
            yield start, index, "raw", text[start + raw.end():end]
        elif text.startswith("//", index):
            index = text.find("\n", index)
            if index < 0: index = len(text)
            yield start, index, "comment", ""
        elif text.startswith("/*", index):
            end = text.find("*/", index + 2)
            if end < 0: raise ValueError("Unterminated C++ comment")
            index = end + 2
            yield start, index, "comment", ""
        elif text[index] in {'"', "'"}:
            quote = text[index]
            index += 1
            while index < len(text):
                if text[index] == "\\": index += 2
                elif text[index] == quote:
                    index += 1
                    break
                else: index += 1
            yield start, index, "quoted", ""
        else:
            index += 1


def function(text, name):
    match = re.search(r"^(?:static|inline)\b[^\n;]*\b" + name + r"\s*\(", text, re.M)
    if not match:
        raise ValueError("UI function not found: " + name)
    begin = text.index("{", match.start())
    ignored = {start: end for start, end, _, _ in literals(text[begin:])}
    depth, index = 0, begin
    while index < len(text):
        relative = index - begin
        if relative in ignored:
            index = begin + ignored[relative]
            continue
        if text[index] == "{": depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0: return text[match.start():index + 1]
        index += 1
    raise ValueError("Unterminated UI function: " + name)


def compiler():
    if os.name != "nt":
        binary = shutil.which("g++") or shutil.which("clang++")
        if not binary: raise RuntimeError("Host C++17 compiler required for original UI export")
        return [binary, "-std=c++17", "-O0"], dict(os.environ), False
    base = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC")
    folders = sorted(base.glob("*"), key=lambda p: tuple(int(x) for x in p.name.split(".")))
    vc = next(p for p in reversed(folders) if (p / "bin/Hostx64/x64/cl.exe").exists())
    sdk = Path("C:/Program Files (x86)/Windows Kits/10")
    version = sorted((sdk / "Include").iterdir(), key=lambda p: tuple(int(x) for x in p.name.split(".")))[-1].name
    env = dict(os.environ)
    env["INCLUDE"] = ";".join(str(p) for p in (vc / "include", sdk / f"Include/{version}/ucrt", sdk / f"Include/{version}/shared", sdk / f"Include/{version}/um"))
    env["LIB"] = ";".join(str(p) for p in (vc / "lib/x64", sdk / f"Lib/{version}/ucrt/x64", sdk / f"Lib/{version}/um/x64"))
    return [str(vc / "bin/Hostx64/x64/cl.exe"), "/nologo", "/EHsc", "/std:c++17", "/utf-8", "/W3"], env, True



def native_strings(text, directory):
    """Preserve static C++ text while avoiding MSVC's literal-size limit."""
    def string_atom(token):
        if token.startswith('R"'):
            span = next(literals(token))
            value = span[3]
            if len(value.encode("utf-8")) > 7000:
                import hashlib
                name = "text-" + hashlib.sha256(value.encode("utf-8")).hexdigest()[:20] + ".txt"
                (directory / name).write_text(value, encoding="utf-8", newline="\n")
                return 'fixture_literal("' + name + '")'
            return token
        if token.startswith('"') and len(token) > 7000:
            units = re.findall(r'\\(?:u[0-9a-fA-F]{4}|U[0-9a-fA-F]{8}|x[0-9a-fA-F]+|[0-7]{1,3}|.)|[^\\]', token[1:-1], re.S)
            chunks, part = [], ""
            for unit in units:
                if len(part) + len(unit) > 6000:
                    chunks.append('String("' + part + '")'); part = ""
                part += unit
            if part: chunks.append('String("' + part + '")')
            return "(" + "+".join(chunks) + ")"
        return token

    def expression(value):
        atoms, at = [], 0
        spans = {a: (b, kind) for a, b, kind, _ in literals(value)}
        while at < len(value):
            if value[at].isspace(): at += 1; continue
            if at in spans:
                end, kind = spans[at]
                if kind == "comment": at = end; continue
                atoms.append("String(" + string_atom(value[at:end]) + ")"); at = end; continue
            match = re.match(r"[A-Za-z_]\w*", value[at:])
            if not match:
                raise ValueError("Non-static text in F/macro: " + value[:180])
            end = at + match.end()
            if end < len(value) and value[end] == "(":
                depth, cursor = 1, end + 1
                while depth:
                    if value[cursor] == "(": depth += 1
                    elif value[cursor] == ")": depth -= 1
                    cursor += 1
                end = cursor
            atoms.append("String(" + value[at:end] + ")"); at = end
        return "(" + "+".join(atoms) + ")"

    edits = []
    spans = {a: (b, kind) for a, b, kind, _ in literals(text)}
    for match in re.finditer(r"^#define[ \t]+(OFE_[A-Z0-9_]+)[ \t]+", text, re.M):
        start = match.end()
        if not (text[start:].startswith('"') or text[start:].startswith('R"')): continue
        end = start
        while end < len(text) and text[end] != "\n":
            if end in spans: end = spans[end][0]
            else: end += 1
        edits.append((start, end, expression(text[start:end])))
    for start, end, replacement in reversed(edits):
        text = text[:start] + replacement + text[end:]

    spans = {a: b for a, b, _, _ in literals(text)}
    edits, at = [], 0
    while at < len(text):
        if at in spans: at = spans[at]; continue
        match = re.match(r"\bF\s*\(", text[at:])
        if match:
            start, cursor, depth = at, at + match.end(), 1
            content_start = cursor
            while depth:
                if cursor in spans: cursor = spans[cursor]; continue
                if text[cursor] == "(": depth += 1
                elif text[cursor] == ")": depth -= 1
                cursor += 1
            edits.append((start, cursor, expression(text[content_start:cursor - 1])))
            at = cursor
        else: at += 1
    for start, end, replacement in reversed(edits):
        text = text[:start] + replacement + text[end:]
    return text

def export():
    OUT.mkdir(parents=True, exist_ok=True)
    read = lambda name: (SRC / name).read_text(encoding="utf-8-sig")
    shell = read("WebShell.inc.h")
    sections = [
        '#include "fixture.h"\n',
        shell,
        '#include "WebHardwareInfo.h"\n',
        function(read("WebConfig.inc.h"), "web_append_wifi_scan_controls"),
        function(read("WebConfig.inc.h"), "web_append_ipv4_settings"),
        '#include "WebAudioClipUi.h"\n',
        '#include "audio-ui.h"\n',
        '#include "HostedC6WebUi.h"\n',
        function(read("WebHostedC6.inc.h"), "append_hosted_c6_ui"),
        '#include "WebDiagnosticExports.h"\n',
        '#include "quality-ui.h"\n',
        function(read("WebConfig.inc.h"), "web_handle_config"),
        function(read("WebUpdate.inc.h"), "update_page"),
        function(read("WebDiagnostics.inc.h"), "web_handle_diagnostics"),
        r'''
int main(int argc,char** argv){
  if(argc!=2)return 2;
  fixture_root=argv[1];
  for(const char* language:{"de","en"}){
    strcpy(web_lang,language);
    web_handle_config(); save("config",language,web.result);
    save("update",language,update_page());
    web_handle_diagnostics(); save("diagnostics",language,web.result);
    String page;web_shell_begin(page,"USB / SD",web_text("Dateiverwaltung","File management"),"usb");
    page+=F("<section class='panel' id='usb-storage' data-usb-purpose='browser'></section>");
    web_shell_end(page);save("usb",language,page);
  }
}
''']
    audio = read("WebAudio.inc.h")
    audio = audio[audio.index("#define OFE_AUDIO_STYLE"):audio.index("static void append_audio_settings")]
    audio += function(read("WebAudio.inc.h"), "append_audio_settings")
    (OUT / "audio-ui.h").write_text(audio, encoding="utf-8")
    quality = read("WebRs485Quality.h")
    quality = quality[quality.index("#define"):quality.index("static void web_append_rs485_quality")] + function(quality, "web_append_rs485_quality")
    (OUT / "quality-ui.h").write_text(quality, encoding="utf-8")
    content = "\n".join(sections)
    # Large JS raw strings cannot be MSVC string literals. Load exact text from
    # local generated resources; the original renderer and branches still run.
    spans = list(literals(content))
    for start, end, kind, value in reversed(spans):
        if kind == "raw" and len(value) > 40000:
            name = "literal-" + str(start) + ".txt"
            (OUT / name).write_text(value, encoding="utf-8", newline="\n")
            content = content[:start] + 'fixture_literal("' + name + '")' + content[end:]
    for name in ("WebTypography.h", "WebFormStyles.h", "WebHeaderStyles.h", "WebTheme.h", "WebTransportIcons.h", "WebHttpsPolling.h", "WebAudioClipUi.h", "HostedC6WebUi.h", "HostedC6CatalogUi.h", "HostedC6UpstreamUi.h"):
        (OUT / name).write_text(native_strings(read(name), OUT), encoding="utf-8")
    for name in ("audio-ui.h", "quality-ui.h"):
        (OUT / name).write_text(native_strings((OUT / name).read_text(encoding="utf-8"), OUT), encoding="utf-8")
    (OUT / "pages.cpp").write_text(native_strings(content, OUT), encoding="utf-8")
    shutil.copyfile(ROOT / "tools/demo_native/fixture.h", OUT / "fixture.h")
    command, env, msvc = compiler()
    includes = [OUT, SRC, ROOT / "tools/demo_native", ROOT / "tools/tests/mcu_capacity_native/stubs"]
    binary = OUT / ("pages.exe" if msvc else "pages")
    if msvc:
        command += ["/I" + str(p) for p in includes] + [str(OUT / "pages.cpp"), "/Fo" + str(OUT) + "/", "/Fe" + str(binary)]
    else:
        command += ["-I" + str(p) for p in includes] + [str(OUT / "pages.cpp"), "-o", str(binary)]
    result = subprocess.run(command, env=env, cwd=OUT, capture_output=True, text=True, errors="replace")
    (OUT / "build.log").write_text(result.stdout + result.stderr, encoding="utf-8")
    if result.returncode:
        print("\n".join(line for line in (result.stdout + result.stderr).splitlines() if "error" in line.lower())[:16000])
        raise SystemExit("Native UI export failed; full log: " + str(OUT / "build.log"))
    subprocess.run([str(binary), str(OUT)], check=True)
    return {name: {lang: (OUT / f"{name}-{lang}.html").read_text(encoding="utf-8") for lang in ("de", "en")}
            for name in ("config", "update", "diagnostics", "usb")}


if __name__ == "__main__":
    export()
