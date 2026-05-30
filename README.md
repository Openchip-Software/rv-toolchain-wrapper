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

## Adding a new tool

Create a symlink in `bin/` named exactly as the binary inside the container:

```sh
ln -s rv-wrapper.py bin/<tool-name>
```

If the tool needs extra container options (additional mounts, env vars, a
different PATH inside the container), copy `bin/rv-wrapper.py` under a new
name and adjust the `argv` list before `os.execvp`.