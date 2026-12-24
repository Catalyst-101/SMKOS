# Architecture Lab | How to interpret each demonstration

`apps/apps/arch-lab/arch-lab.c` is a guest application. `kernel/architecture_models.c` and `headers/architecture_lab.h` implement shared model state for the app and desktop. Three kinds of evidence coexist. Native instructions execute on QEMU, saved registers and counters are observations of the guest, and numerical model results describe an educational machine. Running a simulator on RISC-V does not expose QEMU's internal pipeline or cache.

## Encoding and decoding

`p9_decode` extracts opcode [6:0], rd [11:7], funct3 [14:12], rs1 [19:15], rs2 [24:20] and funct7 [31:25]. The opcode determines which fields apply. `p9_encode` packs supported operands into words. Signed immediates are reconstructed before sign extension. The decoder covers a subset. `p9_pipeline_supported` further restricts executable model inputs.

| Format | How to reconstruct operands | Example and purpose |
|---|---|---|
| R | funct7, rs2, rs1, funct3, rd, opcode | add x3,x1,x2 writes a register |
| I | bits 31:20 give a 12-bit immediate, plus rs1, funct3 and rd | addi x1,x2,12. Shifts encode a shift amount and operation bits. |
| S | immediate from 31:25 and 11:7, rs2 supplies data | sw x3,0(x0) uses the low field for offset bits |
| B | immediate bits 12, 10:5, 4:1, 11 from 31, 30:25, 11:8, 7. Low bit zero | Conditional PC-relative branch comparing two registers |
| U | bits 31:12 give the upper value with 12 low zeros | lui forms a high constant |
| J | bits 20, 10:1, 11, 19:12 from 31, 30:21, 20, 19:12. Low bit zero | jal writes a link and changes PC |

```text
decode 0x002081b3
INSTRUCTION DECODE
0x002081b3  add  R-type   opcode=0110011
funct7   rs2    rs1    funct3  rd     opcode
0000000  00010  00001  000     00011  0110011
rd=x3  rs1=x1  rs2=x2  register ALU result

archlab encode addi 1 2 12
ARCHITECTURE LAB
I-type  rd=x1 (ra)  rs1=x2 (sp)  immediate=12
imm[11:0]     rs1    funct3  rd     opcode
000000001100  00010  000     00001  0010011
ENCODED: 0x00c10093 bits=0000_0000_1100_0001_0000_0000_1001_0011
```

`tests/instruction_encoding.py` assembled 13 instructions and checked the expected nine-word prefix and total length. `tools/embed_disassembly.py` provides compiler excerpts for `archlab compiler`. These show a specific compilation, not a runtime execution trace.

## Native ALU and modeled datapath

The CLI ALU path uses inline assembly on supplied values. It includes arithmetic, bitwise logic, shifts, signed/unsigned comparisons and M-extension operations. For 5 and 3, left shift multiplies 5 by eight, while signed division truncates to 1 with remainder 2. `p9_alu` and datapath updates are software functions. Their intermediate values cannot measure ALU propagation time.

```text
archlab alu 5 3
ARCHITECTURE LAB
Native RV32 operands   A=5   B=3
LIVE RV32 add=0x00000008  signed=8
LIVE RV32 sub=0x00000002  signed=2
LIVE RV32 and=0x00000001  signed=1
LIVE RV32 or=0x00000007   signed=7
LIVE RV32 xor=0x00000006  signed=6
LIVE RV32 sll=0x00000028  signed=40
LIVE RV32 sra=0x00000000  signed=0
LIVE RV32 slt=0x00000000  signed=0
LIVE RV32 sltu=0x00000000 signed=0
LIVE RV32 mul=0x0000000f  signed=15
LIVE RV32 div=0x00000001  signed=1
LIVE RV32 rem=0x00000002  signed=2
LIVE RV32 not=0xfffffffa  signed=-6

archlab datapath 0x002081b3
ARCHITECTURE LAB
SIMULATED datapath for add
IR=0x002081b3   R-type   opcode=0x00000033   register ALU result
x1=0x00000005  x2=0x00000003  Before WB  x3=0x00000000
RegWrite=1 ALUSrc=0 MemRead=0 MemWrite=0 MemToReg=0 Branch=0 Jump=0
IF  PC=0x00000000 ALU=0x00000000 MDR=0x00000000 NEXT=0x00000004
ID  PC=0x00000000 ALU=0x00000000 MDR=0x00000000 NEXT=0x00000004
EX  PC=0x00000000 ALU=0x00000008 MDR=0x00000000 NEXT=0x00000004
MEM PC=0x00000000 ALU=0x00000008 MDR=0x00000000 NEXT=0x00000004
WB  PC=0x00000000 ALU=0x00000008 MDR=0x00000000 NEXT=0x00000004
SIMULATED x3=0x00000008 memory[0]=0x12345678 cycles=5
```

`p9_datapath_reset` initializes an instruction and example registers. `p9_datapath_step` advances IF (instruction and sequential PC), ID (decode, read register file, select controls), EX (ALU, address or target), MEM (modeled memory access) and WB (result selection and register write). RegWrite enables the destination. ALUSrc selects the immediate path. MemRead and MemWrite govern data memory. MemToReg selects the load result. Branch and Jump affect next PC. The add example asserts only RegWrite among these signals. It passes the ALU value 8 through MEM to WB.

## Pipeline experiment

The six words in `demo_words` represent the following dependency chain.

| Word | Instruction | Effect |
|---|---|---|
| 00500093 | addi x1,x0,5 | x1 receives 5 |
| 00300113 | addi x2,x0,3 | x2 receives 3 |
| 002081b3 | add x3,x1,x2 | x3 receives 8 |
| 00302023 | sw x3,0(x0) | Store 8 into model memory |
| 00002203 | lw x4,0(x0) | Reload 8 |
| 004182b3 | add x5,x3,x4 | x5 receives 16 |

`p9_pipeline_reset` and `p9_pipeline_step` maintain stage slots and results that act as pipeline registers. Multiple instructions occupy different stages in one step. A read-after-write dependency exists when an older destination is a required input. In stall mode the model holds the front end and inserts bubbles. Forwarding supplies available producer results through `operand`. The load-use dependency still costs one stall. Forwarding events count supplied operands, so five saved cycles need not match four events.

| Measured model metric | stall | forward |
|---|---:|---:|
| Retired instructions | 6 | 6 |
| Cycles | 16 | 11 |
| Stalls | 6 | 1 |
| Forward events | 0 | 4 |
| Faults | 0 | 0 |
| CPI | 2.67 | 1.83 |
| IPC | 0.38 | 0.55 |

For this straight-line example, six instructions plus four fill/drain cycles plus the stalls gives 16 and 11. CPI = cycles / retired and IPC = retired / cycles. The displayed values round to two places. With equal assumed cycle periods the calculated speedup is 16 / 11 = **1.455x** and the cycle reduction is 5 / 16 = **31.25%**. These figures say nothing about the elapsed time of QEMU or an actual chip.

```text
archlab pipeline stall
ARCHITECTURE LAB
SIMULATED five-stage RV32 pipeline: IF ID EX MEM WB
hazard mode=stall
Cycle   IF       ID       EX       MEM      WB       Events
1       addi     -        -        -        -
2       addi     addi     -        -        -
3       add      addi     addi     -        -
4       sw       add      addi     addi     -        STALL
5       sw       add      -        addi     addi     STALL
6       sw       add      -        -        addi
7       lw       sw       add      -        -        STALL
8       lw       sw       -        add      -        STALL
9       lw       sw       -        -        add
10      add      lw       sw       -        -
11      -        add      lw       sw       -        STALL
12      -        add      -        lw       sw       STALL
13      -        add      -        -        lw
14      -        -        add      -        -
15      -        -        -        add      -
16      -        -        -        -        add
Total cycles=16
SIMULATED retired=6 stalls=6 forwards=0 faults=0
structural=0 predictions=0 misses=0 x3=8 x5=16
SIMULATED CPI=2.67 IPC=0.38

archlab pipeline forward
ARCHITECTURE LAB
SIMULATED five-stage RV32 pipeline: IF ID EX MEM WB
hazard mode=forward
Cycle   IF       ID       EX       MEM      WB       Events
1       addi     -        -        -        -
2       addi     addi     -        -        -
3       add      addi     addi     -        -
4       sw       add      addi     addi     -
5       lw       sw       add      addi     addi     FORWARD x2
6       add      lw       sw       add      addi     FORWARD x1
7       -        add      lw       sw       add      STALL
8       -        add      -        lw       sw
9       -        -        add      -        lw       FORWARD x1
10      -        -        -        add      -
11      -        -        -        -        add
Total cycles=11
SIMULATED retired=6 stalls=1 forwards=4 faults=0
structural=0 predictions=0 misses=0 x3=8 x5=16
SIMULATED CPI=1.83 IPC=0.55
```

**Other hazards.** Structural mode can suppress fetch when the memory stage occupies the shared resource. A control redirect flushes younger instructions on the wrong path. `p9_predict` supports constant predictions, one-bit history and two-bit saturating counters indexed by (PC >> 2) & 7. It charges two penalty cycles per wrong prediction. No branch occurs in the six-word comparison. The none mode omits protection against dependencies and can give incorrect results.

## Cache experiment

`p9_cache_access` operates on software lines. For capacity C, block B and associativity W, sets = C / (B x W). Block number = floor(address / B), offset = address modulo B, set = block modulo sets, tag = floor(block / sets). A valid matching tag is a hit. Invalid entries are used before eviction. A dirty line contains changes pending write-back. LRU prefers the least recently used candidate. FIFO and random policies are selectable. Write-through propagates writes immediately. Write-back delays them until replacement. Write-allocate fills a missing line on a store, while no-allocate bypasses that fill.

The configuration check accepts power-of-two block sizes from 4 to 64 bytes, capacity up to 1024 bytes, at most 32 lines and an integral number of sets. The eight-access examples use only small addresses.

Use `archlab cache 64 16 1 lru wb alloc repeat` and substitute ways 2 or trace `seq`. A direct-mapped 64-byte cache uses four sets, four offset bits and two index bits. Two ways leave two sets and one index bit. These results came from the captured serial sessions.

| Trace | Ways | Hits / misses | Hit rate | Evictions | Memory writes | AMAT in model cycles |
|---|---:|---:|---:|---:|---:|---:|
| repeat | 1 | 7 / 1 | 87.50% | 0 | 0 | 2.25 |
| repeat | 2 | 7 / 1 | 87.50% | 0 | 0 | 2.25 |
| seq | 1 | 3 / 5 | 37.50% | 3 | 1 | 7.25 |
| seq | 2 | 3 / 5 | 37.50% | 2 | 1 | 7.25 |

Repeat alternates bytes at 0 and 4 within the same line. The first miss is compulsory. The seq trace is 0, 4, 16, 0, 64 (store), 128, 0, 4. Blocks at 0, 64 and 128 map to set zero in both geometries. Returning to 0 after displacement illustrates a conflict because all four distinct blocks would fit in a fully associative four-line cache. The classification here is derived from the trace. The program reports aggregate misses. Two ways reduce evictions without improving hits on these traces.

AMAT = 1 + miss fraction x 10. The display uses hundredths of a cycle, so 225 means 2.25. The estimate does not separately charge dirty write latency. See the [transcript](TESTING_AND_RESULTS.md) for line contents.

## Additional demonstrations

`archlab calc cpi 200 400` returns CPI 2.00 and IPC 0.50 from supplied numbers. Calculator paths also cover speedup, Amdahl, time and frequency. `p9_heap_alloc` and `p9_heap_free` model splitting and coalescing independently of the kernel heap. Branch, editable registers, memory and pipeline stepping share data with the GUI. Native AMO and LR/SC examples and counter-based benchmarks are separate from these constructed costs. Use counter deltas only with the precise guest workload and environment recorded.
