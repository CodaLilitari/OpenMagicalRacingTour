"""OpenMagicalRacingTour desktop setup. Python 3.10+ with Tk, no game assets."""
from dataclasses import asdict
import json
import os
from pathlib import Path
import queue
import uuid
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "tools"))
import setup_player as setup

BG = "#101b30"
INK = "#f3f7ff"
SUB = "#b7c6df"
TEAL = "#66edce"
MUTED = "#253957"
GOLD = "#ffd673"


class Launcher:
    def __init__(self, root):
        self.root = root
        self.busy = False
        self.pending = queue.Queue()
        self.proc = None
        self.player = None
        self.root.title("OpenMagicalRacingTour  /  Setup")
        self.root.configure(bg=BG)
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        font = "Segoe UI" if os.name == "nt" else "DejaVu Sans"
        root.option_add("*Font", (font, 10))
        root.option_add("*tearOff", False)
        style = ttk.Style(root)
        style.theme_use("clam")
        style.configure(".", font=(font, 10))
        style.configure("TFrame", background=BG)
        style.configure("TCheckbutton", background=BG, foreground=INK, indicatorbackground=SUB)
        style.map("TCheckbutton", background=[("active", BG)],
                  foreground=[("disabled", SUB)], indicatorbackground=[("selected", TEAL)])
        style.configure("TButton", background=MUTED, foreground=INK, borderwidth=0, padding=(10, 7))
        style.map("TButton", background=[("active", "#395471")], foreground=[("disabled", "#8696a9")])
        style.configure("Go.TButton", background=TEAL, foreground=BG, font=(font, 10, "bold"), padding=(16, 9))
        style.map("Go.TButton", background=[("disabled", MUTED), ("active", "#abffe6")],
                  foreground=[("disabled", SUB)])
        style.configure("TEntry", padding=5, fieldbackground="#f3f6fb", foreground=BG)
        style.configure("TCombobox", padding=4)
        style.configure("TProgressbar", background=TEAL, troughcolor=MUTED, borderwidth=0, thickness=4)
        card = ttk.Frame(root, padding=(24, 16, 24, 18))
        card.pack(fill="both", expand=True)
        card.columnconfigure(1, weight=1)
        self.panel = card
        top = ttk.Frame(card)
        top.grid(row=0, column=0, columnspan=3, sticky="ew", pady=(0, 6))
        top.columnconfigure(1, weight=1)
        mark = tk.Canvas(top, width=40, height=34, highlightthickness=0, bg=BG)
        for i in range(4):
            for j in range(4):
                x, y = i * 8 + (3-j) * 2, j * 8
                mark.create_rectangle(x, y, x + 8, y + 8, fill=TEAL if (i+j) % 2 else MUTED, width=0)
        mark.grid(row=0, column=0, padx=(0, 10))
        tk.Label(top, text="OpenMagicalRacingTour", font=(font, 17, "bold"),
                 fg=INK, bg=BG, anchor="w").grid(row=0, column=1, sticky="ew")
        tk.Label(top, text=setup.VERSION, bg=BG, fg=GOLD).grid(row=0, column=2)
        self.text(1, "Dreamcast US V1.001    /    Build from your own disc or open an existing player.", SUB)
        self.out = tk.StringVar(value=str(setup.last_player() or ROOT.parent / ("MagicalRacing-" + setup.VERSION)))
        self.disc = tk.StringVar()
        self.win = tk.StringVar()
        self.sdl = tk.StringVar()
        self.cc = tk.StringVar()
        self.players = tk.StringVar(value="1")
        self.scale = tk.StringVar(value="2")
        self.msaa = tk.StringVar(value="0")
        self.tex = tk.StringVar(value="dreamcast")
        self.wide = tk.BooleanVar()
        self.full = tk.BooleanVar()
        self.coach = tk.BooleanVar()
        self.direct = tk.BooleanVar()
        self.bundled = (ROOT / setup.portable.KIT_NAME).is_file()
        self.auto = tk.BooleanVar(value=os.name == "nt")
        self.field(2, "Player folder", self.out, self.select_out, "Choose")
        self.field(3, "Dreamcast disc", self.disc, lambda: self.browse(self.disc, "*.gdi *.chd"))
        self.field(4, "Windows disc", self.win, lambda: self.browse(self.win, "*.iso *.pkr"))
        self.text(5, "WINDOWS ARTWORK     Optional. Detail uses larger structural matches. Full also replaces same-size images.", SUB)
        line = ttk.Frame(card)
        line.grid(row=6, columnspan=3, sticky="ew", pady=(5, 6))
        for col, (label, value, items, width) in enumerate((
                ("Textures", self.tex, setup.PROFILES, 11), ("Players", self.players, range(1, 5), 3),
                ("Scale", self.scale, range(1, 9), 3), ("MSAA", self.msaa, setup.pkg.VALID_MSAA, 3))):
            tk.Label(line, bg=BG, fg=INK, text=label).grid(row=0, column=col*2, sticky="w")
            ttk.Combobox(line, state="readonly", textvariable=value, values=tuple(items),
                         width=width).grid(row=0, column=col*2 + 1, padx=(7, 15), sticky="w")
        flags = ttk.Frame(card)
        flags.grid(row=7, columnspan=3, sticky="w")
        for i, (label, value) in enumerate((("Widescreen", self.wide), ("Fullscreen", self.full),
                                             ("Practice display", self.coach), ("Read disc directly", self.direct))):
            ttk.Checkbutton(flags, text=label, variable=value).grid(row=0, column=i, padx=(0, 14))
        self.text(8, "Single-player practice compares lap splits or points to the nearest pickup. Direct reading saves disk space.", SUB)
        if os.name == "nt":
            caption = ("Use included Windows tools offline" if self.bundled else
                       "Download verified portable tools for Windows x64 on build (up to 198 MB)")
            ttk.Checkbutton(card, text=caption,
                            variable=self.auto, command=self.tools).grid(row=9, columnspan=3, sticky="w", pady=(6, 0))
        self.extra = ttk.Frame(card)
        self.extra.columnconfigure(1, weight=1)
        self.extra.grid(row=10, columnspan=3, sticky="ew")
        self.field(0, "Compiler", self.cc, lambda: self.browse(self.cc, "*"), frame=self.extra)
        self.field(1, "SDL3 SDK", self.sdl, lambda: self.browse(self.sdl, ""), frame=self.extra)
        self.text(11, "Enter skips the intro. Use arrows to steer, Space to accelerate, Left Shift to brake and E to hop.", GOLD)
        self.status = tk.StringVar(value="Choose a new player folder outside Git. Keep at least 4 GB free for setup.")
        tk.Label(card, textvariable=self.status, bg=MUTED, fg=INK, anchor="w", justify="left", height=2,
                 wraplength=680, padx=10, pady=5).grid(row=12, columnspan=3, sticky="ew", pady=(5, 0))
        self.bar = ttk.Progressbar(card, mode="indeterminate")
        self.bar.grid(row=13, columnspan=3, sticky="ew")
        buttons = ttk.Frame(card)
        buttons.grid(row=14, columnspan=3, sticky="ew", pady=(14, 0))
        buttons.columnconfigure(0, weight=1)
        self.actions = []
        for i, (label, method) in enumerate((("Load settings", self.reload), ("Build player", self.build),
                                               ("Save settings", self.save), ("Save and play", self.play))):
            button = ttk.Button(buttons, command=method, text=label, style="Go.TButton" if i == 3 else "TButton")
            button.grid(row=0, column=i, sticky="w", padx=(0 if not i else 10, 0))
            self.actions.append(button)
        self.tools()
        if (Path(self.out.get()) / setup.MANAGED).is_file():
            self.reload()

    def text(self, row, msg, color):
        tk.Label(self.panel, bg=BG, fg=color, text=msg, justify="left", anchor="w",
                 wraplength=690).grid(row=row, columnspan=3, sticky="ew", pady=5)

    def field(self, row, label, var, command, button="Browse", frame=None):
        frame = frame or self.panel
        tk.Label(frame, text=label, width=15, bg=BG, fg=INK, anchor="w").grid(row=row, column=0, sticky="w")
        ttk.Entry(frame, textvariable=var, width=48).grid(row=row, column=1, sticky="ew", padx=7, pady=4)
        ttk.Button(frame, text=button, command=command).grid(row=row, column=2)

    def tools(self):
        if self.auto.get():
            self.extra.grid_remove()
        else:
            self.extra.grid()

    def browse(self, var, pattern):
        if self.busy:
            return
        path = (filedialog.askopenfilename(parent=self.root, filetypes=[("Local files", pattern), ("All files", "*")])
                if pattern else filedialog.askdirectory(parent=self.root))
        if path:
            var.set(path)
            if var is self.win and self.tex.get() == "dreamcast":
                self.tex.set("detail")

    def select_out(self):
        if self.busy:
            return
        path = filedialog.askdirectory(parent=self.root, title="Choose an installed player or its new parent folder")
        if path:
            folder = Path(path)
            if (folder / setup.MANAGED).is_file():
                self.out.set(str(folder))
                self.reload()
            else:
                self.out.set(str(folder / ("MagicalRacing-" + setup.VERSION)))

    def reload(self):
        try:
            meta, cfg = setup.load(self.out.get())
            for var, value in ((self.players, cfg.players), (self.scale, cfg.scale), (self.msaa, cfg.msaa),
                               (self.wide, cfg.wide), (self.full, cfg.fullscreen), (self.coach, cfg.coach),
                               (self.tex, cfg.textures)):
                var.set(value)
            installed = ", ".join(["dreamcast", *setup.packs(meta)])
            self.status.set(f"Player {meta['version']} ready. Available profiles include {installed}.")
        except (ValueError, KeyError, TypeError, OSError) as exc:
            self.status.set(f"Could not load settings. {exc}")

    def config(self):
        return setup.Settings(int(self.players.get()), int(self.scale.get()), int(self.msaa.get()), self.wide.get(),
                              self.full.get(), self.coach.get(), self.tex.get()).validate()

    def remember(self):
        try:
            setup.remember(self.out.get())
        except (ValueError, KeyError, TypeError, OSError) as exc:
            self.status.set(f"Choose the player folder next time. {exc}")

    def save(self, play=False):
        try:
            if self.player is not None and self.player.poll() is None:
                raise ValueError("Close the game before saving settings")
            folder = Path(self.out.get()).resolve(strict=True)
            meta, current = setup.load(folder)
            config = self.config()
            if config.textures != "dreamcast" and config.textures not in setup.packs(meta):
                if not self.win.get().strip():
                    raise ValueError("Choose your UK Windows disc or LEVEL.PKR to install this profile.")
                job = dict(action="save", folder=str(folder), settings=asdict(config),
                           windows=str(Path(self.win.get()).absolute()))
                cmd = [self.python(), "-B", "-u", "-X", "utf8", str(ROOT / "tools/desktop.py")]
                self.start(cmd, folder, job=job, play=play)
                return False
            if config != current:
                setup.configure(folder, config)
            self.status.set("Settings saved. Saves and quick states are unchanged.")
            self.remember()
            return True
        except (ValueError, KeyError, TypeError, OSError) as exc:
            self.status.set(f"Could not save. {exc}")
            return False

    def play(self):
        if self.save(play=True):
            self.launch()

    def launch(self):
        try:
            self.player = setup.launch(self.out.get())
            self.status.set("Player launched. F11 switches fullscreen.")
        except (ValueError, KeyError, TypeError, OSError) as exc:
            self.status.set(str(exc))

    @staticmethod
    def python():
        exe = Path(sys.executable)
        return str(exe.with_name("python.exe") if exe.name.lower() == "pythonw.exe" else exe)

    def command(self):
        if not self.disc.get().strip() or not self.out.get().strip():
            raise ValueError("Select your Dreamcast image and a new player folder.")
        cfg = self.config()
        exe = self.python()
        dest = Path(self.out.get()).absolute()
        cmd = [str(exe), "-B", "-u", str(ROOT / "tools/setup_player.py"), str(Path(self.disc.get()).absolute()),
               str(dest), "--textures", cfg.textures, "--scale", str(cfg.scale), "--msaa", str(cfg.msaa),
               "--players", str(cfg.players)]
        if cfg.textures != "dreamcast":
            if not self.win.get().strip():
                raise ValueError("Select your Windows disc for this texture profile.")
            cmd.extend(["--windows", str(Path(self.win.get()).absolute())])
        if self.auto.get():
            if self.bundled:
                cmd.append("--bundled")
            else:
                cmd.extend(["--download", "--cache", str(dest.parent / "OMRT-tools")])
        else:
            if self.cc.get().strip():
                cc = self.cc.get().strip()
                cmd.extend(["--cc", str(Path(cc).absolute()) if Path(cc).is_file() else cc])
            if self.sdl.get().strip():
                cmd.extend(["--sdl", str(Path(self.sdl.get()).absolute())])
        for flag, selected in (("--coach", cfg.coach), ("--direct", self.direct.get()), ("--wide", cfg.wide),
                               ("--fullscreen", cfg.fullscreen)):
            if selected:
                cmd.append(flag)
        return cmd

    def build(self):
        try:
            cmd = self.command()
            self.start(cmd, Path(self.out.get()).absolute())
        except (ValueError, OSError) as exc:
            self.status.set(str(exc))

    def start(self, cmd, destination, *, job=None, play=False):
        folder = setup.bd.external_folder(destination.parent)
        log = folder / ("OMRT-build-" + uuid.uuid4().hex[:12] + ".log")
        self.busy = True
        self.play_after = play
        for action in self.actions:
            action.configure(state="disabled")
        self.status.set("Working locally. First builds can take several minutes.")
        self.bar.start(15)
        self.destination = str(destination)
        self.log = log
        threading.Thread(target=self.worker, args=(cmd, log, job), daemon=True).start()
        self.root.after(200, self.progress)

    def worker(self, cmd, log, job):
        try:
            with log.open("x", encoding="utf-8") as out:
                self.proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                             cwd=log.parent, env=dict(os.environ, PYTHONUTF8="1", TEMP=str(log.parent),
                                                                      TMP=str(log.parent), TMPDIR=str(log.parent)),
                                             stdin=subprocess.PIPE if job else subprocess.DEVNULL,
                                             text=True, encoding="utf-8", errors="replace",
                                             creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
                if job:
                    with self.proc.stdin as stream:
                        stream.write(json.dumps(job) + "\n")
                with self.proc.stdout as lines:
                    for line in lines:
                        out.write(line)
                        out.flush()
                        if line.startswith("OMRT_ERROR "):
                            line = json.loads(line[11:])
                        if line.strip() and not line.startswith(("+ ", "OMRT_RESULT ")):
                            self.pending.put(line.strip()[:140])
                self.pending.put(self.proc.wait())
        except (OSError, ValueError) as exc:
            self.pending.put(str(exc))
            self.pending.put(-1)

    def progress(self):
        while not self.pending.empty():
            item = self.pending.get_nowait()
            if isinstance(item, int):
                self.busy = False
                self.bar.stop()
                for action in self.actions:
                    action.configure(state="normal")
                if item:
                    self.status.set(f"Build stopped. {self.status.get()[:78]}\nDetails in {self.log.name}")
                else:
                    self.out.set(self.destination)
                    self.reload()
                    self.remember()
                    if self.play_after:
                        self.launch()
                return
            self.status.set(item)
        self.root.after(200, self.progress)

    def close(self):
        if self.busy:
            messagebox.showinfo("Setup", "The local build is still running. Close Setup when it finishes.")
        else:
            self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    Launcher(root)
    root.mainloop()
