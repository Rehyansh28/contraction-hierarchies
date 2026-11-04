"""machine_specs.py - saves the machine and build info for the benchmark results
usage: python3 python/machine_specs.py --build-dir build-release --out results/benchmarks/machine_specs.txt
"""

import argparse
import ctypes
import datetime
import os
import platform
import subprocess
import sys
from pathlib import Path


def run_sysctl(name):
    """macOS only: value of a sysctl key, or None."""
    try:
        result = subprocess.run(["sysctl", "-n", name], capture_output=True, text=True, timeout=5, check=True)
        return result.stdout.strip() or None
    except (OSError, subprocess.SubprocessError):
        return None


def windows_cpu_name():
    try:
        import winreg  # windows only
        key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DESCRIPTION\System\CentralProcessor\0")
        value, _ = winreg.QueryValueEx(key, "ProcessorNameString")
        return str(value).strip()
    except (ImportError, OSError):
        return None


def windows_ram_bytes():
    class MemoryStatusEx(ctypes.Structure):
        _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong),
                    ("ullTotalPhys", ctypes.c_ulonglong), ("ullAvailPhys", ctypes.c_ulonglong),
                    ("ullTotalPageFile", ctypes.c_ulonglong), ("ullAvailPageFile", ctypes.c_ulonglong),
                    ("ullTotalVirtual", ctypes.c_ulonglong), ("ullAvailVirtual", ctypes.c_ulonglong),
                    ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]
    try:
        status = MemoryStatusEx()
        status.dwLength = ctypes.sizeof(MemoryStatusEx)
        if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
            return int(status.ullTotalPhys)
    except (AttributeError, OSError):
        pass
    return None


def linux_field(path, prefix):
    try:
        for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith(prefix):
                return line.split(":", 1)[1].strip()
    except OSError:
        pass
    return None


def cpu_line():
    system = platform.system()
    name = None
    physical = None
    if system == "Darwin":
        name = run_sysctl("machdep.cpu.brand_string")
        physical = run_sysctl("hw.physicalcpu")
    elif system == "Windows":
        name = windows_cpu_name()
    elif system == "Linux":
        name = linux_field("/proc/cpuinfo", "model name")
    name = name or platform.processor() or "unknown"
    cores = f"{physical} physical cores" if physical else f"{os.cpu_count()} logical CPUs"
    return f"CPU: {name} ({cores}; benchmark is single-threaded)"


def ram_line():
    system = platform.system()
    total = None
    if system == "Darwin":
        value = run_sysctl("hw.memsize")
        total = int(value) if value and value.isdigit() else None
    elif system == "Windows":
        total = windows_ram_bytes()
    elif system == "Linux":
        value = linux_field("/proc/meminfo", "MemTotal")  # e.g. "16314108 kB"
        if value and value.split()[0].isdigit():
            total = int(value.split()[0]) * 1024
    return f"RAM: {total // 1073741824} GB" if total else "RAM: unknown"


def os_line():
    system = platform.system()
    if system == "Darwin":
        return f"OS: macOS {platform.mac_ver()[0]}, {platform.machine()}"
    if system == "Windows":
        return f"OS: Windows {platform.release()} (version {platform.version()}), {platform.machine()}"
    return f"OS: {platform.platform()}"


def build_lines(build_dir):
    flags_path = Path(build_dir) / "build_flags.txt"
    if not flags_path.exists():
        return ["Compiler: unknown", f"Build: unknown ({flags_path} not found; run CMake to configure that folder)"]
    values = {}
    for line in flags_path.read_text(encoding="utf-8").splitlines():
        if "=" in line:
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    compiler = values.get("compiler", "unknown")
    build = (f"Build: generator {values.get('generator', '?')}; Release flags: {values.get('release_flags', '?')}; "
             f"base flags: {values.get('base_flags', '') or '(none)'}; warnings: {values.get('warning_flags', '?')}; "
             f"C++{values.get('cxx_standard', '?')} (from {flags_path.as_posix()})")
    return [f"Compiler: {compiler}", build]


def main():
    parser = argparse.ArgumentParser(description="Write machine and build information for benchmark results.")
    parser.add_argument("--build-dir", default="build-release", help="CMake build folder used for the benchmark")
    parser.add_argument("--out", default="results/benchmarks/machine_specs.txt")
    parser.add_argument("--commands", default="", help="optional: the benchmark command(s) that were run")
    args = parser.parse_args()

    collected = datetime.datetime.now().astimezone().strftime("%Y-%m-%d %H:%M %Z")
    lines = [f"# Machine and build used for the benchmark results in this folder (collected {collected})",
             cpu_line(), ram_line(), os_line()]
    lines += build_lines(args.build_dir)
    if args.commands:
        lines.append(f"Commands: {args.commands}")

    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    print(f"Wrote {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())