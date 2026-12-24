# (Text) Screen handling functions
# author: David de Rosier
# https://github.com/ddrcode/riscv-os
#
# See LICENSE file for license details.

.include "macros.s"
.include "config.s"
.include "consts.s"

.global scr_init
.global clear_screen
.global scr_print
.global scr_println
.global show_cursor
.global get_cursor_pos
.global set_cursor_pos
.global print_screen
.global scr_backspace
.global scr_get_size

.global screen
.global screen_ptr

.macro screen_addr, reg
    la \reg, screen_ptr
    lw \reg, (\reg)
.endm

.macro get_cursor
    syscall SYSFN_FB_GET_CURSOR
.endm

.macro set_cursor
    syscall SYSFN_FB_SET_CURSOR
.endm

.section .text

fn scr_init
    stack_alloc 16
    mv a0, zero
    mv a1, sp
    syscall SYSFN_FB_INFO
    la t0, screen_ptr
    sw a0, (t0)
    stack_free 16
    ret
endfn


fn clear_screen
    la t0, screen_ptr
    lw t0, (t0)
    bnez t0, 9f
    setz a5
    ret
9:
    stack_alloc 4

    call scr_get_size
    mul a1, a0, a1                     # a1 = width * height

    screen_addr a0
    li a2, ' '
    call memfill

    setz a0
    setz a1
    call set_cursor_pos

    setz a5                            # set exit code
    stack_free 4
    ret
endfn


fn scr_get_size
    li a0, CFG_SCREEN_DIMENSIONS
    syscall SYSFN_GET_CFG
    li t0, 0xffff
    srli a1, a0, 16
    and a0, a0, t0
    ret
endfn


# a0 = NUL-terminated text. Return the new cursor in a0,a1.
fn scr_println
    li a1, 1
    j scr_write
endfn

fn scr_print
    li a1, 0
    j scr_write
endfn

# Keep the cursor in registers across scroll. Never copy controls into
# the cell array, even when a single call spans several screenfuls.
fn scr_write
    stack_alloc 32
    push s0, 24
    push s1, 20
    push a0, 16
    push a1, 12
    call scr_get_size
    push a0, 8
    push a1, 4
    call get_cursor_pos
    mv s0, a0
    mv s1, a1
1:
    pop t0, 16
    beqz t0, 2f
    lbu t1, (t0)
    beqz t1, 2f
    inc t0
    push t0, 16
    li t2, 10
    beq t1, t2, 4f
    li t2, 13
    bne t1, t2, 3f
    li s0, 0
    j 1b
2:
    pop t1, 12
    beqz t1, 5f
    push zero, 12
    j 4f
3:
    li t2, 32
    bgeu t1, t2, 6f
    mv t1, t2
6:
    pop t2, 8
    mul t0, s1, t2
    add t0, t0, s0
    screen_addr a0
    add t0, t0, a0
    sb t1, (t0)
    inc s0
    bltu s0, t2, 1b
4:
    li s0, 0
    inc s1
    pop t2, 4
    bltu s1, t2, 1b
    call scroll
    dec s1
    j 1b
5:
    mv a0, s0
    mv a1, s1
    call set_cursor_pos
    mv a0, s0
    mv a1, s1
    pop s1, 20
    pop s0, 24
    stack_free 32
    ret
endfn

# Sets cursor position
# a0 - cursor x position
# a1 - cursor y position (remains unchanged)
# returns cursor 16-bit number representing cursor in a0
# TODO check screen boundaries
fn set_cursor_pos
    stack_alloc
    mv a2, a1
    mv a1, a0
    mv a0, zero
    set_cursor
    stack_free
    ret
endfn


# Arguments
#     a0 - offset
fn set_cursor_pos_from_offset
    stack_alloc
    push a0, 8

    call scr_get_size
    mv t0, a0                          # Screen width

    pop a0, 8
    divu a2, a0, t0
    remu a1, a0, t0
    setz a0
    set_cursor
    srai a1, a0, 8
    andi a0, a0, 0xff
    stack_free
    ret
endfn


# Returns cursor position
# Arguments: none
# Returns:
#    a0 - x position
#    a1 - y position
fn get_cursor_pos
    stack_alloc
    mv a0, zero
    get_cursor
    srai a1, a0, 8
    andi a0, a0, 0xff
    stack_free
    ret
endfn


# Computes cursor offset - how many bytes it's away from the
# begining of the screen memory.
# Formula: 40*y+x
# Arguments: none
# Returns:
#     a0: offset
fn get_cursor_offset
    stack_alloc

    call scr_get_size
    push a0, 8

    call get_cursor_pos             # get cursor position as x,y coords

    pop t0, 8
    mul t0, t0, a1
    add a0, a0, t0                  # x+y
    stack_free
    ret
endfn


fn get_cursor_address
    stack_alloc 4
    call get_cursor_offset
    screen_addr t0
    add a0, a0, t0
    stack_free 4
    ret
endfn


fn show_cursor
    stack_alloc 4
    call get_cursor_offset
    screen_addr t0
    add t0, t0, a0
    li t1, '_'
    sb t1, (t0)
    stack_free 4
    ret
endfn


# Scrolls screen up by one line
# Arguments: a0 - number of lines to scroll (ignored)
# TODO make it respect a0 argument
fn scroll
    stack_alloc
    push s0, 8
    push s1, 4

    call scr_get_size
    mv s0, a0
    mv s1, a1

    # copy screen memory one line up
    screen_addr a0
    add a1, a0, s0
    addi t0, s1, -1
    mul a2, s0, t0                     # a2 = width * (height-1)
    call memcpy

    # fill the last line with spaces
    mv a1, s0
    li a2, ' '
    call memfill

    # adjust cursor position (one line up)
    call get_cursor_pos
    beqz a1, 1f
        dec a1
        call set_cursor_pos

1:
    pop s0, 8
    pop s1, 4
    stack_free
    ret
endfn


fn scr_backspace
    stack_alloc 4
    call get_cursor_pos
    beqz a0, 1f                        # do nothing if cursor_x is 0
    dec a0
    call set_cursor_pos
    call get_cursor_address
    li t0, ' '
    sb t0, (a0)
1:  stack_free 4
    ret
endfn


#--------------------------------------

.section .data

# FIXME temporary solution. Use fb functions instead
screen_ptr: .word 0
