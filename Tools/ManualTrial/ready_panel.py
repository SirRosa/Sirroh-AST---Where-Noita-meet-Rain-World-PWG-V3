"""Optional explicit operator readiness gate for the existing manual panel."""
import time
from tkinter import ttk
from trial_panel import StopMenu, atomic, utc


class ReadyStopMenu(StopMenu):
    def __init__(self, out, run, config):
        self.ready_stage = config.get("ready_stage", "AWAIT_READY")
        self.ready_request = None
        self.ready_monotonic = None
        self.ready_button = None
        super().__init__(out, run, config)
        self.ready_button = ttk.Button(self.root, text="Gotowy", command=self.request_ready)
        self.ready_button.pack(fill="x", padx=8, pady=(8, 0), before=self.finish)
        self._refresh_ready()

    def snapshot(self):
        s = super().snapshot()
        if self.frozen is None:
            s["ready"] = self.ready_request
        return s

    def _refresh_ready(self):
        if self.ready_button is not None:
            active = self.stage == self.ready_stage and not self.stop and self.frozen is None and self.ready_request is None
            self.ready_button.state(["!disabled"] if active else ["disabled"])

    def set_stage(self, stage, message):
        super().set_stage(stage, message)
        self._refresh_ready()

    def request_ready(self):
        if self.stage != self.ready_stage or self.stop or self.frozen is not None or self.ready_request is not None:
            return
        started = time.monotonic()
        request = dict(run=self.run, stage=self.stage, utc=utc(), reason="human_ready")
        atomic(self.out / "operator-ready.json", request)
        self.ready_request = request
        self.ready_monotonic = started
        self.persist()
        self._refresh_ready()

    def _freeze_widgets(self):
        super()._freeze_widgets()
        self._refresh_ready()

    def capture_deadline(self, seconds):
        if self.ready_monotonic is None:
            return None
        return self.ready_monotonic + seconds
