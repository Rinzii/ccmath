import hashlib
import json
import os
import platform
import shutil
import subprocess
import zipfile
from pathlib import Path

from kernel_audit import audit


SUITE_TARGETS = {"pow": "ccm_benchmark_pow_study", "standard": "ccm_benchmark_standard"}


def sha256(path):
    with path.open("rb") as stream:
        digest = hashlib.sha256()

        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)

    return digest.hexdigest()


def evidence_hashes(directory):
    return {path.relative_to(directory).as_posix(): sha256(path)
            for path in directory.rglob("*") if path.is_file() and path != directory / "manifest.json"}


def write_json(path, value):
    pending = path.with_suffix(path.suffix + ".tmp")
    pending.write_text(json.dumps(value, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    pending.replace(path)


def output(command):
    completed = subprocess.run(command, capture_output=True, text=True, errors="replace")

    if completed.returncode:
        raise ValueError(f"{command[0]} exited {completed.returncode}: {completed.stderr.strip()}")

    return completed.stdout.strip()


def optional_text(path):
    try:
        return path.read_text(encoding="utf-8").strip()
    except OSError:
        return None


def proc_fields(path):
    lines = (optional_text(path) or "").splitlines()
    fields = {}

    for line in lines:
        if ":" in line:
            name, value = line.split(":", 1)
            fields.setdefault(name.strip(), value.strip())

    return fields


def cgroup_limits(membership, mountinfo):
    groups = {}

    for line in (membership or "").splitlines():
        _, controllers, path = line.split(":", 2)

        for name in controllers.split(","):
            groups[name] = Path(path)

    v1_fields = {"cpu": ("cpu.cfs_quota_us", "cpu.cfs_period_us"), "cpuset": ("cpuset.cpus",),
                 "memory": ("memory.limit_in_bytes",)}
    limits = {}

    for line in (mountinfo or "").splitlines():
        mount, _, filesystem = line.partition(" - ")
        details = filesystem.split()

        if not details or details[0] not in {"cgroup2", "cgroup"}:
            continue

        mount_fields = mount.split()
        subtree, root = (Path(part.replace("\\040", " ")) for part in mount_fields[3:5])

        if details[0] == "cgroup2" and "" in groups:
            locations = [(groups[""], ("cpu.max", "cpuset.cpus.effective", "memory.max"))]
        else:
            locations = [(groups[c], v1_fields[c]) for c in details[-1].split(",") if c in v1_fields and c in groups]

        for group, filenames in locations:
            relative = group.relative_to(subtree) if group.is_relative_to(subtree) else Path(str(group).lstrip("/"))
            current = (root / relative).resolve()

            if not current.is_relative_to(root) or not current.is_dir():
                current = root

            while current.is_relative_to(root):
                limits.setdefault(str(current), {}).update({name: optional_text(current / name) for name in filenames})

                if current == root:
                    break

                current = current.parent

    return {"membership": membership, "visible_ancestors": limits}


def host_info(cpu):
    system = platform.system()
    affinity = sorted(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None

    if cpu is not None and (affinity is None or cpu not in affinity):
        raise ValueError(f"CPU {cpu} is unavailable; allowed CPUs: {affinity}")

    if affinity is not None:
        cpu = affinity[0] if cpu is None else cpu
        os.sched_setaffinity(0, {cpu})

        if os.sched_getaffinity(0) != {cpu}:
            raise ValueError("failed to pin the measurement process")

    info = {"system": system, "kernel": platform.release(), "machine": platform.machine(),
            "logical_cpus": os.cpu_count(), "affinity": affinity, "selected_cpu": cpu,
            "cpu_model": platform.processor() or None, "memory_bytes": None,
            "virtualization": None, "libc": platform.libc_ver(), "frequency_governor": None,
            "smt_siblings": None, "core_reservation": "unverified",
            "load_average_before": os.getloadavg() if hasattr(os, "getloadavg") else None}

    if system == "Linux":
        cpuinfo = proc_fields(Path("/proc/cpuinfo"))
        flags = cpuinfo.get("flags", cpuinfo.get("Features", "")).split()
        arm = " ".join(cpuinfo[k] for k in ("CPU implementer", "CPU architecture", "CPU part", "CPU revision") if k in cpuinfo)
        memory = proc_fields(Path("/proc/meminfo")).get("MemTotal", "").split()
        cpudir = Path(f"/sys/devices/system/cpu/cpu{cpu}")
        info.update(cpu_model=cpuinfo.get("model name", cpuinfo.get("Hardware", arm or info["cpu_model"])),
                    cpu_flags=flags, memory_bytes=int(memory[0]) * 1024 if memory else None,
                    virtualization="guest hypervisor flag" if "hypervisor" in flags else "unverified",
                    frequency_governor=optional_text(cpudir / "cpufreq/scaling_governor"),
                    frequency_range_khz=[optional_text(cpudir / "cpufreq/scaling_min_freq"),
                                         optional_text(cpudir / "cpufreq/scaling_max_freq")],
                    smt_siblings=optional_text(cpudir / "topology/thread_siblings_list"),
                    boost=optional_text(Path("/sys/devices/system/cpu/cpufreq/boost")),
                    intel_no_turbo=optional_text(Path("/sys/devices/system/cpu/intel_pstate/no_turbo")),
                    cgroup=cgroup_limits(optional_text(Path("/proc/self/cgroup")), optional_text(Path("/proc/self/mountinfo"))))

        if Path("/etc/os-release").is_file():
            info["os_version"] = platform.freedesktop_os_release()["PRETTY_NAME"]
    elif system == "Darwin":
        info["cpu_model"] = output(["sysctl", "-n", "machdep.cpu.brand_string"])
        info["memory_bytes"] = int(output(["sysctl", "-n", "hw.memsize"]))
        vm = subprocess.run(["sysctl", "-n", "kern.hv_vmm_present"], capture_output=True, text=True)
        info["virtualization"] = "guest reported by sysctl" if vm.stdout.strip() == "1" else "unverified"
        info["os_version"] = platform.mac_ver()[0]
    elif system == "Windows":
        info["os_version"] = platform.version()
        info["cpu_model"] = output(["powershell", "-NoProfile", "-Command",
                                    "(Get-CimInstance Win32_Processor | Select-Object -First 1).Name"]) or info["cpu_model"]

    return info


def save_command(command, destination):
    with destination.open("w", encoding="utf-8") as stream:
        completed = subprocess.run(command, stdout=stream, stderr=subprocess.PIPE, text=True, errors="replace")

    if completed.returncode:
        raise ValueError(f"{command[0]} failed: {completed.stderr.strip()}")

    return {"command": [str(part) for part in command], "file": destination.name, "sha256": sha256(destination)}


def source_evidence(root, directory):
    relevant = ["CMakeLists.txt", "benchmarks", "cmake", "include", "thirdparty/CMakeLists.txt", ":(exclude)benchmarks/reports"]
    revision = output(["git", "-C", root, "rev-parse", "HEAD"])
    git = ["git", "-C", root]
    patch = save_command([*git, "diff", "--no-ext-diff", "--binary", "--full-index", "--no-renames",
                          "--no-color", "--diff-algorithm=myers", "--unified=3", "HEAD", "--", *relevant],
                         directory / "tracked-changes.patch")
    paths = subprocess.check_output([*git, "ls-files", "--others", "--exclude-standard", "-z", "--", *relevant])
    changes = {}
    archive_path = directory / "untracked-sources.zip"

    with zipfile.ZipFile(archive_path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for raw in paths.split(b"\0"):
            relative = Path(os.fsdecode(raw))
            allowed = relative.suffix in {".cpp", ".hpp", ".h", ".cmake", ".in", ".py", ".json", ".bin"}

            if not raw or not (allowed or relative.name in {"CMakeLists.txt", "requirements.txt", "corpus.zip"}):
                continue

            source = root / relative

            if not source.is_file() or source.is_symlink():
                raise ValueError(f"unexpected source file type: {relative}")

            content = source.read_bytes()
            archive.writestr(relative.as_posix(), content)
            changes[relative.as_posix()] = hashlib.sha256(content).hexdigest()

    return {"git_commit": revision, "tracked_changes": patch, "untracked_sources": changes,
            "source_archive": archive_path.name, "source_archive_sha256": sha256(archive_path)}


def build_evidence(binary, build, directory):
    directory.mkdir()
    cache = {}

    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        key_type, equals, value = line.partition("=")
        key, colon, _ = key_type.partition(":")

        if equals and colon and not key.startswith(("#", "//")):
            cache[key] = value

    if cache.get("CMAKE_BUILD_TYPE") != "Release":
        raise ValueError("configure the native benchmark build with -DCMAKE_BUILD_TYPE=Release")

    if not binary.is_relative_to(build):
        raise ValueError("the benchmark executable must belong to --build-dir")

    commands = build / "compile_commands.json"

    if not commands.is_file():
        raise ValueError("configure with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON to capture compiler flags")

    root = Path(cache["CMAKE_HOME_DIRECTORY"])
    compiler = output([cache["CMAKE_CXX_COMPILER"], "--version"])
    base = Path(cache.get("FETCHCONTENT_BASE_DIR") or build / "_deps")
    dependency_options = {"FETCHCONTENT_BASE_DIR", "FETCHCONTENT_SOURCE_DIR_BENCHMARK"}
    dependencies = {"google_benchmark": Path(cache.get("FETCHCONTENT_SOURCE_DIR_BENCHMARK") or base / "benchmark-src")}
    records = {"compiler": compiler}
    references = build / "benchmarks/kernel-references.json"

    if not references.exists() and binary.stem == SUITE_TARGETS["pow"]:
        references = build / "benchmarks/pow/kernels/kernel-references.json"

    if references.is_file():
        shutil.copyfile(references, directory / references.name)
        records["kernel_references"] = {"file": references.name, "sha256": sha256(directory / references.name)}

        for key, reference in json.loads(references.read_text()).items():
            name = key.lower()
            include_option = f"CCM_BENCH_{key}_INCLUDE"
            source_option = f"FETCHCONTENT_SOURCE_DIR_POW_REFERENCE_{key}"
            dependency_options.update((include_option, source_option))

            if reference["mode"] == "include_override":
                dependencies[name] = Path(cache[include_option])
            elif reference["mode"] != "unavailable":
                source = Path(cache.get(source_option) or base / f"pow_reference_{name}-src")
                dependencies[name] = source / "include"

    records["cmake"] = {key: value for key, value in cache.items() if key in dependency_options
                        or key.startswith(("CCMATH_", "CCM_BENCHMARK_", "CMAKE_CXX_", "CMAKE_EXE_LINKER_FLAGS", "CMAKE_BUILD_TYPE", "CMAKE_GENERATOR"))
                        or (key.startswith("CCM_BENCH_") and not key.endswith("_INCLUDE"))}
    records.update(source_evidence(root, directory))

    records["dependency_revisions"] = {}

    for name, path in dependencies.items():
        repo = subprocess.run(["git", "-C", path, "rev-parse", "--show-toplevel"], capture_output=True, text=True)
        commit = None

        if repo.returncode == 0 and Path(repo.stdout.strip()).resolve() != root.resolve():
            commit = output(["git", "-C", path, "rev-parse", "HEAD"])

        records["dependency_revisions"][name] = {"directory": str(path), "git_commit": commit}

    shutil.copyfile(commands, directory / commands.name)
    records["compile_commands_sha256"] = sha256(directory / commands.name)

    if cache["CMAKE_GENERATOR"] == "Ninja":
        current = output([cache["CMAKE_MAKE_PROGRAM"], "-C", build, "-n", binary.name])

        if "ninja: no work to do." not in current.splitlines():
            raise ValueError(f"rebuild {binary.name} before snapshotting its sources and commands:\n{current}")

        records["build_commands"] = save_command([cache["CMAKE_MAKE_PROGRAM"], "-C", build,
                                                  "-t", "commands", binary.name], directory / "build-commands.txt")
        deps = output([cache["CMAKE_MAKE_PROGRAM"], "-C", build, "-t", "deps"])
        inputs = {(build / line.strip()).resolve() for line in deps.splitlines() if line.startswith("    ")}

        for name, path in dependencies.items():
            prefix = path.resolve()
            header_hashes = {}

            for header in sorted(inputs):
                if header.is_relative_to(prefix) and header.is_file():
                    header_hashes[str(header.relative_to(prefix))] = sha256(header)

            records["dependency_revisions"][name]["observed_file_sha256"] = header_hashes
    else:
        link_files = list(build.rglob(f"{binary.name}.dir/link.txt"))

        if len(link_files) != 1:
            raise ValueError("use a Ninja build to capture the executable's link command")

        shutil.copyfile(link_files[0], directory / "link.txt")
        records["build_commands"] = {"file": "link.txt", "sha256": sha256(directory / "link.txt")}

    records.update(binary_evidence(binary, directory))
    write_json(directory / "build.json", records)

    return compiler.splitlines()[0]


def binary_evidence(binary, directory):
    records = {"binary_sha256": sha256(binary), "binary_bytes": binary.stat().st_size}
    disassembler = shutil.which("llvm-objdump") or shutil.which("objdump")

    if not disassembler:
        raise ValueError("install llvm-objdump or objdump to record the linked kernels")

    records["disassembly"] = save_command([disassembler, "-d", "--demangle", binary], directory / "disassembly.txt")

    if platform.system() == "Windows":
        link_map = directory / "link-map.txt"
        shutil.copyfile(binary.with_suffix(".map"), link_map)
        records["symbols"] = {"file": link_map.name, "sha256": sha256(link_map)}
    else:
        records["symbols"] = save_command([shutil.which("llvm-nm") or "nm", "-C", binary], directory / "symbols.txt")

    if platform.system() == "Darwin":
        records["symbol_stubs"] = save_command(["otool", "-Iv", binary], directory / "indirect-symbols.txt")

    audit_path = directory / "kernel-audit.json"
    write_json(audit_path, audit(directory))
    records["kernel_audit"] = {"file": audit_path.name, "sha256": sha256(audit_path)}
    loader = {"Darwin": ["otool", "-L"], "Windows": [disassembler, "-p"]}.get(platform.system(), ["ldd"])
    records["libraries"] = save_command([*loader, binary], directory / "libraries.txt")
    sections = output([shutil.which("llvm-size") or "size", "--format=sysv", binary])
    records["text_bytes"] = sum(int(line.split()[1]) for line in sections.splitlines()
                                if line.split() and line.split()[0] in {".text", "__text"})

    return records
