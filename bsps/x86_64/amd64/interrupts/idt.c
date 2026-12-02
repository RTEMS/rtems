/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup RTEMSBSPsX8664AMD64
 *
 * @brief Interrupts support
 */

/*
 * Copyright (c) 2018 Amaan Cheval <amaan.cheval@gmail.com>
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
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <apic.h>
#include <bsp/fatal.h>
#include <bsp/irq-generic.h>
#include <rtems.h>
#include <rtems/score/idt.h>
#include <rtems/score/basedefs.h>
#include <rtems/score/interr.h>
#include <rtems/score/x86_64.h>
#include <rtems/score/cpuimpl.h>
#include <rtems/score/processormaskimpl.h>

#include <stdint.h>

/*
 * The IDT maps every interrupt vector to an interrupt_descriptor based on the
 * vector number.
 */
interrupt_descriptor amd64_idt[IDT_SIZE] RTEMS_ALIGNED(8) = { { 0 } };

struct idt_record amd64_idtr = {
  .limit = (IDT_SIZE * 16) - 1,
  .base = (uintptr_t) amd64_idt
};

/**
 * Exception vectors of the processor
 * @see EXCEPTION_ENTRY
 */
static const uintptr_t amd64_exceptions[BSP_VECTOR_APIC_FIRST] = {
  (uintptr_t) amd64_exception_prologue_0,
  (uintptr_t) amd64_exception_prologue_1,
  (uintptr_t) amd64_exception_prologue_2,
  (uintptr_t) amd64_exception_prologue_3,
  (uintptr_t) amd64_exception_prologue_4,
  (uintptr_t) amd64_exception_prologue_5,
  (uintptr_t) amd64_exception_prologue_6,
  (uintptr_t) amd64_exception_prologue_7,
  (uintptr_t) amd64_exception_prologue_8,
  (uintptr_t) amd64_exception_prologue_9,
  (uintptr_t) amd64_exception_prologue_10,
  (uintptr_t) amd64_exception_prologue_11,
  (uintptr_t) amd64_exception_prologue_12,
  (uintptr_t) amd64_exception_prologue_13,
  (uintptr_t) amd64_exception_prologue_14,
  (uintptr_t) amd64_exception_prologue_15,
  (uintptr_t) amd64_exception_prologue_16,
  (uintptr_t) amd64_exception_prologue_17,
  (uintptr_t) amd64_exception_prologue_18,
  (uintptr_t) amd64_exception_prologue_19,
  (uintptr_t) amd64_exception_prologue_20,
  (uintptr_t) amd64_exception_prologue_21,
  (uintptr_t) amd64_exception_prologue_22,
  (uintptr_t) amd64_exception_prologue_23,
  (uintptr_t) amd64_exception_prologue_24,
  (uintptr_t) amd64_exception_prologue_25,
  (uintptr_t) amd64_exception_prologue_26,
  (uintptr_t) amd64_exception_prologue_27,
  (uintptr_t) amd64_exception_prologue_28,
  (uintptr_t) amd64_exception_prologue_29,
  (uintptr_t) amd64_exception_prologue_30,
  (uintptr_t) amd64_exception_prologue_31
};

/* Defined in isr_handler.S */
extern char amd64_interrupt_entries[];

#define AMD64_INTERRUPT_ENTRY_SIZE 16

/*
 * Maps the IDT vector to the interrupt vector.  BSP_INTERRUPT_VECTOR_COUNT
 * marks an IDT vector without an interrupt vector.
 */
static uint16_t amd64_interrupt_vectors[IDT_SIZE];

typedef struct {
  /* NULL, if no I/O APIC has a pin for the global system interrupt */
  ioapic_t ioapic;

  /* Pin of the global system interrupt */
  uint8_t pin;

  /* Zero, if the global system interrupt has no IDT vector */
  uint8_t idt_vector;

  /* True, if the global system interrupt is enabled */
  bool enabled;

  /* Index of the target processor */
  uint32_t cpu_index;
} amd64_gsi_control;

static amd64_gsi_control amd64_gsis[AMD64_INTERRUPT_GSI_COUNT];

RTEMS_STATIC_ASSERT(
  AMD64_INTERRUPT_GSI_COUNT <=
    AMD64_IDT_VECTOR_DEVICE_LAST - AMD64_IDT_VECTOR_DEVICE_FIRST + 1,
  AMD64_INTERRUPT_GSI_COUNT
);

static uint8_t amd64_next_device_idt_vector = AMD64_IDT_VECTOR_DEVICE_FIRST;

/* The lock protects the IDT vector allocation and the state of the GSIs */
RTEMS_INTERRUPT_LOCK_DEFINE(static, amd64_interrupt_lock, "Interrupts")

static bool amd64_is_gsi(rtems_vector_number vector)
{
  return vector < AMD64_INTERRUPT_GSI_COUNT;
}

static bool amd64_gsi_is_level_triggered(rtems_vector_number vector)
{
  return !ioapic_is_edge_triggered(amd64_gsis[vector].ioapic,
                                   amd64_gsis[vector].pin);
}

static rtems_interrupt_signal_variant amd64_gsi_get_trigger_signal(
  rtems_vector_number vector
)
{
  bool active_high;

  active_high = ioapic_is_active_high(amd64_gsis[vector].ioapic,
                                      amd64_gsis[vector].pin);

  if (amd64_gsi_is_level_triggered(vector)) {
    return active_high ? RTEMS_INTERRUPT_SIGNAL_LEVEL_HIGH :
      RTEMS_INTERRUPT_SIGNAL_LEVEL_LOW;
  }

  return active_high ? RTEMS_INTERRUPT_SIGNAL_EDGE_RAISING :
    RTEMS_INTERRUPT_SIGNAL_EDGE_FALLING;
}

static void amd64_gsi_initialize(void)
{
  for (uint32_t gsi = 0; gsi < AMD64_INTERRUPT_GSI_COUNT; ++gsi) {
    ioapic_t ioapic;
    uint8_t  pin;

    if (apic_get_gsi_pin(gsi, &ioapic, &pin) &&
        !ioapic_is_disabled(ioapic, pin)) {
      amd64_gsis[gsi].ioapic = ioapic;
      amd64_gsis[gsi].pin = pin;
    }
  }
}

/* Returns zero, if the vector has no IDT vector */
static uint8_t amd64_get_idt_vector(rtems_vector_number vector)
{
  switch (vector) {
    case BSP_VECTOR_APIC_TIMER:
      return AMD64_IDT_VECTOR_APIC_TIMER;
    case BSP_VECTOR_IPI:
      return AMD64_IDT_VECTOR_IPI;
    case BSP_VECTOR_SOFTWARE:
      return AMD64_IDT_VECTOR_SOFTWARE;
    default:
      if (amd64_is_gsi(vector)) {
        return amd64_gsis[vector].idt_vector;
      }

      return 0;
  }
}

/* The global system interrupts keep their IDT vector once they have one */
static uint8_t amd64_gsi_allocate_idt_vector(rtems_vector_number vector)
{
  uint8_t idt_vector;

  idt_vector = amd64_next_device_idt_vector;
  ++amd64_next_device_idt_vector;
  amd64_interrupt_vectors[idt_vector] = (uint16_t) vector;
  amd64_gsis[vector].idt_vector = idt_vector;
  return idt_vector;
}

static void amd64_gsi_enable(rtems_vector_number vector)
{
  rtems_interrupt_lock_context lock_context;
  amd64_gsi_control           *gsi;

  gsi = &amd64_gsis[vector];
  rtems_interrupt_lock_acquire(&amd64_interrupt_lock, &lock_context);

  if (gsi->idt_vector == 0) {
    ioapic_set_vector(
      gsi->ioapic,
      gsi->pin,
      amd64_gsi_allocate_idt_vector(vector)
    );
  }

  gsi->enabled = true;
  ioapic_set_masked(gsi->ioapic, gsi->pin, false);
  rtems_interrupt_lock_release(&amd64_interrupt_lock, &lock_context);
}

static void amd64_gsi_disable(rtems_vector_number vector)
{
  rtems_interrupt_lock_context lock_context;

  rtems_interrupt_lock_acquire(&amd64_interrupt_lock, &lock_context);
  amd64_gsis[vector].enabled = false;

  if (amd64_gsis[vector].idt_vector != 0) {
    ioapic_set_masked(amd64_gsis[vector].ioapic, amd64_gsis[vector].pin, true);
  }

  rtems_interrupt_lock_release(&amd64_interrupt_lock, &lock_context);
}

static void amd64_gsi_unmask_if_enabled(rtems_vector_number vector)
{
  rtems_interrupt_lock_context lock_context;

  rtems_interrupt_lock_acquire(&amd64_interrupt_lock, &lock_context);

  if (amd64_gsis[vector].enabled) {
    ioapic_set_masked(amd64_gsis[vector].ioapic, amd64_gsis[vector].pin, false);
  }

  rtems_interrupt_lock_release(&amd64_interrupt_lock, &lock_context);
}

rtems_status_code amd64_interrupt_set_trigger_signal(
  rtems_vector_number            vector,
  rtems_interrupt_signal_variant signal
)
{
  rtems_interrupt_lock_context lock_context;
  amd64_gsi_control           *gsi;
  bool                         edge_triggered;
  bool                         active_high;
  rtems_status_code            sc;

  if (!amd64_is_gsi(vector) || !bsp_interrupt_is_valid_vector(vector)) {
    return RTEMS_INVALID_ID;
  }

  switch (signal) {
    case RTEMS_INTERRUPT_SIGNAL_LEVEL_LOW:
      edge_triggered = false;
      active_high = false;
      break;
    case RTEMS_INTERRUPT_SIGNAL_LEVEL_HIGH:
      edge_triggered = false;
      active_high = true;
      break;
    case RTEMS_INTERRUPT_SIGNAL_EDGE_FALLING:
      edge_triggered = true;
      active_high = false;
      break;
    case RTEMS_INTERRUPT_SIGNAL_EDGE_RAISING:
      edge_triggered = true;
      active_high = true;
      break;
    default:
      return RTEMS_INVALID_NUMBER;
  }

  gsi = &amd64_gsis[vector];
  rtems_interrupt_lock_acquire(&amd64_interrupt_lock, &lock_context);

  if (gsi->enabled) {
    sc = RTEMS_INCORRECT_STATE;
  } else {
    (void) ioapic_set_triggermode(gsi->ioapic, gsi->pin, edge_triggered);
    (void) ioapic_set_polarity(gsi->ioapic, gsi->pin, active_high);
    sc = RTEMS_SUCCESSFUL;
  }

  rtems_interrupt_lock_release(&amd64_interrupt_lock, &lock_context);
  return sc;
}

void lidt(struct idt_record *ptr)
{
  __asm__ volatile ("lidt %0" :: "m"(*ptr));
}

interrupt_descriptor amd64_create_interrupt_descriptor(
  uintptr_t handler, uint8_t types_and_attributes
)
{
  interrupt_descriptor entry = {
    .offset_0 = handler & 0xffff,
    .segment_selector = amd64_get_cs(),
    .interrupt_stack_table = 0,
    .type_and_attributes = types_and_attributes,
    .offset_1 = (handler >> 16) & 0xffff,
    .offset_2 = handler >> 32,
    .reserved_zero = 0,
  };
  return entry;
}

uintptr_t amd64_get_handler_from_idt(uint32_t vector)
{
  interrupt_descriptor entry = amd64_idt[vector];
  uintptr_t handler = entry.offset_0 | (entry.offset_1 << 16) |
    ((uint64_t) entry.offset_2 << 32);
  return handler;
}

void amd64_install_raw_interrupt(
  uint32_t vector, uintptr_t new_handler, uintptr_t *old_handler
)
{
  *old_handler = amd64_get_handler_from_idt(vector);
  interrupt_descriptor new_desc = amd64_create_interrupt_descriptor(
    new_handler,
    IDT_INTERRUPT_GATE | IDT_PRESENT
  );
  amd64_idt[vector] = new_desc;
}

void amd64_dispatch_isr(rtems_vector_number idt_vector)
{
  rtems_vector_number vector;

  /*
   * The Local APIC delivers a spurious interrupt request of the legacy PIC in
   * the ExtINT mode, which takes no acknowledge.
   */
  if (idt_vector < AMD64_IDT_VECTOR_DEVICE_FIRST) {
    return;
  }

  vector = amd64_interrupt_vectors[idt_vector];

  /*
   * A level triggered pin requests the interrupt again after the acknowledge
   * as long as the device asserts it.  The pin is therefore masked until the
   * handlers have run.
   */
  if (amd64_is_gsi(vector) && amd64_gsi_is_level_triggered(vector)) {
    ioapic_set_masked(amd64_gsis[vector].ioapic, amd64_gsis[vector].pin, true);
    lapic_eoi();
    bsp_interrupt_handler_dispatch(vector);
    amd64_gsi_unmask_if_enabled(vector);
    return;
  }

  /*
   * Acknowledge an edge triggered request before the handlers run.  It
   * clears the in service bit and thus the processor priority, which is what
   * allows a handler to enable interrupts and take a nested interrupt of the
   * same vector.
   */
  lapic_eoi();

  if (vector < BSP_INTERRUPT_VECTOR_COUNT) {
    bsp_interrupt_handler_dispatch(vector);
  }
}

void amd64_exception_handler(CPU_Exception_frame *frame)
{
  _Terminate(RTEMS_FATAL_SOURCE_EXCEPTION, (rtems_fatal_code) frame);
}

bool bsp_interrupt_is_valid_vector(rtems_vector_number vector)
{
  if (amd64_is_gsi(vector)) {
    return amd64_gsis[vector].ioapic != NULL;
  }

  return vector >= AMD64_INTERRUPT_LAPIC_FIRST &&
    vector < (rtems_vector_number) BSP_INTERRUPT_VECTOR_COUNT;
}

void bsp_interrupt_facility_initialize(void)
{
  uintptr_t old;

  for (uint32_t i = 0; i < BSP_VECTOR_APIC_FIRST; i++) {
    amd64_install_raw_interrupt(i, amd64_exceptions[i], &old);
  }

  for (uint32_t i = 0; i < IDT_SIZE; i++) {
    amd64_interrupt_vectors[i] = BSP_INTERRUPT_VECTOR_COUNT;
  }

  amd64_interrupt_vectors[AMD64_IDT_VECTOR_APIC_TIMER] = BSP_VECTOR_APIC_TIMER;
  amd64_interrupt_vectors[AMD64_IDT_VECTOR_IPI] = BSP_VECTOR_IPI;
  amd64_interrupt_vectors[AMD64_IDT_VECTOR_SOFTWARE] = BSP_VECTOR_SOFTWARE;

  for (uint32_t i = BSP_VECTOR_APIC_FIRST; i < IDT_SIZE; i++) {
    amd64_install_raw_interrupt(
      i,
      (uintptr_t) &amd64_interrupt_entries[
        (i - BSP_VECTOR_APIC_FIRST) * AMD64_INTERRUPT_ENTRY_SIZE
      ],
      &old
    );
  }

  lidt(&amd64_idtr);

  if (apic_initialize() == false) {
    bsp_fatal(BSP_FATAL_INTERRUPT_INITIALIZATION);
  }

  amd64_gsi_initialize();
}

/*
 * The pins of the I/O APICs and the local vector table entry of the Local
 * APIC timer have a mask bit.  The interprocessor and software vectors are
 * delivered by a write to the interrupt command register and there is nothing
 * which masks them.
 */
rtems_status_code bsp_interrupt_vector_disable(rtems_vector_number vector)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  if (amd64_is_gsi(vector)) {
    amd64_gsi_disable(vector);
    return RTEMS_SUCCESSFUL;
  }

  if (vector != BSP_VECTOR_APIC_TIMER) {
    return RTEMS_UNSATISFIED;
  }

  lapic_timer_set_masked(true);
  return RTEMS_SUCCESSFUL;
}

rtems_status_code bsp_interrupt_set_priority(
  rtems_vector_number vector,
  uint32_t priority
)
{
  (void) vector;
  (void) priority;

  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));
  return RTEMS_UNSATISFIED;
}

rtems_status_code bsp_interrupt_get_priority(
  rtems_vector_number vector,
  uint32_t *priority
)
{
  (void) vector;
  (void) priority;

  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));
  bsp_interrupt_assert(priority != NULL);
  return RTEMS_UNSATISFIED;
}

rtems_status_code bsp_interrupt_get_attributes(
  rtems_vector_number         vector,
  rtems_interrupt_attributes *attributes
)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  attributes->is_maskable = true;

  if (amd64_is_gsi(vector)) {
    attributes->can_enable = true;
    attributes->maybe_enable = true;
    attributes->can_disable = true;
    attributes->maybe_disable = true;
    attributes->trigger_signal = amd64_gsi_get_trigger_signal(vector);
    attributes->cleared_by_acknowledge = !amd64_gsi_is_level_triggered(vector);
#ifdef RTEMS_SMP
    attributes->can_get_affinity = true;
    attributes->can_set_affinity = true;
#endif
    return RTEMS_SUCCESSFUL;
  }

  attributes->can_raise = true;
  attributes->cleared_by_acknowledge = true;
#ifdef RTEMS_SMP
  attributes->can_raise_on = true;
#endif

  if (vector == BSP_VECTOR_APIC_TIMER) {
    attributes->can_enable = true;
    attributes->maybe_enable = true;
    attributes->can_disable = true;
    attributes->maybe_disable = true;
  }

  return RTEMS_SUCCESSFUL;
}

rtems_status_code bsp_interrupt_is_pending(
  rtems_vector_number vector,
  bool               *pending
)
{
  uint8_t idt_vector;

  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));
  bsp_interrupt_assert(pending != NULL);

  /*
   * The pending state is the state of the Local APIC of the executing
   * processor.  A global system interrupt without an IDT vector is not
   * pending.
   */
  idt_vector = amd64_get_idt_vector(vector);
  *pending = idt_vector != 0 && lapic_is_pending(idt_vector);
  return RTEMS_SUCCESSFUL;
}

rtems_status_code bsp_interrupt_raise(rtems_vector_number vector)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  if (amd64_is_gsi(vector)) {
    return RTEMS_UNSATISFIED;
  }

  lapic_raise_self(amd64_get_idt_vector(vector));
  return RTEMS_SUCCESSFUL;
}

rtems_status_code bsp_interrupt_clear(rtems_vector_number vector)
{
  (void) vector;

  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));
  return RTEMS_UNSATISFIED;
}

rtems_status_code bsp_interrupt_vector_is_enabled(
  rtems_vector_number vector,
  bool               *enabled
)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));
  bsp_interrupt_assert(enabled != NULL);

  if (amd64_is_gsi(vector)) {
    *enabled = amd64_gsis[vector].enabled;
  } else if (vector == BSP_VECTOR_APIC_TIMER) {
    *enabled = !lapic_timer_is_masked();
  } else {
    *enabled = true;
  }

  return RTEMS_SUCCESSFUL;
}

rtems_status_code bsp_interrupt_vector_enable(rtems_vector_number vector)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  if (amd64_is_gsi(vector)) {
    amd64_gsi_enable(vector);
    return RTEMS_SUCCESSFUL;
  }

  if (vector != BSP_VECTOR_APIC_TIMER) {
    return RTEMS_UNSATISFIED;
  }

  lapic_timer_set_masked(false);
  return RTEMS_SUCCESSFUL;
}

#ifdef RTEMS_SMP
/*
 * A global system interrupt has exactly one target processor.  The Local APIC
 * vectors belong to the processor which raises or receives them.
 */
rtems_status_code bsp_interrupt_get_affinity(
  rtems_vector_number  vector,
  Processor_mask      *affinity
)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  if (!amd64_is_gsi(vector)) {
    return RTEMS_UNSATISFIED;
  }

  _Processor_mask_From_index(affinity, amd64_gsis[vector].cpu_index);
  return RTEMS_SUCCESSFUL;
}

/* The first processor of the affinity set becomes the target processor */
rtems_status_code bsp_interrupt_set_affinity(
  rtems_vector_number   vector,
  const Processor_mask *affinity
)
{
  rtems_interrupt_lock_context lock_context;
  amd64_gsi_control           *gsi;
  uint32_t                     cpu_index;

  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  if (!amd64_is_gsi(vector)) {
    return RTEMS_UNSATISFIED;
  }

  cpu_index = 0;

  while (!_Processor_mask_Is_set(affinity, cpu_index)) {
    ++cpu_index;
  }

  gsi = &amd64_gsis[vector];
  rtems_interrupt_lock_acquire(&amd64_interrupt_lock, &lock_context);
  gsi->cpu_index = cpu_index;
  ioapic_set_destination(
    gsi->ioapic,
    gsi->pin,
    lapic_get_processor_id(cpu_index)
  );
  rtems_interrupt_lock_release(&amd64_interrupt_lock, &lock_context);
  return RTEMS_SUCCESSFUL;
}

rtems_status_code bsp_interrupt_raise_on(
  rtems_vector_number vector,
  uint32_t            cpu_index
)
{
  bsp_interrupt_assert(bsp_interrupt_is_valid_vector(vector));

  if (amd64_is_gsi(vector)) {
    return RTEMS_UNSATISFIED;
  }

  lapic_send_ipi(cpu_index, amd64_get_idt_vector(vector));
  return RTEMS_SUCCESSFUL;
}
#endif
