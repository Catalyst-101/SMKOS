# Building and Running

## Prerequisites

The nix shell provides everything: RISC-V binutils and gcc, QEMU, rustup,
bindgen, minicom, dtc and ccls. Run `nix-shell` (or `direnv allow`) in the
repository root - it covers `apps/` too. The nixpkgs revision is pinned in
`nixpkgs.nix`; GDB is included on Linux.

Without nix: install RISC-V binutils/gcc and qemu-system-riscv32 manually,
plus rustup for the Rust programs (the toolchain is pinned in
`apps/rust-toolchain.toml` and installed by rustup automatically).

## Building

The default profile is `rv32ima` on `virt` with ABI `ilp32`. The upstream
RV32E/`ilp32e` configuration remains available with `PROFILE=legacy`. Builds
are separated under `build/<profile>/`. On Ubuntu WSL with the
`riscv64-unknown-elf` toolchain, add
`TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc` to each `make` command.

```bash
make                    # OS binary for the default machine (virt)
cd apps && make disc    # applications disc image (apps/disc.tar)
cd ..
make PROFILE=legacy     # RV32E compatibility build
```

## Running

```bash
make run                            # just the OS
make run DRIVE=apps/disc.tar        # with the applications disc
make run MACHINE=sifive_u DRIVE=apps/disc.tar
```

Machines: `virt` (default), `sifive_u`, `sifive_e` (no disc support).
Inside QEMU press `Ctrl-Q C` for the QEMU console; `quit` exits.

The `OUTPUT_DEV` option selects the output device(s) - see the
[README](../README.md#output-options). The default is `5` (screen rendered on
the terminal); tests use `3` (plain text on the serial console).

Build artifacts land in `build/`, with object files separated per machine and
output device, so switching `MACHINE` or `OUTPUT_DEV` needs no `make clean`.

## Tests

```bash
make test                           # all self-terminating tests
make test PROFILE=legacy            # original RV32E compatibility suites
make test TESTS="math64 string"     # a subset
make run TEST_NAME=math64           # a single test, output on the console
```

The remaining tests (`uart`, `terminal`, `shell`, `stack`) are interactive -
run them with `make run TEST_NAME=...`.

The `rv32ima` profile adds `context`, which checks x16–x31 and the interrupted
stack pointer after an ECALL. `make run TEST_NAME=fault` deliberately executes
an illegal instruction: the expected result is one UART panic line containing
`mcause=0x2`, `mepc`, and `mtval=0xffffffff`. Stop that QEMU session manually.

The `rv32ima` application disc currently includes the seven Assembly/C apps.
The Rust apps remain on the legacy target until an RV32IMA Rust target and
runtime are validated; `make build-rust` in `apps/` reports this limitation.

## Debugging

```bash
make debug TEST_NAME=math64         # terminal 1: QEMU waits for GDB
make gdb TEST_NAME=math64           # terminal 2: connect GDB
```

The same works for the whole system: `make debug` and `make gdb`.

## Release build

```bash
make release                        # optimized, stripped build/virt.bin
```
