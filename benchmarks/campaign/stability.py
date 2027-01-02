from collections import deque
import os
from pathlib import Path
import platform
import statistics
import subprocess

import psutil

from environment import host_info, optional_text


def sibling_mask(cpu):
    topology = Path(f"/sys/devices/system/cpu/cpu{cpu}/topology/thread_siblings")
    mask = optional_text(topology)

    return int(mask.replace(",", ""), 16) if mask else 1 << cpu


def quiet_cpu(windows, masks):
    means = [statistics.fmean(load) for load in zip(*windows, strict=True)]

    if not masks:
        return None, statistics.fmean(means)

    def score(cpu):
        siblings = [pct for i, pct in enumerate(means) if masks[cpu] & (1 << i)]

        return max(siblings), means[cpu], -cpu

    cpu = min(masks, key=score)

    return cpu, score(cpu)[0]


def settle(cpu):
    process = psutil.Process()
    allowed = process.cpu_affinity() if hasattr(process, "cpu_affinity") else []

    if cpu is not None and cpu not in allowed:
        raise ValueError(f"CPU {cpu} is not available on this runner")

    masks = {i: sibling_mask(i) for i in ([cpu] if cpu is not None else allowed)}
    windows = deque(maxlen=3 if masks else 10)
    interval = 0.5

    for attempt in range(1, int(120 / interval) + 1):
        windows.append(psutil.cpu_percent(interval=interval, percpu=True))

        if len(windows) == windows.maxlen:
            cpu, busy = quiet_cpu(windows, masks)

            if busy <= 5:
                break

    if cpu is not None:
        process.cpu_affinity([cpu])

        if process.cpu_affinity() != [cpu]:
            raise ValueError("CPU affinity did not take effect")

    settings = {"before_percent": busy, "quiet": busy <= 5, "wait_seconds": attempt * interval, "allowed": allowed,
                "sibling_mask": masks.get(cpu), "cpu": cpu}

    if platform.system() == "Windows":
        settings["power_scheme"] = subprocess.check_output(["powercfg", "/getactivescheme"], text=True, errors="replace").strip()
    else:
        settings["nice"] = process.nice()

    return settings


def worker_options():
    if os.name == "nt":
        return {"creationflags": subprocess.ABOVE_NORMAL_PRIORITY_CLASS}

    return {}


def stable_host(cpu):
    controls = settle(cpu)
    host = host_info(controls["cpu"] if hasattr(os, "sched_getaffinity") else None)
    host.update(stability=controls, selected_cpu=controls["cpu"], affinity=controls["allowed"] or None)

    return host
