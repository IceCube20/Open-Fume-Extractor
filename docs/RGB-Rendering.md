> **Versionsbezogene Referenz / Versioned reference**
>
> Aktuelle Anleitung: [Deutsch](de/README.md) | [English](en/README.md).
> Dieser Bericht bewahrt seinen ursprünglichen Stand. Alte Versuche sind keine aktuelle Freigabe.
> This report preserves its original context. Older trials are not current approvals.

# Confirmed RGB Rendering

## Deutsch

Die bestaetigten Verbesserungen sind in den normalen Firmwareordnern enthalten:

| Firmware | Version | Getestete Konfiguration |
| --- | --- | --- |
| `Module/DisplayModule_800x480` | 1.4.77RC | 180 Grad, PSRAM/Flash 80 MHz, PCLK 16 MHz, B40 SRAM, Bounce 10 |
| `Module/DisplayModule_P4_800x480` | 1.0.34RC | 0 Grad, PCLK 24 MHz, B60 SRAM mit Fallback, Bounce 20, P4-SDK PSRAM 200 MHz |

Beide nutzen zwei PSRAM-Framebuffer, bestaetigte Bilduebergabe, Overlap mit dem
naechsten SRAM-Tile, exakte Reparatur alter Bildbereiche und den Cache fuer die
unveraenderten Originalschriftzeichen. Ein sichtbarer oder noch wartender
Framebuffer wird nicht beschrieben. Bei einer fehlgeschlagenen Bilduebergabe
stoppen weitere Schreibzugriffe; ein Neustart bleibt als Wiederherstellung moeglich.

Beim P4 werden PPA-geeignete Fuellflaechen bis einschliesslich 65536 geclippte
Pixel von der CPU gezeichnet. Bilder behalten ihre bisherige PPA-Auswahl.
Der reine Software-Build bleibt unterstuetzt. Boardpins, Busprotokoll, BLE,
WLAN und OTA-Zielkennungen bleiben unveraendert.

Die zusaetzlichen Zeitmessungen, RGB-Synchronisationszaehler und A/B-Befehle
`rgbcopy`, `rgbpipeline`, `ppafill` und `rgbtiming` sind nicht Teil der normalen
Firmware. Die bereits vorhandene allgemeine `perf`-Ausgabe und der normale
Display-Benchmark bleiben erhalten; `OFE_RGB_RENDER_DIAGNOSTICS` ist im
normalen `build_opt.h` auf 0 gesetzt.

Die Teststaende und deren Binaerdateien bleiben separat erhalten. Fuenf alte
Generator-Eingabedateien liegen byteidentisch unter
`tools/benchmarks/baselines/rgb-rendering` mit SHA-256-Liste. Historische
Testgeneratoren verwenden diese Eingaben statt der geaenderten normalen
Renderdateien. Der regulaere P4-Generator erzeugt weiterhin den aktuellen Port
aus dem normalen S3-UI-Quellcode.

Die normalen Versionen muessen neu kompiliert werden; alte `.bin`-Dateien
werden durch die Quellcode-Uebernahme nicht aktuell. Die Uebernahme allein
installiert nichts auf einem Display und ersetzt keine SDKs oder Bibliotheken.

## English

The normal RGB firmware folders now contain the confirmed renderer: S3
`1.4.77RC` and P4 `1.0.34RC`. They retain their separate board pins, clocks,
orientation and memory profiles shown above. Both use synchronized double
PSRAM framebuffers, overlapping SRAM rendering, exact deferred damage repair
and the original-font A8 cache. Writes stop if framebuffer ownership is uncertain.

The P4 CPU-fill cutoff is fixed at 65536 clipped pixels; PPA image selection and
the software-only renderer remain supported. No additional timing recorder,
RGB synchronization statistics or A/B CLI controls are included. Existing
ordinary diagnostics remain available, with detailed profiling disabled.

The P4 preparation generator includes these changes, so regeneration does not
restore the old single-buffer renderer. Historical experiments retain archived
legacy generator inputs and separate source/binary folders. Rebuild both normal
sketches before installation; existing binaries and flashed devices are not
updated merely by changing these sources. No SDK/library installation is needed.

## Verification

```text
python tools/boards/prepare_elecrow_p4.py --check
python -m unittest tools.tests.test_rgb_production_rendering tools.tests.test_p4_preparation_source tools.tests.test_rgb_render_trial tools.tests.test_p4_rgb_pipeline_trial
powershell -NoProfile -File tools/tests/display_hybrid_native/run_rgb_production.ps1
powershell -NoProfile -File tools/tests/display_hybrid_native/run_p4_ppa_fill_selector.ps1
python tools/tests/check_rgb_promoted_syntax.py s3
python tools/tests/check_rgb_promoted_syntax.py p4
```

The last two checks use real compiler/SDK flags from the confirmed local trial
build caches. They compile-check the current normal source and headers, including
PPA and software configurations on P4; they are not full firmware links or uploads.
