# GlassyAss `root-lab/` — Isolated Privileged Experiments

This directory is **strictly isolated** and **excluded from default APK builds**.
It contains standalone pure C23 (`-std=c23`) Linux/Android systems utilities for
rooted/permissive research devices and host validation:

1. **`binder_probe.c`** — Opens `/dev/binder`, queries `BINDER_VERSION`, maps a
   128 KiB binder ring, and dispatches a raw `BC_TRANSACTION`
   `IBinder::PING_TRANSACTION` (`0x5f504e47`) to handle `0` (`ServiceManager`)
   via `BINDER_WRITE_READ`.
2. **`io_uring_cache.c`** — Raw Linux syscall (`__NR_io_uring_setup` /
   `__NR_io_uring_enter`, zero `liburing` dependency) asynchronous icon/scene
   cache reader using `IORING_OP_READ`, with automatic `pread()` fallback when
   seccomp/kernel blocks `io_uring`.
3. **`affinity_governor.c`** — Auto-detects big cores via
   `/sys/devices/system/cpu/cpu*/cpufreq/cpuinfo_max_freq`, pins a PID with
   `sched_setaffinity`, and inspects or tunes `scaling_governor` and
   `/proc/sys/...` sysctl entries (safe `--dry-run` by default).

## Build

```bash
# Host x86_64 C23 build
make -C root-lab

# Android arm64-v8a cross build (example)
make -C root-lab CC=aarch64-linux-gnu-gcc CFLAGS="-std=c23 -O2 -Wall -Wextra -Werror --sysroot=..."
```

## Usage Examples

```bash
./root-lab/binder_probe [/dev/binder]
./root-lab/io_uring_cache <file1> [file2 ...]
./root-lab/affinity_governor --dry-run --governor performance --sysctl vm/swappiness=10
```
