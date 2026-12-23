# SMKOS native GUI design system

Updated 2026-12-03. These pixels are produced by freestanding RV32 guest C
through the VirtIO GPU. The serial shell remains available in the same kernel.

## Palette and drawing

`kernel/desktop_render.c` owns the palette. Light is the boot default. The
requested light colors are background `#E8EDF3`, window `#FFFFFF`, secondary
`#F3F5F8`, elevated `#E3E8EE`, border `#D1D8E0`, text `#19212C`, muted
`#64748B`, accent `#2563EB`, hover token `#1D4ED8`, success `#16845B`,
warning `#D97706`, and error `#DC2626`. Dark colors are background `#11151C`,
window `#1B212B`, secondary `#242C38`, elevated `#303A48`, border `#394453`,
text `#F1F5F9`, muted `#A0AEC0`, accent `#60A5FA`, hover token `#3B82F6`,
success `#34D399`, warning `#FBBF24`, and error `#F87171`. Settings offers
two additional accent choices. The hover tokens are defined for future use;
current buttons do not yet animate hover or press states.

The guest draws application icons with lines and rectangles. The calculator
uses native seven-segment digits for results. The bitmap font has distinct
upper and lowercase letters and common expression punctuation; it is still
a small 5x7 ASCII font. The compositor clips each client area and draws
windows by z order. The monitor chart contains the last 12 CPU utilization
samples read from the scheduler, rather than generated activity.

## Layout and interaction

The 640x480 screen has a 32-pixel top panel, 68-pixel dock, and 34-pixel
bottom status strip. A window has a 28-pixel title bar, visible focus border,
and close, minimize, and maximize controls. Window geometry is clamped in the
desktop task so rendering and pointer hit testing use the same coordinates.
Four live windows are supported. Trying to open a fifth leaves existing
windows intact and reports the limit in the status strip. Alt+Tab switches
between visible windows, Alt+F4 closes the focused window, and Escape closes
menus or an editor filename dialog. Only the topmost window under the pointer
receives a click.

The calculator's four-column keypad uses a 100x25-pixel button and a 4-pixel
horizontal gap. Its event handler uses the same origin, row pitch, and column
pitch as its renderer. The editor uses 14-pixel line spacing and a guest
clipboard. Its document area scrolls to keep the cursor visible. File names
are limited to 19 bytes and documents to 511 editable bytes because SFS1
stores at most 512 bytes per file and this editor reserves one NUL byte.

## Resolution decision

The current GPU front buffer starts at `0x82000000` and the draw buffer at
`0x82200000`. Each 640x480x4 buffer occupies 1,228,800 bytes. A 1024x768x4
buffer would occupy 3,145,728 bytes, overlapping the next buffer at the
current addresses. The compositor, pointer mapping, QMP tests, and application
coordinates are also fixed to 640x480. No higher resolution is claimed until
those addresses and layouts are relocated and tested together.

## Guest screenshots

These files were captured with QEMU QMP `screendump` during
`tests/gui_rework_qmp.py` and converted losslessly from PPM to PNG:

- [Light desktop](screenshots/desktop-light.png)
- [Mouse-driven calculator](screenshots/calculator.png)
- [Multiline editor](screenshots/editor.png)
