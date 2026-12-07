/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup RTEMSBSPsX8664AMD64
 *
 * @brief BSP SMP implementation
 */

/*
 * Copyright (C) 2024 Matheus Pecoraro
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include <rtems/score/smpimpl.h>

#include <apic.h>
#include <assert.h>
#include <bsp.h>
#include <bsp/fatal.h>
#include <bsp/irq.h>
#include <smp.h>
#include <rtems/score/atomic.h>
#include <rtems/score/cpu_asm.h>
#include <libcpu/page.h>
#include <rtems/score/idt.h>

#include <string.h>

extern void _Trampoline_start(void);
extern const uint64_t _Trampoline_size;

static bool has_ap_started = false;

#define IA32_TSC_ADJUST 0x3b

#define TSC_WARP_TEST_ROUNDS 1000

static bool has_tsc_adjust;

static uint64_t boot_tsc_adjust;

/* The processor which reads the time stamp counter next, 0 is the boot one */
static Atomic_Uint tsc_warp_test_turn;

static uint64_t tsc_warp_test_last;

static bool has_tsc_warp;

static bool cpu_has_tsc_adjust(void)
{
  uint32_t eax;
  uint32_t ebx;
  uint32_t ecx;
  uint32_t edx;

  __asm__ volatile ("cpuid"
                    : "=a" (eax), "=b" (ebx), "=c" (ecx), "=d" (edx)
                    : "a" (0), "c" (0));

  if (eax < 7) {
    return false;
  }

  __asm__ volatile ("cpuid"
                    : "=a" (eax), "=b" (ebx), "=c" (ecx), "=d" (edx)
                    : "a" (7), "c" (0));

  /* Bit 1 of EBX of leaf 7 indicates the IA32_TSC_ADJUST MSR */
  return (ebx & (UINT32_C(1) << 1)) != 0;
}

/*
 * The RDTSC instruction waits until the load of the turn variable has
 * completed.  The MFENCE instruction ensures this on AMD processors and the
 * LFENCE instruction ensures this on Intel processors.
 */
static uint64_t read_tsc_ordered(void)
{
  uint32_t low;
  uint32_t high;

  __asm__ volatile (
    "mfence; lfence; rdtsc" : "=a" (low), "=d" (high) : : "memory"
  );

  return ((uint64_t) high << 32) | low;
}

/*
 * The boot processor and the new processor read the time stamp counter in
 * turn.  A value below the previous value of the other processor is a warp.
 */
static void tsc_warp_test(unsigned int self)
{
  for (uint32_t i = 0; i < TSC_WARP_TEST_ROUNDS; ++i) {
    uint64_t now;

    while (
      _Atomic_Load_uint(&tsc_warp_test_turn, ATOMIC_ORDER_ACQUIRE) != self
    ) {
      amd64_spinwait();
    }

    now = read_tsc_ordered();

    if (now < tsc_warp_test_last) {
      has_tsc_warp = true;
    }

    tsc_warp_test_last = now;
    _Atomic_Store_uint(&tsc_warp_test_turn, 1 - self, ATOMIC_ORDER_RELEASE);
  }
}

static void check_tsc_warp(void)
{
  tsc_warp_test(0);

  while (_Atomic_Load_uint(&tsc_warp_test_turn, ATOMIC_ORDER_ACQUIRE) != 0) {
    amd64_spinwait();
  }

  if (has_tsc_warp) {
    bsp_fatal(AMD64_FATAL_TSC_NOT_SYNCHRONIZED);
  }
}

/**
 * @brief Copies the trampoline code to the address where APs will boot from.
 *
 * TODO: We should ideally parse through the UEFI Memory Map to find a
 *       free page under 1MB
 */
static void copy_trampoline(void)
{
  /* Copy the trampoline code to its destiny address */
  void* trampoline_dest = (void*) TRAMPOLINE_ADDR;
  memcpy(trampoline_dest, (void*) _Trampoline_start, _Trampoline_size);
}

/**
 * @brief Waits for the Application Processor to set the flag.
 *
 * @param timeout_ms Timeout in milliseconds.
 *
 * @return true if successful.
 */
static bool wait_for_ap(uint32_t timeout_ms)
{
  uint8_t chan2_value;
  uint32_t pit_ticks = PIT_FREQUENCY/1000; /* a millisecond */

  PIT_CHAN2_ENABLE(chan2_value);
  PIT_CHAN2_WRITE_TICKS(pit_ticks);

  for (uint32_t i = 0; has_ap_started == false && i < timeout_ms; i++) {
    PIT_CHAN2_START_DELAY(chan2_value);
    PIT_CHAN2_WAIT_DELAY(pit_ticks);
    amd64_spinwait();
  }

  return has_ap_started;
}

static void bsp_inter_processor_interrupt(void* arg)
{
  (void) arg;

  _SMP_Inter_processor_interrupt_handler(_Per_CPU_Get());
}

void _CPU_SMP_Prepare_start_multitasking(void)
{
  /* Do nothing */
}

bool _CPU_SMP_Start_processor(uint32_t cpu_index)
{
  has_ap_started = false;
  has_tsc_warp = false;
  tsc_warp_test_last = 0;
  _Atomic_Store_uint(&tsc_warp_test_turn, 0, ATOMIC_ORDER_RELAXED);

  lapic_start_ap(cpu_index, TRAMPOLINE_PAGE_VECTOR);

  if (!wait_for_ap(WAIT_FOR_AP_TIMEOUT_MS)) {
    return false;
  }

  check_tsc_warp();
  return true;
}

uint32_t _CPU_SMP_Get_current_processor(void)
{
  uint8_t lapic_id = lapic_get_id();
  return bsp_lapic_to_cpu_map[lapic_id];
}

uint32_t _CPU_SMP_Initialize(void)
{
  has_tsc_adjust = cpu_has_tsc_adjust();

  if (has_tsc_adjust) {
    boot_tsc_adjust = rdmsr(IA32_TSC_ADJUST);
  }

  copy_trampoline();
  return lapic_get_num_of_procesors();
}

void _CPU_SMP_Finalize_initialization(uint32_t cpu_count)
{
  (void) cpu_count;

  rtems_status_code sc = rtems_interrupt_handler_install(
    BSP_VECTOR_IPI,
    "IPI",
    RTEMS_INTERRUPT_UNIQUE,
    bsp_inter_processor_interrupt,
    NULL
  );
  assert(sc == RTEMS_SUCCESSFUL);
}

void _CPU_SMP_Send_interrupt(uint32_t target_processor_index)
{
  lapic_send_ipi(target_processor_index, AMD64_IDT_VECTOR_IPI);
}

void smp_init_ap(void)
{
  if (has_tsc_adjust) {
    wrmsr(
      IA32_TSC_ADJUST,
      (uint32_t) boot_tsc_adjust,
      (uint32_t) (boot_tsc_adjust >> 32)
    );
  }

  has_ap_started = true;
  tsc_warp_test(1);

  Context_Control_fp* null_fp_context_p = &_CPU_Null_fp_context;
  _CPU_Context_restore_fp(&null_fp_context_p);

  bsp_lapic_base[LAPIC_REGISTER_SPURIOUS] =
    LAPIC_SPURIOUS_ENABLE | BSP_VECTOR_SPURIOUS;

  lidt(&amd64_idtr);

  _SMP_Start_multitasking_on_secondary_processor(_Per_CPU_Get());
}
