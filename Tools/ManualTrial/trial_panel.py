"""Shared PWG manual-trial panel. No game input or process control.

The caller supplies configuration and determines the verdict from evidence.
The panel captures observations and an optional operator comment, and requests
a stop. The runner must seal evidence before closing its owned processes.
"""
import datetime
import hashlib
import json
import os
import pathlib
import tkinter as tk
from tkinter import ttk


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def atomic(path, data):
    path = pathlib.Path(path)
    tmp = path.with_name(path.name + ".tmp")
    with tmp.open("w", encoding="utf-8") as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)


def durable_bytes(path, data):
    with pathlib.Path(path).open("xb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    return hashlib.sha256(data).hexdigest()


def split_log(before, after):
    return after[len(before):] if after.startswith(before) else None


class StopMenu:
    def __init__(self, out, run, config):
        self.out = pathlib.Path(out)
        self.run = str(run)
        self.labels = dict(config["labels"])
        self.stages = {k: tuple(v) for k, v in config["stages"].items()}
        if not self.run or any(set(v) - set(self.labels) for v in self.stages.values()):
            raise ValueError("Invalid run or stage configuration")
        if not self.out.is_dir():
            raise ValueError("Runner must allocate a unique existing output directory")
        if any((self.out / name).exists() for name in
               ("operator-observations.json", "operator-stop.json", "before-close.json", "runtime-result.json")):
            raise FileExistsError("Trial already has evidence; use a new directory")
        self.stop = False
        self.request = None
        self.checked = dict.fromkeys(self.labels, False)
        self.events = []
        self.stage = config.get("initial_stage", "STARTUP")
        self.result = None
        self.frozen = None
        self.root = tk.Tk()
        self.root.title(config.get("title", "PWG — próba ręczna"))
        self.root.attributes("-topmost", True)
        self.root.minsize(350, 260)
        self.root.geometry(config.get("geometry", "390x390+8+600"))
        self.root.protocol("WM_DELETE_WINDOW", self.request_stop)
        self.root.bind("<Escape>", lambda event: self.request_stop())
        self.notice = tk.StringVar(value=config.get("initial_message", "Rozruch. Nie steruj postacią."))
        ttk.Label(self.root, textvariable=self.notice, wraplength=355).pack(anchor="w", padx=8, pady=4)
        self.vars, self.buttons = {}, {}
        for key, label in self.labels.items():
            value = tk.BooleanVar(value=False)
            self.vars[key] = value
            button = ttk.Checkbutton(self.root, text=label, variable=value,
                                     command=lambda key=key: self.confirm(key))
            button.pack(anchor="w", padx=8)
            self.buttons[key] = button
            button.state(["disabled"])
        ttk.Label(self.root, text="Komentarz Pawła (opcjonalnie):").pack(anchor="w", padx=8, pady=(8, 2))
        self.comment = tk.Text(self.root, height=3, width=35, wrap="word", undo=True)
        self.comment.pack(fill="both", expand=True, padx=8)
        self.comment.bind("<<Modified>>", self.comment_changed)
        self.finish = ttk.Button(self.root, text="Zakończ próbę i zapisz wynik", command=self.request_stop)
        self.finish.pack(fill="x", padx=8, pady=8)
        self.set_stage(self.stage, self.notice.get())

    def snapshot(self):
        if self.frozen is not None:
            return json.loads(json.dumps(self.frozen, ensure_ascii=False))
        return dict(run=self.run, stage=self.stage, checked=dict(self.checked),
                    comment=self.comment.get("1.0", "end-1c"), events=list(self.events),
                    request=self.request, result=self.result)

    def persist(self):
        atomic(self.out / "operator-observations.json", self.snapshot())

    def comment_changed(self, event=None):
        if self.comment.edit_modified():
            self.comment.edit_modified(False)
            if not self.stop and self.frozen is None:
                self.persist()

    def set_stage(self, stage, message):
        if self.stop or self.frozen is not None:
            return
        self.stage = stage
        self.notice.set(message)
        active = self.stages.get(stage, ())
        for key, button in self.buttons.items():
            button.state(["!disabled"] if key in active else ["disabled"])
        self.persist()
        self.pump()

    def confirm(self, key):
        if self.stop or self.frozen is not None or key not in self.stages.get(self.stage, ()):
            return
        self.checked[key] = bool(self.vars[key].get())
        self.events.append(dict(utc=utc(), stage=self.stage, check=key, observed=self.checked[key]))
        self.persist()

    def _freeze_widgets(self):
        self.finish.state(["disabled"])
        for button in self.buttons.values():
            button.state(["disabled"])
        self.comment.configure(state="disabled")
        self.notice.set("Zapisywanie dowodów i zamykanie sesji.")

    def request_stop(self):
        if self.stop or self.frozen is not None:
            return
        # The durable request itself includes the precise current observations
        # and comment, including text not yet processed by <<Modified>>.
        snapshot = self.snapshot()
        request = dict(utc=utc(), run=self.run, stage=self.stage, reason="human_stop",
                       checked=snapshot["checked"], comment=snapshot["comment"])
        atomic(self.out / "operator-stop.json", request)
        self.request = request
        self.stop = True
        self.persist()
        self._freeze_widgets()

    def seal(self, evidence):
        """Freeze the operator's data with the runner's provisional result.
        Call BEFORE issuing any process/window close. No automatic PASS.
        """
        if self.frozen is not None:
            raise RuntimeError("Evidence already sealed")
        if evidence.get("run") != self.run or not isinstance(evidence.get("status"), str) or not evidence["status"]:
            raise ValueError("Runner must supply matching run and explicit status")
        self.result = evidence["status"]
        snapshot = self.snapshot()
        payload = dict(evidence, operator=snapshot["checked"], comment=snapshot["comment"],
                       operatorObservation=snapshot, request=snapshot["request"])
        atomic(self.out / "before-close.json", payload)
        self.frozen = snapshot
        self.persist()
        self._freeze_widgets()
        return payload

    def finish_result(self, result):
        """Persist the final runner verdict with the exact frozen observation."""
        if self.frozen is None:
            raise RuntimeError("Seal evidence before closing processes")
        if result.get("run") != self.run or not isinstance(result.get("status"), str) or not result["status"]:
            raise ValueError("Mismatched run or missing final status")
        snapshot = dict(self.frozen, result=result["status"])
        payload = dict(result, operator=snapshot["checked"], comment=snapshot["comment"],
                       operatorObservation=snapshot, request=snapshot["request"])
        atomic(self.out / "runtime-result.json", payload)
        atomic(self.out / "operator-observations.json", snapshot)
        return payload

    def pump(self):
        self.root.update_idletasks()
        self.root.update()

    def close(self):
        self.root.destroy()
