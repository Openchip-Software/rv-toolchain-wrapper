# RISC-V Toolchain Wrapper

A thin Python3 wrapper that makes RISC-V cross-compilation toolchain binaries
and QEMU — packaged inside a container — appear as native host commands.

Supports both **Apptainer/Singularity** (`.sif` images) and **Docker/Podman**
from a single `bin/` directory and a single wrapper script (`bin/rv-wrapper.py`).
The backend is selected automatically based on the container image value.

---

## Setup

```sh
export PATH=/path/to/apptainer-toolchain-wrapper/bin:$PATH
```

---

## Container image configuration

Set `RV_CONTAINER_IMAGE` to either a `.sif` file path (Apptainer) or a Docker/
Podman image name.  The wrapper picks the backend automatically:

- **value ends with `.sif`** → `singularity exec`
- **anything else** → `docker run` / `podman run`

The wrapper searches for the image in this order (first found wins):

1. **`RV_CONTAINER_IMAGE` environment variable**

   ```sh
   # Apptainer
   export RV_CONTAINER_IMAGE=/opt/sdk/sdk.sif

   # Docker / Podman
   export RV_CONTAINER_IMAGE=ghcr.io/example/openchip-sdk:latest
   ```

2. **Per-user configuration file** `~/.rv-wrapper.ini`

   ```ini
   [global]
   container_image = /opt/sdk/sdk.sif
   ```

3. **`lib/sdk.sif`** in the repository root (Apptainer fallback)

4. **`lib/sdk.docker`** in the repository root — a plain-text file with the
   image name (Docker/Podman fallback)

---

## Docker / Podman runtime selection

The wrapper auto-detects the available runtime (`docker` tried first, then
`podman`).  Override with:

```sh
export RV_CONTAINER_RUNTIME=podman   # or: docker
```

User-mapping is adapted automatically:
- **Docker**: `-u uid:gid`
- **Podman** (rootless): `--userns=keep-id`

The current working directory is bind-mounted into the container at the same
path (`-v $PWD:$PWD -w $PWD`), so relative paths in build systems work without
extra configuration.  For paths outside `$PWD` (e.g. a sysroot), extend the
`argv` list in `bin/rv-wrapper.py` with additional `-v` flags before the
`os.execvp` call.

---

## Classic `riscv64-linux-gnu-*` names

Every `riscv64-openchip-linux-gnu-*` tool is also available under the usual
distro prefix, so builds using `CROSS_COMPILE=riscv64-linux-gnu-` work
unchanged. The wrapper translates the prefix; the same container binary runs.

- `bin/` must come before `/usr/bin` in `PATH`, otherwise an installed distro
  cross compiler is used instead.
- `gcc -dumpmachine` still reports `riscv64-openchip-linux-gnu`, and the
  sysroot is the one in the container, not `/usr/riscv64-linux-gnu`.

---

## Adding a new tool

Create a symlink in `bin/` named exactly as the binary inside the container:

```sh
ln -s rv-wrapper.py bin/<tool-name>
```

For a `riscv64-openchip-linux-gnu-*` tool, add the `riscv64-linux-gnu-*`
symlink as well.

If the tool needs extra container options (additional mounts, env vars, a
different PATH inside the container), copy `bin/rv-wrapper.py` under a new
name and adjust the `argv` list before `os.execvp`.

---

## Sail model

The IME SDK Apptainer image also contains the Sail RISC-V model
(`/opt/openchip/sail/bin/sail_riscv_sim`). Two entries in `bin/` use it:

- `sail_riscv_sim`: a symlink to `rv-wrapper.py`, like the other tools.
- `sail-riscv64`: a shell script that runs `sail_riscv_sim` with the IME
  extensions enabled:

  ```sh
  sail-riscv64 [--vlen N] [sail_riscv_sim options...] prog.elf
  ```

  `--vlen N` sets VLEN (a power of two, 128..65536; default 256). The
  script enables Zvvmm, Zvvmtls and Zvvmttls through a configuration
  override and passes `--enable-experimental-extensions`, without which
  Sail does not accept the lambda field of `vtype`. Other options, such
  as `--trace-instr`, go to `sail_riscv_sim`. The exit status is the
  program's exit code, as with `qemu-riscv64` (Sail itself only reports
  it in its output). The configuration override is a temporary file in
  the current directory, so that the container can see it.

### Building programs for Sail

Sail simulates a bare-metal machine, not a Linux process: a Linux ELF
fails to load with `Cannot load segment ... does not lie within any
defined memory region`. `share/sail/` holds a small runtime for
bare-metal programs:

- `crt0.S`: start-up code in M-mode (enables FP and vector state, sets
  up the stack, clears `.bss`, calls `main`, reports traps);
- `htif.c`: console output and `exit` through HTIF, a small `printf`
  (`%d %i %u %x %X %c %s %p`, flags `-` and `0`, width, `l`/`ll`/`z`),
  `puts`, `putchar`, `memset`, `memcpy`;
- `link.ld`: places the program at 0x80000000, the Sail RAM base.

With Docker/Podman only the current directory is mounted, so copy
`share/sail/` into the project and build from the project root:

```sh
cp -r /path/to/rv-toolchain-wrapper/share/sail .
riscv64-openchip-linux-gnu-gcc -march=rv64gcv_zvmma_zbb -O2 \
  -mcmodel=medany -ffreestanding -fno-builtin-printf \
  -nostdlib -nostartfiles -static -T sail/link.ld \
  -Wl,--no-warn-rwx-segments \
  -o prog.sail.elf sail/crt0.S sail/htif.c prog.c -lgcc
sail-riscv64 --vlen 512 prog.sail.elf
```

For C++ sources, compile with `g++` and add `-fno-exceptions
-fno-asynchronous-unwind-tables`; write `-x c sail/htif.c -x none` so
that `htif.c` is compiled as C. A trap prints `mcause`, `mepc` and
`mtval` and exits with status 3.

Sail is stricter than QEMU and much slower. For example, `vsetvli x0,
x0, ...` (which keeps `vl`) with a new SEW/LMUL ratio is reserved; QEMU
accepts it, but Sail sets `vtype.vill`. Use `vsetvli rd, x0, ...` with
`rd != x0` to set `vl` to VLMAX instead.

For Docker/Podman images the wrapper puts `/opt/openchip/sail/bin` in the
container `PATH`; the image must contain Sail.
