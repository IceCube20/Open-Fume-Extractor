"""Native desktop interface for offline OFE crash reports."""

from __future__ import annotations

import json
import ctypes
import os
from pathlib import Path
import queue
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from crash_backend import export_report, run_worker


class CrashViewer:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title("OFE Crash Viewer")
        self.root.geometry("1080x800")
        self.root.minsize(760, 630)
        self.result = None
        self.busy = False
        self.cancel = threading.Event()
        self.messages = queue.Queue()
        self.dump = tk.StringVar()
        self.elf = tk.StringVar()
        self.gdb = tk.StringVar()
        self.status = tk.StringVar(value="Bereit")
        self.summary = tk.StringVar(value="Kein Bericht")
        self._style()
        self._layout()
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        self.root.after(100, self.poll)

    def _style(self):
        self.root.configure(bg="#181d22")
        style = ttk.Style(self.root)
        style.theme_use("clam")
        style.configure(".", background="#181d22", foreground="#e3e9ee", font=("Segoe UI", 10))
        style.configure("TFrame", background="#181d22")
        style.configure("TLabel", background="#181d22", foreground="#d7e0e6")
        style.configure("Heading.TLabel", font=("Segoe UI", 21, "bold"), foreground="#eef4f7")
        style.configure("Muted.TLabel", foreground="#9baab5")
        style.configure("Summary.TLabel", foreground="#50d5cf", font=("Segoe UI", 11, "bold"))
        style.configure("TEntry", fieldbackground="#252d35", foreground="#edf2f5", padding=7,
                        insertcolor="#edf2f5", bordercolor="#44525e")
        style.map("TEntry", fieldbackground=[("disabled", "#20262c")])
        style.configure("TButton", padding=(13, 8), background="#303c47", foreground="#eef4f7",
                        bordercolor="#465866", focuscolor="#50d5cf")
        style.map("TButton", background=[("active", "#435968"), ("disabled", "#242b32")],
                  foreground=[("disabled", "#78858f")])
        style.configure("Primary.TButton", background="#267e85", font=("Segoe UI", 10, "bold"))
        style.map("Primary.TButton", background=[("active", "#339ca4"), ("disabled", "#28373b")])
        style.configure("TNotebook", borderwidth=0, tabmargins=(0, 0, 0, 4))
        style.configure("TNotebook.Tab", padding=(16, 8), background="#252e36")
        style.map("TNotebook.Tab", background=[("selected", "#34515a")], foreground=[("selected", "#ffffff")])
        style.configure("Horizontal.TProgressbar", background="#50d5cf", troughcolor="#29333c")

    def _layout(self):
        outer = ttk.Frame(self.root, padding=24)
        outer.pack(fill="both", expand=True)
        outer.columnconfigure(0, weight=1)
        outer.rowconfigure(4, weight=1)
        header = ttk.Frame(outer)
        header.grid(row=0, column=0, sticky="ew", pady=(0, 20))
        ttk.Label(header, text="OFE Crash Viewer", style="Heading.TLabel").pack(side="left")
        ttk.Label(header, text="OFFLINE", style="Summary.TLabel").pack(side="right", padx=4)

        files = ttk.Frame(outer)
        files.grid(row=1, column=0, sticky="ew")
        files.columnconfigure(1, weight=1)
        self.file_controls = []
        for row, (label, var, kind) in enumerate((("Crash-Dump", self.dump, "dump"),
                                                 ("Firmware-ELF", self.elf, "elf"),
                                                 ("Debugger", self.gdb, "gdb"))):
            ttk.Label(files, text=label).grid(row=row, column=0, sticky="w", padx=(0, 14), pady=6)
            entry = ttk.Entry(files, textvariable=var)
            entry.grid(row=row, column=1, sticky="ew", pady=6)
            button = ttk.Button(files, text="Ausw\u00e4hlen\u2026", command=lambda k=kind: self.choose(k))
            button.grid(row=row, column=2, padx=(10, 0), pady=6)
            self.file_controls.extend((entry, button))
        ttk.Label(files, text="Debugger leer lassen: automatisch suchen", style="Muted.TLabel").grid(
            row=3, column=1, sticky="w", pady=(0, 8))

        actions = ttk.Frame(outer)
        actions.grid(row=2, column=0, sticky="ew", pady=(8, 16))
        self.run_button = ttk.Button(actions, text="Bericht erstellen", style="Primary.TButton", command=self.start)
        self.run_button.pack(side="left")
        self.stop_button = ttk.Button(actions, text="Abbrechen", command=self.cancel.set, state="disabled")
        self.stop_button.pack(side="left", padx=8)
        self.json_button = ttk.Button(actions, text="JSON exportieren", command=lambda: self.export("json"), state="disabled")
        self.json_button.pack(side="right")
        self.text_button = ttk.Button(actions, text="Text exportieren", command=lambda: self.export("txt"), state="disabled")
        self.text_button.pack(side="right", padx=8)

        self.summary_label = ttk.Label(outer, textvariable=self.summary, style="Summary.TLabel", wraplength=950)
        self.summary_label.grid(row=3, column=0, sticky="w", pady=(0, 10))
        tabs = ttk.Notebook(outer)
        tabs.grid(row=4, column=0, sticky="nsew")
        self.report_text = self.text_tab(tabs, "Bericht")
        self.decoder_text = self.text_tab(tabs, "Decoder-Ausgabe")
        self.progress = ttk.Progressbar(outer, mode="indeterminate")
        self.progress.grid(row=5, column=0, sticky="ew", pady=(14, 8))
        bottom = ttk.Frame(outer)
        bottom.grid(row=6, column=0, sticky="ew")
        bottom.columnconfigure(0, weight=1)
        self.status_label = ttk.Label(bottom, textvariable=self.status, style="Muted.TLabel", wraplength=950)
        self.status_label.grid(row=0, column=0, sticky="w")
        ttk.Label(bottom, text="Berichte k\u00f6nnen Zugangsdaten enthalten.", style="Muted.TLabel").grid(row=1, column=0, sticky="w", pady=(4, 0))
        self.set_text(self.report_text, "")
        outer.bind("<Configure>", lambda event: self.wrap_labels(max(300, event.width - 48)))

    def wrap_labels(self, width):
        self.summary_label.configure(wraplength=width)
        self.status_label.configure(wraplength=width)

    @staticmethod
    def text_tab(tabs, title):
        frame = ttk.Frame(tabs)
        frame.rowconfigure(0, weight=1)
        frame.columnconfigure(0, weight=1)
        text = tk.Text(frame, wrap="word", bg="#10171c", fg="#dce6ec", insertbackground="#dce6ec",
                       selectbackground="#285e6e", relief="flat", padx=16, pady=14,
                       font=("Consolas", 10), state="disabled")
        text.grid(row=0, column=0, sticky="nsew")
        scroll = ttk.Scrollbar(frame, orient="vertical", command=text.yview)
        scroll.grid(row=0, column=1, sticky="ns")
        text.configure(yscrollcommand=scroll.set)
        tabs.add(frame, text=title)
        return text

    @staticmethod
    def set_text(widget, value):
        widget.configure(state="normal")
        widget.delete("1.0", "end")
        widget.insert("1.0", value)
        widget.configure(state="disabled")

    def choose(self, kind):
        types = {"dump": [("ESP Crash-Dump", "*.bin"), ("Alle Dateien", "*.*")],
                 "elf": [("Firmware-ELF", "*.elf"), ("Alle Dateien", "*.*")],
                 "gdb": [("Espressif GDB", "*gdb.exe"), ("Alle Dateien", "*.*")]}
        path = filedialog.askopenfilename(parent=self.root, title={"dump": "Crash-Dump ausw\u00e4hlen", "elf": "Passende Firmware-ELF ausw\u00e4hlen", "gdb": "Espressif-Debugger ausw\u00e4hlen"}[kind], filetypes=types[kind])
        if path:
            {"dump": self.dump, "elf": self.elf, "gdb": self.gdb}[kind].set(path)
            self.root.update_idletasks()
            self.file_controls[{"dump": 0, "elf": 2, "gdb": 4}[kind]].xview_moveto(1)

    def set_busy(self, busy):
        self.busy = busy
        for widget in self.file_controls + [self.run_button]:
            widget.configure(state="disabled" if busy else "normal")
        self.stop_button.configure(state="normal" if busy else "disabled")
        for widget in (self.text_button, self.json_button):
            widget.configure(state="normal" if not busy and self.result else "disabled")
        if busy:
            self.progress.configure(mode="indeterminate")
            self.progress.start(12)
        else:
            self.progress.stop()
            self.progress.configure(mode="determinate", value=0)

    def start(self):
        if self.busy:
            return
        if not self.dump.get().strip():
            messagebox.showwarning("Crash-Dump fehlt", "Bitte zuerst eine Crash-.bin ausw\u00e4hlen.", parent=self.root)
            return
        self.result = None
        self.cancel.clear()
        self.set_busy(True)
        self.status.set("Dump pr\u00fcfen und Bericht erstellen\u2026")
        self.summary.set("Auswertung l\u00e4uft")
        self.set_text(self.report_text, "")
        self.set_text(self.decoder_text, "")
        inputs = (self.dump.get().strip(), self.elf.get().strip(), self.gdb.get().strip())
        threading.Thread(target=self.worker, args=inputs, daemon=True).start()

    def worker(self, dump, elf, gdb):
        try:
            self.messages.put(("result", run_worker(dump, elf, gdb, cancel=self.cancel)))
        except Exception as error:
            self.messages.put(("error", str(error)))

    def poll(self):
        try:
            kind, value = self.messages.get_nowait()
            if kind == "result":
                self.result = value
                self.set_text(self.report_text, value["report"])
                self.set_text(self.decoder_text, value["decoder_output"])
                meta = value.get("metadata", {})
                label = {"ready": "Bericht erstellt", "partial": "Teilbericht \u00b7 Debugger-Fehler", "mismatch": "ELF passt nicht zum Dump",
                         "metadata": "Dump g\u00fcltig \u00b7 ELF fehlt", "missing_debugger": "Debugger fehlt", "error": "Auswertung fehlgeschlagen"}[value["status"]]
                self.summary.set(label + (f"  |  {meta['chip'].upper()}  |  {meta['dump_bytes'] / 1024:.1f} KiB" if meta else ""))
                self.status.set(value.get("message") or "Abgeschlossen")
            else:
                self.result = None
                self.summary.set("Kein vollst\u00e4ndiger Bericht")
                self.status.set("Abgebrochen" if self.cancel.is_set() else "Fehler")
                self.set_text(self.report_text, value)
            self.set_busy(False)
        except queue.Empty:
            pass
        self.root.after(100, self.poll)

    def export(self, kind):
        if not self.result or self.busy:
            return
        path = filedialog.asksaveasfilename(parent=self.root, title="Bericht exportieren", defaultextension="." + kind,
                                          initialfile="ofe-crash-report." + kind,
                                          filetypes=[("Text" if kind == "txt" else "JSON", "*." + kind)])
        if path:
            try:
                target = Path(path).resolve()
                inputs = (Path(value).expanduser().resolve() for value in (self.dump.get(), self.elf.get(), self.gdb.get()) if value)
                if target in inputs:
                    raise ValueError("Eingabedateien d\u00fcrfen nicht \u00fcberschrieben werden.")
                export_report(self.result, str(target), kind)
                self.status.set("Exportiert: " + str(target))
            except (OSError, ValueError) as error:
                messagebox.showerror("Export fehlgeschlagen", str(error), parent=self.root)

    def close(self):
        if self.busy:
            if not messagebox.askyesno("Auswertung beenden?", "Die laufende Auswertung abbrechen und schlie\u00dfen?", parent=self.root):
                return
            self.cancel.set()
            self.root.withdraw()
            self.root.after(100, self.close_when_idle)
        else:
            self.root.destroy()

    def close_when_idle(self):
        if self.busy:
            self.root.after(100, self.close_when_idle)
        else:
            self.root.destroy()


def enable_dpi_awareness():
    if os.name == "nt":
        try:
            ctypes.windll.shcore.SetProcessDpiAwareness(1)
        except (AttributeError, OSError):
            pass


def main():
    enable_dpi_awareness()
    root = tk.Tk()
    CrashViewer(root)
    root.mainloop()


if __name__ == "__main__":
    main()
