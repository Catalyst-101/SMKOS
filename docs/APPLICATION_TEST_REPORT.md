# Application lifecycle checkpoint

2026-12-04. `make -s test-terminal-apps` passed after the shared text-mode
transition repair. `make -s test-all` subsequently passed in full.

The terminal test alternates Snake and Tetris 20 times, using both q and
ASCII ETX (Ctrl+C). Each exit must emit reset attributes, reset scroll region,
show cursor and clear-screen codes. After the final clear, rendered bytes
must contain no game Unicode glyphs. The test then submits a shell echo
command and launches the next game; final shutdown must succeed without
panic. Serial-only game launches still return capability messages.

This proves the bounded exit paths; it does not prove every collision,
rotation, food placement, score, restart or pause mechanic. Those remain
pending in the comprehensive audit. The prior test only observed launch and
shutdown; its screen reconstruction retained cells across clear-screen
sequences and therefore was insufficient to establish exit cleanliness.

Modified guest code: `video_switch_mode` in `src/drivers/video_terminal.s`,
Snake `handle_input` and Tetris `handle_input`. No new guest runtime or
host-side feature implementation was added.
