# SMKOS desktop guide

## Desktop reboot

Save your edits, then use **P > Reboot** or type `reboot` in Terminal. The desktop starts a new session in the same QEMU window. Saved disk files survive. Open windows and unsaved edits are cleared.

In Ubuntu, open the `riscv-os` folder and run `make run-gui`. The default launcher builds the applications and serial kernel, attaches the application archive and uses the existing `smkos.img`. Close an older QEMU session first. Use the P button at the top right to shut down.

The left rail opens apps. Click a window to focus it. The three title controls maximize or restore, minimize and close, in that order. Click an app on the rail to restore it. The desktop supports four windows at once, including minimized ones. Close an unused window if a new one cannot open.

## Terminal

Click the first icon or the Terminal title bar. Try these commands one at a time.

~~~text
regs
csr
decode 0x002081b3
archlab alu 5 3
archlab compiler
memmap
diskinfo
pwd
ls -l
~~~

Use the wheel or Page Up and Page Down for scrollback. Up and Down recall eight recent commands. Left, Right, Home, End, Delete and Backspace edit the command. Ctrl+C cancels the input line. The input field pans as you type. The limit is 127 characters, 192 scrollback rows and 8,191 captured bytes per command.

The graphical and serial terminals share a shell, current directory and foreground app loader. Allow one command to finish before submitting the next. Background tasks can also print to the serial console. Use the power menu for shutdown, Settings for desktop colors and the serial shell for session controls such as `prompt`, `theme`, `kill` and `priority`. For `sched-demo` use `make run-demo` because the desktop occupies one of the six available worker slots. For Snake or Tetris, shut down and use `make run-cli DRIVE=apps/disc.tar`.

![Terminal after launching hello-c](screenshots/desktop/hello.png)

## Files

**Archive** contains read-only applications. Select an entry, then press Enter or click the highlighted action. Use Prev and Next to see the remaining entries. The mouse wheel and arrow keys change selection.

| Entry | Action |
|---|---|
| `arch-lab` | Open Lab brings up the native graphical lab. |
| `hello-c`, `hello-asm`, `date`, `ls` | Run sends the app to Terminal. |
| `spawn-a.elf` or `spawn-b.elf` | Spawn starts a background task. Check `ps` or the serial console. |
| `fbdump` | Info explains this raw framebuffer utility has no GUI output. |
| Text on Disk | Open loads the selected file in Text Editor, up to 511 bytes. Save existing edits first. |

![Archive with a selected app](screenshots/desktop/archive.png)
![Framebuffer utility explanation](screenshots/desktop/info.png)

**Disk** lists stored file paths, eight per page. It does not show directory rows. Use `mkdir`, `cd` and `ls` in Terminal to work with folders. The archive marker `.system` is hidden. Do not format the existing image.

## Clock

The top row shows the real-time clock in UTC and the guest's uptime. Pakistan time is UTC plus five hours. The stopwatch measures elapsed time. The countdown starts with one minute and the bar shrinks as time passes. Both show hours, minutes and seconds. Adjust the countdown with +1 MIN or -1 MIN. Each timer has its own pause, resume and reset controls. The stopwatch and countdown use RTC seconds, with one-second resolution. Uptime counts guest scheduler ticks and may advance more slowly under graphics load.

![Stopwatch and countdown running](screenshots/desktop/running.png)

![Countdown complete](screenshots/desktop/expiry.png)

## Architecture Lab

1. Open **Pipe**. Highlighted stages hold the next instructions to process. Click Step to advance one cycle, Run to finish or Reset to replay. Mode changes hazard handling and resets the program.
2. With the built-in program and forwarding, look for six retired instructions, 11 cycles, one stall and four forwarded operands. The final x5 value is 16.
3. In **Cache**, click Reset and then Repeated once. The first access misses and the next seven hit. The table shows each set, way, tag and the first four bytes. AMAT is in simulated cycles.
4. In **Code**, type `0x002081b3` and press Enter. Check the hexadecimal word, binary bits, mnemonic and instruction type. Add Word appends the instruction to the program.
5. **Live** shows real guest counters. **More** opens Branch, Alloc, Perf and Path. **Regs** separates saved register values from editable model values. **Mem** reads permitted guest addresses.

![First pipeline step](screenshots/desktop/step.png)
![Completed forwarding run](screenshots/desktop/complete.png)
![Cache after repeated accesses](screenshots/desktop/repeat.png)
![Decoder](screenshots/desktop/code.png)

All screenshots show native guest pixels captured with QEMU QMP on a disposable disk. The Architecture Lab simulations illustrate behavior and do not measure a physical RISC-V processor.
