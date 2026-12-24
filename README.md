# riscv-os

For the CS-339 presentation, run `make run-demo` in Ubuntu. This target
builds the applications and starts a scrolling serial console. Follow the
[demo guide](docs/CS339_DEMO.md) for the ordered commands and expected results.

## SMKOS quick start in Ubuntu or WSL

From the repository root, run the following commands.

~~~sh
make
make -C apps disc TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc
make run-cli DRIVE=apps/disc.tar
~~~

Use `shutdown` to return to Ubuntu. Start the desktop with
`make run-gui`. This builds and attaches the application archive automatically.
See the [desktop guide](docs/DESKTOP_GUIDE.md) for controls and screenshots.
Both primary launchers create a dedicated
1 MiB `smkos.img` if missing. The image survives `make clean`. To select a
different image add `BLOCK_IMAGE=my-disk.img`. An empty `BLOCK_IMAGE=`
disables it. The application archive is read-only.

Inside SMKOS run `disk`. **Only on a new blank disk**, type `format yes`
once. Formatting erases that filesystem. On later boots just use the files.

~~~text
mkdir documents
cd documents
write note Hello from SMKOS
cat note
ls
cd /
~~~

Use `make test-shell` for disposable UART and persistence tests,
`make test-terminal-apps` for screen editing and game exits, and
`make test-all` for the full regression suite. See the
[command reference](docs/CLI_COMMAND_REFERENCE.md),
[repair report](docs/CLI_REPAIR_REPORT.md) and
[test results](docs/CLI_TEST_RESULTS.md).


SMKOS is a small native 32-bit RISC-V operating system based on the upstream
RISCV-OS. Its kernel retains the upstream Assembly and now includes a
freestanding C boot check. Applications can be written in Assembly, C, and
(in the legacy profile) Rust.

The default profile runs on QEMU
[virt](https://www.qemu.org/docs/master/system/riscv/virt.html). The legacy
profile also supports the [SiFive](https://www.qemu.org/docs/master/system/riscv/sifive_u.html)
machines. The main `virt` profile uses 64 MiB of RAM and one active hart;
the legacy `virt` profile uses 4 MiB.
The default `virt` build uses RV32IMA with Zicsr and Zifencei, ABI `ilp32`.
`PROFILE=legacy` retains the upstream RV32E/M/Zicsr, `ilp32e` configuration.
The main profile saves all 32 integer registers on traps. Its Phase 3
single-hart scheduler runs native tasks on separate stacks with round robin,
FCFS, and priority policies, counting events, measured task statistics, and
a public task API. Phase 4 adds a protected kernel heap, owned physical pages,
dynamic task stacks, and PMP checks against other live task stacks. Full
process isolation remains incomplete. The native VirtIO graphical desktop
shares this kernel with the serial shell; see [desktop instructions](docs/PHASE8_DESKTOP.md).

## Features

![recording](./screenshots/riscv-os.gif)

The OS has reached the MVP state: it is complete enough to load and run external
programs. Conceptually it is closer to C64's
[Kernal](https://en.wikipedia.org/wiki/KERNAL) than to Linux or any RTOS -
one foreground program loads at a time, on top of a small set of system
services. That program may create concurrent tasks in the main profile.

### Implemented features

- text framebuffer (80x25 or 40x25 characters, depending on the platform),
  rendered on the terminal
- trivial shell
- UART, RTC and PLIC drivers behind a hardware abstraction layer (HAL)
- interrupt-driven keyboard input
- [system functions](docs/api.md) callable via `ecall`
- interrupt and exception handlers
- User Mode for the shell and programs, Machine Mode for the system, memory
  protected with PMP
- standard library: strings, 32/64-bit math, screen, time and file functions
- bounded kernel heap and physical page allocator on the main profile
- native `mem` shell inspection of layout, heap, pages, stacks and endianness
- trivial, read-only file system (TAR-based)
- external programs (in Assembly, C and Rust), loadable from a disc image
- Unicode support (including wide characters and emoji)

### Planned features

- system events
- per-process virtual memory and full isolation
- running on physical devices (Raspberry Pi Pico 2 - in progress, see
  [#114](https://github.com/ddrcode/riscv-os/issues/114))

## Building and dependencies

[Nix](https://nixos.org/download/#download-nix) provides all the dependencies
(the exact nixpkgs revision is pinned in `nixpkgs.nix`). Enter the project folder
and type `nix-shell`, or - if you use
[nix direnv](https://github.com/nix-community/nix-direnv) - `direnv allow`.
Without nix, install RISC-V binutils/gcc and QEMU manually; the Rust programs
additionally need rustup (the toolchain itself is pinned in
`apps/rust-toolchain.toml`).

On Ubuntu WSL with `riscv64-unknown-elf-gcc`, append
`TOOL=riscv64-unknown-elf CC=riscv64-unknown-elf-gcc` to `make` commands.
Build output is under `build/<profile>/`. The default RV32IMA disc contains
seven inherited Assembly/C apps plus `sched-demo` and `sched-lab`; the Rust apps are not yet validated for
that profile. See [building](docs/building.md) for both profiles.

For the full experience, build the applications disc and start the system with it:

```bash
cd apps
make disc
cd ..
make run DRIVE=apps/disc.tar
```

The most important Makefile targets:

- `make run` - runs the system in QEMU
- `make test` - builds and runs all the tests in QEMU
- `make run TEST_NAME=math64` - runs a single test, with the output on the console
- `make debug TEST_NAME=math64` - starts a test in QEMU and waits for GDB
- `make gdb TEST_NAME=math64` - connects GDB to QEMU
- `make release` - optimized, stripped binary

Every target accepts a `MACHINE` parameter, e.g. `make run MACHINE=sifive_u`.
The available machines are `virt` (default), `sifive_u` and `sifive_e`
(no disc support on the last one).

### Output options

The `OUTPUT_DEV` option selects where the system output goes,
e.g. `make run OUTPUT_DEV=3`:

- `1` - framebuffer only (can be inspected with GDB)
- `2` - serial console only
- `3` - framebuffer and serial console; in this mode the framebuffer content
  can be dumped to the console with the `fbdump` program
- `5` - the framebuffer is rendered on the terminal with escape codes (default)

## Documentation

See [docs](docs/README.md): [Phase 2 architecture](docs/PHASE2_ARCHITECTURE.md),
[implementation status](docs/IMPLEMENTATION_STATUS.md),
[architecture](docs/architecture.md),
[building and running](docs/building.md), [API reference](docs/api.md),
[development guide](docs/development.md), [hardware support](docs/hardware.md).

## Credits

The initial setup and linker file were inspired by the
[chuckb/riscv-helloworld](https://github.com/chuckb/riscv-helloworld) project.

## References

This is a learning project, and these sources helped me the most:

- [Project F - FPGA & RISC-V Tutorials](https://projectf.io/posts/) -
  great, deep posts by Will Green on RISC-V assembly programming, including a
  [cheat sheet](https://projectf.io/posts/riscv-cheat-sheet/) that I use frequently
- [An Introduction to Assembly Programming with RISC-V](https://riscv-programming.org/book/riscv-book.html) -
  a very helpful free book by Prof. Edson Borin
- [RISC-V from scratch](https://twilco.github.io/riscv-from-scratch/2019/04/27/riscv-from-scratch-2.html) -
  Tyler Wilcock's detailed posts on hardware layouts, linker scripts and more
- [Using as - the GNU Assembler](http://microelectronics.esa.int/erc32/doc/as.pdf) -
  a book by Dean Elsner, Jay Fenlason & friends
- [RISC Assembler Reference](https://michaeljclark.github.io/asm.html) -
  a handy list of assembler directives by Michael Clark
- [Generic Virtual Platform (virt)](https://www.qemu.org/docs/master/system/riscv/virt.html) -
  documentation of QEMU's virt platform
- [RISC-V Options (for gcc)](https://gcc.gnu.org/onlinedocs/gcc/RISC-V-Options.html) -
  compilation options, with a clear description of the RISC-V extensions
