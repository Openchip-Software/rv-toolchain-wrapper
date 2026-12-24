#! /usr/bin/python3

import os
import shutil
import sys

command = os.path.basename(sys.argv[0])

# The classic distro names (riscv64-linux-gnu-gcc, ...) are aliases: the
# container only provides the tools under the openchip prefix.
CLASSIC_PREFIX = 'riscv64-linux-gnu-'
OPENCHIP_PREFIX = 'riscv64-openchip-linux-gnu-'
if command.startswith(CLASSIC_PREFIX):
    command = OPENCHIP_PREFIX + command[len(CLASSIC_PREFIX):]

container_image = os.getenv('RV_CONTAINER_IMAGE')

if container_image is None:
    print("ERROR: No RV_CONTAINER_IMAGE set. Point it to a docker image or a .sif file then retry.")
    sys.exit(1)

container_image = os.path.expandvars(container_image)

if container_image.endswith('.sif'):
    # Apptainer / Singularity backend
    #
    # Uncomment to override PATH inside the container, e.g. to expose QEMU:
    # if command == 'qemu-riscv64':
    #     os.environ["APPTAINERENV_PATH"] = "/opt/openchip/qemu/bin:/opt/openchip/toolchain/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
    # else:
    #     os.environ["APPTAINERENV_PATH"] = "/opt/openchip/toolchain/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"

    argv = ['singularity', 'exec', container_image, command] + sys.argv[1:]
    os.execvp('singularity', argv)

else:
    # Docker / Podman backend
    #
    # Runtime selection:
    # 1. RV_CONTAINER_RUNTIME environment variable ("docker" or "podman")
    # 2. Auto-detection: first of "docker", "podman" found in PATH

    runtime = os.getenv('RV_CONTAINER_RUNTIME')
    if runtime is None:
        for candidate in ('docker', 'podman'):
            if shutil.which(candidate):
                runtime = candidate
                break

    if runtime is None:
        print("{}: no container runtime found"
              " (set RV_CONTAINER_RUNTIME or install docker/podman)".format(
                  os.path.basename(__file__)))
        sys.exit(1)

    cwd = os.getcwd()
    uid = os.getuid()
    gid = os.getgid()

    # User mapping: Docker needs an explicit uid:gid; rootless Podman uses keep-id.
    if runtime == 'podman':
        user_args = ['--userns=keep-id']
    else:
        user_args = ['-u', '{}:{}'.format(uid, gid)]

    container_path = ('/opt/openchip/toolchain/bin'
                      ':/opt/openchip/qemu/bin'
                      ':/opt/openchip/sail/bin'
                      ':/usr/local/sbin:/usr/local/bin'
                      ':/usr/sbin:/usr/bin:/sbin:/bin')

    argv = ([runtime, 'run', '--rm',
             '-v', '{}:{}'.format(cwd, cwd),
             '-w', cwd,
             '-e', 'PATH={}'.format(container_path)]
            + user_args
            + [container_image, command]
            + sys.argv[1:])
    os.execvp(runtime, argv)
