/*
 * Bare-metal start-up for running programs in the Sail model.
 *
 * Runs in M-mode: enables FP and vector state, sets up the stack,
 * clears .bss, calls main() and passes its return value to the
 * simulator through HTIF (see htif.c).
 */
  .section .text.init, "ax"
  .globl _start
_start:
  .option push
  .option norelax
  la    gp, __global_pointer$
  .option pop
  la    sp, __stack_top

  la    t0, trap
  csrw  mtvec, t0

  li    t0, (1 << 13) | (1 << 9)     /* mstatus.FS = mstatus.VS = Initial */
  csrs  mstatus, t0

  la    t0, __bss_start
  la    t1, __bss_end
1:
  bgeu  t0, t1, 2f
  sd    zero, 0(t0)
  addi  t0, t0, 8
  j     1b
2:
  li    a0, 0
  li    a1, 0
  call  main
  call  exit

/* Any trap is a failure: report mcause and stop. */
  .align 2
trap:
  csrr  a0, mcause
  csrr  a1, mepc
  csrr  a2, mtval
  call  __trap
