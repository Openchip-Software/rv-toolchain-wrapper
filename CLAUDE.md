# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

A thin Python 3 wrapper that makes RISC-V cross-compilation toolchain binaries (and QEMU) packaged inside a container appear as native host commands. There are **no build, test, or lint scripts** in this repository.

## Architecture

The entire runtime logic lives in `bin/rv-wrapper.py`. Every tool entry in `bin/` is a **symlink** to that script. At invocation, the script reads `os.path.basename(sys.argv[0])` to determine which binary to run inside the container, then calls `os.execvp` (not `subprocess`) to replace the Python process with the container process — no residual overhead.

Two cross-compilation prefixes are exposed as symlinks:

- `riscv64-openchip-elf-*` — bare-metal / freestanding
- `riscv64-openchip-linux-gnu-*` — Linux userspace (glibc)

Each `riscv64-openchip-linux-gnu-*` symlink has a `riscv64-linux-gnu-*` alias; the script rewrites the prefix because the container only has the openchip names. Add both symlinks for new tools.

`bash`, `qemu-riscv64` and `sail_riscv_sim` are also symlinks; `bash` opens an interactive shell inside the container.

`bin/sail-riscv64` is the one exception: a POSIX shell script (not a symlink) that runs `bin/sail_riscv_sim` with the IME extensions enabled (temporary `--config-override` JSON in `$PWD`, `--enable-experimental-extensions`), sets VLEN from `--vlen`, and turns Sail's `SUCCESS`/`FAILURE: <code>` output into the exit status. `share/sail/` holds the bare-metal runtime (`crt0.S`, `htif.c`, `link.ld`) that programs must be linked with to run in Sail; see README.md.

## Backend Selection

**Image resolution** (first match wins):
1. `$RV_CONTAINER_IMAGE` env var (supports `os.path.expandvars`)
2. `container_image` key under `[global]` in `~/.rv-wrapper.ini`
3. `$TOPDIR/lib/sdk.sif` (Apptainer fallback)
4. `$TOPDIR/lib/sdk.docker` (plain-text file with Docker/Podman image name)

`$TOPDIR` is `os.path.abspath(os.path.dirname(__file__) + '/..')`.

**Runtime selection**: if the resolved image ends with `.sif` → `singularity exec`; otherwise → Docker/Podman (`$RV_CONTAINER_RUNTIME` env var, or auto-detected with `docker` tried first).

**User mapping**: Docker uses `-u uid:gid`; rootless Podman uses `--userns=keep-id`. `$PWD` is always bind-mounted at the same path inside the container (`-v $PWD:$PWD -w $PWD`). Containers run with `--rm`.

## Adding a New Tool

```sh
ln -s rv-wrapper.py bin/<tool-name>
```

For tools needing extra mounts, env vars, or a different `PATH` inside the container, copy `rv-wrapper.py` under the new name and extend the `argv` list before `os.execvp`. The commented `APPTAINERENV_PATH` block in the script shows the per-command PATH override pattern for Apptainer.
