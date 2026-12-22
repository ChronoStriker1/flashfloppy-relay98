# Building and testing

Everything runs in a Docker container with fixed versions, so nothing else has
to be installed. The commands were used on Linux with an x86-64 processor.

```sh
git clone https://github.com/ChronoStriker1/flashfloppy-relay98.git
cd flashfloppy-relay98
docker build -t flashfloppy-relay98 tools/docker
```

Clone the whole history, without `--depth`. The tools take the source of the
official 3.42 and of the tag `r98-1` from it.

`tools/docker/run.sh <command>` runs a command in the container, in the top
folder of the project and as your own user.

## Reproduce the release

```sh
tools/docker/run.sh tools/rebuild.sh
```

This builds the tag `r98-1` from scratch and compares the result with the files
in `release/r98-1`. **The tagged source rebuilds to exactly the files that were
installed**, byte for byte:

| File | SHA-256 |
|---|---|
| `flashfloppy-r98-1.upd` | `b2ead4c22ebedf8f43434d5c19fb5d67b569950fe2582472681cc56c8ffe6c52` |
| `FF_Gotek-r98-1.upd` | `b6f0511bfed55c48ba985c8eb4825557336d29ed395c0af5600f7d68f1d8fb4c` |

The firmware contains the time of its build. The script sets
`SOURCE_DATE_EPOCH=1797953226`, 22 December 2026 15:27:06 UTC, which is when the
installed file was built. Without that, 7 bytes of `FF_Gotek-r98-1.upd` differ:
the time and the checksum at the end. Another compiler version changes much more.

A build needs the network once, for a file of the HxC project that upstream's
Makefile downloads.

## Build your own version

```sh
tools/docker/run.sh make dist VER=r98-test
```

The result is in `out/flashfloppy-r98-test`:

| File | For |
|---|---|
| `flashfloppy-r98-test.upd` | All chips. For drives whose updater looks for this name, such as that of the Cu10 |
| `FF_Gotek-r98-test.upd` | STM32F105 and AT32F415. For any updater |

`python3 tools/bootcheck.py <file>.upd` applies the updater's own rules to a
file and shows how much flash is left. Install it as in [INSTALL.md](INSTALL.md).

## Tests

```sh
tools/docker/run.sh make tests VER=r98-test
```

This is upstream's suite with the additions of this build: 83 unit tests, which
run the firmware's code on the PC, and 82 integration tests, which run the whole
drive in the emulator `ffemu`.

Extra options of the unit test program
`out/tests/unit/shugart/fftest-shugart`, given as environment variables:

| Variable | Effect |
|---|---|
| `D88_DIR=<folder>` | Reads and writes every D88 file in the folder, in memory only |
| `RATE_DIR=<folder>` | Checks what `scripts/rate_disk.py` made there |

## Check a release without the hardware

```sh
tools/docker/run.sh tools/check.sh
```

| Part | What it does |
|---|---|
| Checksums | Release files, and the startup disks made again by the script |
| `tools/bootcheck.py` | Size, signature and checksum rules of the updater |
| `tools/updater` | Runs v3.42's own update code on a stick image: install, go back, and what happens with extra files on the stick |
| `tools/img342` | Mounts the safe disk with v3.42's own image code |
| `tools/pc98sim` | Runs r98-1 in the emulator behind a model of the PC-98 floppy BIOS: data rates, status, list, select, eject, insert, upload. Then again with a BIOS error on each way in and out |
| `tools/check_docs.py` | Links between the documents |

`tools/docker/run.sh tools/size/run.sh` shows the size of each source file and
the worst case of the main stack.

The BIOS model is based on what the Cu10 was seen to do. It is not a copy of the
real BIOS, so a pass here does not replace a test on the machine.

## Versions

| | |
|---|---|
| Base image | `ubuntu:26.04@sha256:d66b366dac61b575bee2aef07e9c26e8070096fbe84a3d4d3eb0da069b5d76db` |
| Package archive | Ubuntu snapshot `20261222T140000Z` |
| gcc-arm-none-eabi | 15:14.2.rel1-1, which is GCC 14.2.1 |
| binutils-arm-none-eabi | 2.45.50.20251209-1ubuntu1+23build1 |
| libnewlib-arm-none-eabi | 4.6.0.20260123-1 |
| gcc, g++ | 4:15.2.0-5ubuntu1 |
| make | 4.4.1-3 |
| python3 | 3.14.3-0ubuntu2 |
| crcmod, intelhex | 1.7, 2.3.0 |
| srecord | 1.64-4.1build2 |
| zip | 3.0-15ubuntu3.1 |
| dosfstools, mtools | 4.2-1.2build1, 4.0.49-1 |
| libncurses-dev | 6.6+20251231-1 |
| git | 1:2.53.0-1ubuntu1.2 |

[`tools/docker/Dockerfile`](../tools/docker/Dockerfile) fixes all of these.

## Make a release

1. Read the rules in [ROADMAP.md](ROADMAP.md).
2. Run the tests. Commit. Build with a new version name.
3. Put the `.upd` files in a new folder under `release`, with `SHA256SUMS`, the
   official file for going back, and the settings for the stick.
4. Set the version, the time of the build and the tag in `tools/rebuild.sh`, and
   the folder in the other scripts.
5. Tag the commit that the files were built from.
6. Install it as in [INSTALL.md](INSTALL.md) and repeat the tests in
   [TESTING.md](TESTING.md).
