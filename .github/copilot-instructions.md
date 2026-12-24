# Copilot Instructions

## Project Overview

A thin Python3 wrapper that makes RISC-V cross-compilation toolchain binaries (and QEMU) inside a container appear as native host commands. A single `bin/` directory and a single script (`bin/rv-wrapper.py`) support both Apptainer/Singularity and Docker/Podman — the backend is selected at runtime based on the image value.

There are no build, test, or lint scripts in this repository.

## Architecture

- `bin/rv-wrapper.py` is the single wrapper script for all toolchain tools.
- Every entry in `bin/` is a **symlink** to `rv-wrapper.py` (including `qemu-riscv64`, `sail_riscv_sim` and `bash`), except `bin/sail-riscv64`: a shell script that runs `sail_riscv_sim` with the IME extensions enabled. `share/sail/` holds the bare-metal runtime for programs run in Sail.
- At runtime the script reads `os.path.basename(sys.argv[0])` to determine which command to invoke inside the container.
- **Backend detection**: if the resolved image path ends with `.sif` → `singularity exec`; otherwise → `docker`/`podman run`.
- `os.execvp` is used (not `subprocess`) so the container process replaces the Python process with no residual overhead.
- Docker/Podman containers are always run with `--rm` (ephemeral).

## Toolchain Variants

Two cross-compilation prefixes are exposed:

- `riscv64-openchip-elf-*` — bare-metal / freestanding (no OS)
- `riscv64-openchip-linux-gnu-*` — Linux userspace (glibc)

Both sets are symlinks to `rv-wrapper.py`; the full binary name is passed verbatim as the command inside the container.

Each `riscv64-openchip-linux-gnu-*` symlink has a `riscv64-linux-gnu-*` alias. For these the script rewrites the prefix, because the container only has the openchip names. Add both symlinks for new tools.

## Image Resolution Order

1. `$RV_CONTAINER_IMAGE` environment variable (supports shell variable expansion via `os.path.expandvars`)
2. `container_image` key under `[global]` in `~/.rv-wrapper.ini`
3. `$TOPDIR/lib/sdk.sif` (if file exists → Apptainer)
4. `$TOPDIR/lib/sdk.docker` (if file exists → read image name → Docker/Podman)

`$TOPDIR` is resolved as `os.path.abspath(os.path.dirname(__file__) + '/..')` — i.e., one level above `bin/`.

## Docker / Podman Details

- Runtime: `RV_CONTAINER_RUNTIME` env var, or auto-detected (`docker` tried first, then `podman`)
- Docker: `-u uid:gid` for user mapping
- Podman (rootless): `--userns=keep-id`
- `$PWD` is bind-mounted into the container at the same path (`-v $PWD:$PWD -w $PWD`)
- For paths outside `$PWD` (e.g. a sysroot), extend the `argv` list in `rv-wrapper.py` with additional `-v` flags before the `os.execvp` call.

## Adding a New Tool

Create a symlink in `bin/` named exactly as the binary inside the container:

```sh
ln -s rv-wrapper.py bin/<tool-name>
```

For tools needing extra container options (additional mounts, env vars, a different PATH inside the container), copy `bin/rv-wrapper.py` under a new name and extend the `argv` list before `os.execvp`.

## Key Conventions

- Config file uses INI format with a `[global]` section at `~/.rv-wrapper.ini`.
- `qemu-riscv64` and `bash` are symlinks like every other tool — no standalone copies. The `bash` symlink opens an interactive shell inside the container.
- The commented `APPTAINERENV_PATH` block in `rv-wrapper.py` shows how to override the container's `PATH` per-command (e.g. to expose QEMU at a non-standard path inside the image).
