/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup RTEMSBSPsX8664AMD64
 *
 * @brief APIC implementation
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

#include <acpi/acpi.h>
#include <apic.h>
#include <assert.h>
#include <bsp.h>
#include <clock.h>
#include <dev/irq/x86-ioapic.h>
#include <errno.h>
#include <inttypes.h>
#include <pic.h>
#include <rtems/bspIo.h>
#include <rtems/score/idt.h>

extern void apic_spurious_handler(void);

volatile uint32_t* bsp_lapic_base;

/* Maximum count of I/O APICs */
#define AMD64_IOAPIC_COUNT_MAX 16

static struct {
  ioapic_t ioapic;
  uint32_t gsi_base;
} ioapics[AMD64_IOAPIC_COUNT_MAX];

static struct ioapic ioapic_storage[AMD64_IOAPIC_COUNT_MAX];

/* The pin states are indexed by the global system interrupt */
static struct ioapic_intsrc ioapic_pins[AMD64_INTERRUPT_GSI_COUNT];
static uint8_t ioapic_count = 0;

#ifdef RTEMS_SMP
/* Maps the processor index to the Local APIC ID */
uint8_t bsp_lapic_to_cpu_map[xAPIC_MAX_APIC_ID + 1];
static uint8_t cpu_to_lapic_map[xAPIC_MAX_APIC_ID + 1];
static uint32_t lapic_count = 0;
#endif

/**
 * @brief Returns wheather the system contains a local APIC or not.
 *
 * When the CPUID instruction is executed with a source operand of 1 in the EAX
 * register, bit 9 of the CPUID feature flags returned in the EDX register
 * indicates the presence (set) or absence (clear) of a local APIC.
 *
 * @return true if CPUID reports the presence of a local APIC.
 */
static bool has_lapic_support(void)
{
  uint32_t eax, ebx, ecx, edx;
  cpuid(1, &eax, &ebx, &ecx, &edx);
  return (edx >> 9) & 1;
}

/**
 * @brief Find the I/O APIC and pin for the given global interrupt number.
 *
 * Searches the list of discovered I/O APICs for the one that handles the
 * specified global interrupt and returns the corresponding `ioapic_t` and
 * pin index.
 *
 * @param intr Global interrupt number (GSI).
 * @param[out] ioapic Pointer to place the found `ioapic_t`.
 * @param[out] pin Pointer to place the pin index within the I/O APIC.
 *
 * @return 0 on success, `ENOENT` if no matching I/O APIC was found.
 */
static int madt_find_interrupt(uint32_t intr, ioapic_t *ioapic, uint8_t *pin)
{
  for (int i = 0; i < ioapic_count; i++) {
    uint32_t base = ioapics[i].gsi_base;

    if (ioapics[i].ioapic == NULL || intr < base ||
        intr - base >= ioapics[i].ioapic->numpins)
      continue;

    *ioapic = ioapics[i].ioapic;
    *pin = (uint8_t) (intr - base);
    return 0;
  }

  return ENOENT;
}

/**
 * @brief Parse an ACPI MADT interrupt override entry.
 *
 * Applies polarity/trigger and remapping information carried in an
 * `ACPI_MADT_INTERRUPT_OVERRIDE` entry to the corresponding I/O APIC
 * pin configuration.
 *
 * @param entry The MADT interrupt override entry to parse.
 */
static void madt_parse_interrupt_override(ACPI_MADT_INTERRUPT_OVERRIDE *entry)
{
  bool is_active_high, is_edge_triggered;
  ioapic_t override_ioapic, current_ioapic;
  uint8_t override_pin, current_pin;

  DBG_PRINTF("APIC: override: SourceIrq=%d GlobalIrq=%d IntiFlags=0x%04x\n",
             entry->SourceIrq, entry->GlobalIrq, entry->IntiFlags);

  if (entry->SourceIrq >= IOAPIC_ISA_INTS) {
    DBG_PRINTF("APIC: override: SourceIrq=%d >= IOAPIC_ISA_INTS=%d, skipping\n",
           entry->SourceIrq, IOAPIC_ISA_INTS);
    return;
  }

  if (madt_find_interrupt(entry->GlobalIrq, &current_ioapic, &current_pin) != 0) {
    DBG_PRINTF("APIC: override: madt_find_interrupt failed for GlobalIrq=%d\n",
           entry->GlobalIrq);
    return;
  }

  switch (entry->IntiFlags & ACPI_MADT_POLARITY_MASK) {
    case ACPI_MADT_POLARITY_ACTIVE_HIGH:
      is_active_high = true;
      break;
    case ACPI_MADT_POLARITY_ACTIVE_LOW:
      is_active_high = false;
      break;
    case ACPI_MADT_POLARITY_CONFORMS:
      is_active_high = true;
      break;
    default:
      DBG_PRINTF("APIC: override: unknown polarity bits=0x%x for IRQ %d, skipping\n",
             entry->IntiFlags & ACPI_MADT_POLARITY_MASK, entry->SourceIrq);
      return;
  }

  switch (entry->IntiFlags & ACPI_MADT_TRIGGER_MASK) {
    case ACPI_MADT_TRIGGER_EDGE:
      is_edge_triggered = true;
      break;
    case ACPI_MADT_TRIGGER_LEVEL:
      is_edge_triggered = false;
      break;
    case ACPI_MADT_TRIGGER_CONFORMS:
      is_edge_triggered = true;
      break;
    default:
      DBG_PRINTF("APIC: override: unknown trigger bits=0x%x for IRQ %d, skipping\n",
             entry->IntiFlags & ACPI_MADT_TRIGGER_MASK, entry->SourceIrq);
      return;
  }

  if (entry->SourceIrq != entry->GlobalIrq) {
    if (ioapic_remap_irq(current_ioapic, current_pin, entry->SourceIrq) == 0) {
      DBG_PRINTF("APIC: IRQ override src=%u -> global=%u (ioapic=%u pin=%u)\n",
                 entry->SourceIrq,
                 entry->GlobalIrq,
                 current_ioapic,
                 current_pin);
    } else {
      DBG_PRINTF("APIC: IRQ remap failed: src=%u global=%u\n",
                 entry->SourceIrq,
                 entry->GlobalIrq);
      return;
    }

    if (madt_find_interrupt(entry->SourceIrq, &override_ioapic, &override_pin) == 0) {
      int irq = ioapic_get_irq(override_ioapic, override_pin);
      if (irq == entry->SourceIrq) {
        ioapic_disable_vector(override_ioapic, override_pin);
      }
    } else {
      DBG_PRINTF("APIC: override: no IOAPIC found for SourceIrq=%d\n",
             entry->SourceIrq);
    }
  } else {
    DBG_PRINTF("APIC: override: SourceIrq==GlobalIrq=%d, no remap needed\n",
           entry->SourceIrq);
  }

  ioapic_set_polarity(current_ioapic, current_pin, is_active_high);
  ioapic_set_triggermode(current_ioapic, current_pin, is_edge_triggered);
}

/**
 * @brief Dispatch handler for MADT interrupt source subtables.
 *
 * Called for each subtable found while walking the MADT; this function
 * dispatches to specific parsers based on the subtable type.
 *
 * @param entry MADT subtable header.
 */
static void madt_parse_interrupt_sources(ACPI_SUBTABLE_HEADER *entry)
{
  switch (entry->Type) {
    case ACPI_MADT_TYPE_INTERRUPT_OVERRIDE:
      madt_parse_interrupt_override((ACPI_MADT_INTERRUPT_OVERRIDE*) entry);
      break;
    default:
      break;
  }
}

/**
 * @brief Passed to acpi_walk_subtables to parse information from MADT entries
 *
 * @param entry An entry of the table passed to acpi_walk_subtables
 */
static void madt_subtables_handler(ACPI_SUBTABLE_HEADER* entry)
{
  switch (entry->Type) {
#ifdef RTEMS_SMP
    case ACPI_MADT_TYPE_LOCAL_APIC:
      ACPI_MADT_LOCAL_APIC* lapic_entry = (ACPI_MADT_LOCAL_APIC*) entry;

      if (lapic_count >= xAPIC_MAX_APIC_ID + 1 ||
          lapic_get_id() == lapic_entry->Id ||
          (lapic_entry->LapicFlags & ACPI_MADT_ENABLED) == 0) {
        break;
      }

      bsp_lapic_to_cpu_map[lapic_entry->Id] = (uint8_t) lapic_count;
      cpu_to_lapic_map[lapic_count++] = lapic_entry->Id;
      break;
#endif
    case ACPI_MADT_TYPE_LOCAL_APIC_OVERRIDE:
      ACPI_MADT_LOCAL_APIC_OVERRIDE* lapic_override =
                                        (ACPI_MADT_LOCAL_APIC_OVERRIDE*) entry;
      bsp_lapic_base = (uint32_t*) lapic_override->Address;
      break;
    case ACPI_MADT_TYPE_IO_APIC: {
      ACPI_MADT_IO_APIC* ioapic_entry = (ACPI_MADT_IO_APIC*) entry;
      uint32_t gsi_base = ioapic_entry->GlobalIrqBase;
      uint32_t pin_capacity = 0;
      struct ioapic_intsrc *pins = NULL;

      if (ioapic_count >= AMD64_IOAPIC_COUNT_MAX) {
        printk("APIC: ignore I/O APIC %u\n", ioapic_entry->Id);
        break;
      }

      if (gsi_base < AMD64_INTERRUPT_GSI_COUNT) {
        pin_capacity = AMD64_INTERRUPT_GSI_COUNT - gsi_base;
        pins = &ioapic_pins[gsi_base];
      }

      ioapic_t ioapic = ioapic_create(
        &ioapic_storage[ioapic_count],
        pins,
        pin_capacity,
        ioapic_entry->Address,
        lapic_get_id(),
        ioapic_entry->Id,
        gsi_base
      );
      if (ioapic == NULL) {
        break;
      }
      ioapics[ioapic_count].ioapic = ioapic;
      ioapics[ioapic_count].gsi_base = ioapic_entry->GlobalIrqBase;
      ioapic_count++;

      if (
        (uint64_t) ioapic_entry->GlobalIrqBase + ioapic->numintr >
          AMD64_INTERRUPT_GSI_COUNT
      ) {
        printk(
          "APIC: ignore the interrupts from %" PRIu32 " of I/O APIC %u\n",
          ioapic_entry->GlobalIrqBase < AMD64_INTERRUPT_GSI_COUNT ?
            (uint32_t) AMD64_INTERRUPT_GSI_COUNT :
            ioapic_entry->GlobalIrqBase,
          ioapic_entry->Id
        );
      }

      break;
    }
    default:
      break;
  }
}

/**
 * @brief Retrieve the MADT and parse the values we need.
 *
 * @return true if successful.
 */
static bool parse_madt(void)
{
  ACPI_STATUS status;
  ACPI_TABLE_MADT* madt;

  status = AcpiGetTable(ACPI_SIG_MADT, 1, (ACPI_TABLE_HEADER**) &madt);
  if (status != (AE_OK)) {
    return false;
  }

  bsp_lapic_base = (uint32_t*) ((uintptr_t) madt->Address);

#ifdef RTEMS_SMP
  /* Ensure the boot processor is cpu index 0 */
  uint8_t lapic_id = lapic_get_id();
  bsp_lapic_to_cpu_map[lapic_id] = (uint8_t) lapic_count;
  cpu_to_lapic_map[lapic_count++] = lapic_id;
#endif

  acpi_walk_subtables(
    (ACPI_TABLE_HEADER*) madt,
    sizeof(ACPI_TABLE_MADT),
    madt_subtables_handler
  );

  acpi_walk_subtables(
    (ACPI_TABLE_HEADER*) madt,
    sizeof(ACPI_TABLE_MADT),
    madt_parse_interrupt_sources
  );

  return true;
}

/**
 * @brief Calculates the amount of LAPIC timer ticks per second using the PIT.
 *
 * The time stamp counter is calibrated in the same PIT window, because it runs
 * over the same delay and a second window would only cost boot time.
 *
 * @return The amount of ticks per second calculated.
 */
static uint32_t lapic_timer_calc_ticks_per_sec(void)
{
  /* Configure LAPIC timer in one-shot mode to prepare for calibration */
  bsp_lapic_base[LAPIC_REGISTER_LVT_TIMER] = AMD64_IDT_VECTOR_APIC_TIMER;
  bsp_lapic_base[LAPIC_REGISTER_TIMER_DIV] = LAPIC_TIMER_SELECT_DIVIDER;

  uint8_t chan2_value;
  PIT_CHAN2_ENABLE(chan2_value);

  /*
   * Make sure interrupts are disabled while we calibrate for 2 reasons:
   *   - Writing values to the PIT should be atomic (for now, this is okay
   *     because we're the only ones ever touching the PIT ports, but an
   *     interrupt resetting the PIT could mess calibration up).
   *   - We need to make sure that no interrupts throw our synchronization of
   *     the LAPIC timer off.
   */
  rtems_interrupt_level level;
  rtems_interrupt_local_disable(level);

  uint32_t pit_ticks = PIT_CALIBRATE_TICKS;
  PIT_CHAN2_WRITE_TICKS(pit_ticks);

  /* Start LAPIC timer's countdown */
  const uint32_t lapic_calibrate_init_count = 0xffffffff;

  PIT_CHAN2_START_DELAY(chan2_value);
  bsp_lapic_base[LAPIC_REGISTER_TIMER_INITCNT] = lapic_calibrate_init_count;

  PIT_CHAN2_WAIT_DELAY(pit_ticks);
  uint32_t lapic_currcnt = bsp_lapic_base[LAPIC_REGISTER_TIMER_CURRCNT];

  DBG_PRINTF("PIT stopped at 0x%" PRIx32 "\n", pit_ticks);

  /* Stop APIC timer to calculate ticks to time ratio */
  bsp_lapic_base[LAPIC_REGISTER_LVT_TIMER] = LAPIC_LVT_MASK;

  /* Get counts passed since we started counting */
  uint32_t lapic_ticks_per_sec = lapic_calibrate_init_count - lapic_currcnt;

  DBG_PRINTF(
    "APIC ticks passed in 1/%d of a second: 0x%" PRIx32 "\n",
    PIT_CALIBRATE_DIVIDER,
    lapic_ticks_per_sec
  );

  /* We ran the PIT for a fraction of a second */
  lapic_ticks_per_sec = lapic_ticks_per_sec * PIT_CALIBRATE_DIVIDER;

  /* Restore interrupts now that calibration is complete */
  rtems_interrupt_local_enable(level);

  /* Confirm that the APIC timer never hit 0 and IRQ'd during calibration */
  assert(lapic_ticks_per_sec != 0 &&
         lapic_ticks_per_sec != lapic_calibrate_init_count);

  DBG_PRINTF(
    "CPU frequency: 0x%" PRIu64 "\nAPIC ticks/sec: 0x%" PRIu32 "\n",
    /* Multiply to undo effects of divider */
    (uint64_t) lapic_ticks_per_sec * LAPIC_TIMER_DIVIDE_VALUE,
    lapic_ticks_per_sec
  );

  return lapic_ticks_per_sec;
}

#ifdef RTEMS_SMP
/**
 * @brief Sends an interprocessor interrupt
 *
 * @param dest_id Local APIC ID of the destination
 * @param icr_low The flags to be written to the low value of the ICR
 */
static void send_ipi(uint8_t dest_id, uint32_t icr_low)
{
  bsp_lapic_base[LAPIC_REGISTER_ICR_HIGH] =
    (bsp_lapic_base[LAPIC_REGISTER_ICR_HIGH] & LAPIC_ICR_HIGH_MASK) | (dest_id << 24);

  bsp_lapic_base[LAPIC_REGISTER_ICR_LOW] =
    (bsp_lapic_base[LAPIC_REGISTER_ICR_LOW] & LAPIC_ICR_LOW_MASK) | icr_low;
}

static void wait_ipi(void)
{
  while (bsp_lapic_base[LAPIC_REGISTER_ICR_LOW] & LAPIC_ICR_DELIV_STAT_PEND) {
    amd64_spinwait();
  }
}
#endif

bool apic_initialize(void)
{
  if (has_lapic_support() == false || parse_madt() == false) {
    return false;
  }

  /* Hardware enable the APIC just to be sure */
  uint64_t apic_base_msr = rdmsr(APIC_BASE_MSR);
  wrmsr(
    APIC_BASE_MSR,
    apic_base_msr | APIC_BASE_MSR_ENABLE,
    apic_base_msr >> 32
  );

  DBG_PRINTF("APIC is at 0x%" PRIxPTR "\n", (uintptr_t) bsp_lapic_base);
  DBG_PRINTF(
    "APIC ID at *0x%" PRIxPTR "=0x%" PRIx32 "\n",
    (uintptr_t) &bsp_lapic_base[LAPIC_REGISTER_ID],
    bsp_lapic_base[LAPIC_REGISTER_ID]
  );

  DBG_PRINTF(
    "APIC spurious vector register *0x%" PRIxPTR "=0x%" PRIx32 "\n",
    (uintptr_t) &bsp_lapic_base[LAPIC_REGISTER_SPURIOUS],
    bsp_lapic_base[LAPIC_REGISTER_SPURIOUS]
  );

  /*
   * Software enable the APIC by mapping spurious vector and setting enable bit.
   */
  uintptr_t old;
  amd64_install_raw_interrupt(
    BSP_VECTOR_SPURIOUS,
    (uintptr_t) apic_spurious_handler,
    &old
  );
  bsp_lapic_base[LAPIC_REGISTER_SPURIOUS] =
    LAPIC_SPURIOUS_ENABLE | BSP_VECTOR_SPURIOUS;

  DBG_PRINTF(
    "APIC spurious vector register *0x%" PRIxPTR "=0x%" PRIx32 "\n",
    (uintptr_t) &bsp_lapic_base[LAPIC_REGISTER_SPURIOUS],
    bsp_lapic_base[LAPIC_REGISTER_SPURIOUS]
  );

  /*
   * The PIC may send spurious IRQs even when disabled, and without remapping
   * IRQ7 would look like an exception.
   */
  pic_remap(PIC1_REMAP_DEST, PIC2_REMAP_DEST);
  pic_disable();

  for (int i = 0; i < ioapic_count; i++) {
    DBG_PRINTF("APIC: registering ioapic[%d] ptr=%p gsi_base=%u numintr=%u\n",
               i, (void*)ioapics[i].ioapic,
               (unsigned)ioapics[i].gsi_base,
               (unsigned)ioapics[i].ioapic->numintr);
    ioapic_register(ioapics[i].ioapic);
    DBG_PRINTF("APIC: ioapic[%d] registered successfully\n", i);
  }
  DBG_PRINTF("APIC: total I/O APICs registered: %u\n", (unsigned)ioapic_count);
  return true;
}

uint32_t lapic_timer_calc_ticks(uint64_t desired_freq_hz)
{
  uint32_t lapic_ticks_per_sec = 0;
  uint64_t lapic_tick_total = 0;
  for (uint32_t i = 0; i < LAPIC_TIMER_NUM_CALIBRATIONS; i++) {
    lapic_tick_total += lapic_timer_calc_ticks_per_sec();
  }
  lapic_ticks_per_sec = lapic_tick_total / LAPIC_TIMER_NUM_CALIBRATIONS;

  /*
   * The APIC timer counter is decremented at the speed of the CPU bus
   * frequency (and we use a frequency divider).
   *
   * This means:
   *   lapic_ticks_per_sec = (cpu_bus_frequency / timer_divide_value)
   *
   * Therefore:
   *   reload_value = lapic_ticks_per_sec / desired_freq_hz
   */
  return lapic_ticks_per_sec / desired_freq_hz;
}

void lapic_timer_enable(uint32_t reload_value)
{
  bsp_lapic_base[LAPIC_REGISTER_LVT_TIMER] =
    AMD64_IDT_VECTOR_APIC_TIMER | LAPIC_SELECT_TMR_PERIODIC;
  bsp_lapic_base[LAPIC_REGISTER_TIMER_DIV] = LAPIC_TIMER_SELECT_DIVIDER;
  bsp_lapic_base[LAPIC_REGISTER_TIMER_INITCNT] = reload_value;
}

void lapic_timer_set_masked(bool masked)
{
  uint32_t lvt = bsp_lapic_base[LAPIC_REGISTER_LVT_TIMER];

  if (masked) {
    lvt |= LAPIC_LVT_MASK;
  } else {
    lvt &= ~LAPIC_LVT_MASK;
  }

  bsp_lapic_base[LAPIC_REGISTER_LVT_TIMER] = lvt;
}

bool lapic_timer_is_masked(void)
{
  return (bsp_lapic_base[LAPIC_REGISTER_LVT_TIMER] & LAPIC_LVT_MASK) != 0;
}

void lapic_raise_self(uint32_t vector)
{
  bsp_lapic_base[LAPIC_REGISTER_ICR_LOW] =
    (bsp_lapic_base[LAPIC_REGISTER_ICR_LOW] & LAPIC_ICR_LOW_MASK) |
      LAPIC_ICR_DEST_SELF | LAPIC_ICR_ASSERT | vector;

  while (bsp_lapic_base[LAPIC_REGISTER_ICR_LOW] & LAPIC_ICR_DELIV_STAT_PEND) {
    amd64_spinwait();
  }
}

bool lapic_is_pending(uint32_t vector)
{
  uint32_t reg = LAPIC_REGISTER_IRR_BASE +
    (vector / 32) * LAPIC_REGISTER_IRR_STRIDE;

  return (bsp_lapic_base[reg] & (UINT32_C(1) << (vector % 32))) != 0;
}

bool apic_get_gsi_pin(uint32_t gsi, ioapic_t *ioapic, uint8_t *pin)
{
  return madt_find_interrupt(gsi, ioapic, pin) == 0;
}

uint8_t lapic_get_processor_id(uint32_t cpu_index)
{
#ifdef RTEMS_SMP
  return cpu_to_lapic_map[cpu_index];
#else
  (void) cpu_index;
  return lapic_get_id();
#endif
}

#ifdef RTEMS_SMP
uint32_t lapic_get_num_of_procesors(void)
{
  return lapic_count;
}

void lapic_send_ipi(uint32_t target_cpu_index, uint8_t isr_vector)
{
  rtems_interrupt_level level;
  uint8_t target_lapic_id = cpu_to_lapic_map[target_cpu_index];

  /*
   * An interrupt handler may send an IPI as well.  It must not write the ICR
   * between the two writes of send_ipi().
   */
  rtems_interrupt_local_disable(level);
  send_ipi(target_lapic_id, isr_vector);
  wait_ipi();
  rtems_interrupt_local_enable(level);
}

/**
 * This routine attempts to follow the algorithm described in the
 * Intel Multiprocessor Specification v1.4 in section B.4.
 */
void lapic_start_ap(uint32_t cpu_index, uint8_t page_vector)
{
  if (cpu_index >= lapic_count) {
    return;
  }

  uint8_t lapic_id = cpu_to_lapic_map[cpu_index];

  uint8_t chan2_value;
  PIT_CHAN2_ENABLE(chan2_value);
  uint32_t pit_ticks = PIT_FREQUENCY/100; /* 10 milliseconds */
  PIT_CHAN2_WRITE_TICKS(pit_ticks);

  /* INIT IPI */
  send_ipi(lapic_id, LAPIC_ICR_DELIV_INIT | LAPIC_ICR_ASSERT | LAPIC_ICR_TRIG_LEVEL);
  wait_ipi();
  /* Deassert INIT IPI */
  send_ipi(lapic_id, LAPIC_ICR_DELIV_INIT  | LAPIC_ICR_TRIG_LEVEL);
  /* Wait 10ms */
  PIT_CHAN2_START_DELAY(chan2_value);
  PIT_CHAN2_WAIT_DELAY(pit_ticks);

  pit_ticks = PIT_FREQUENCY/5000; /* 200 microseconds */
  PIT_CHAN2_WRITE_TICKS(pit_ticks);

  /* STARTUP IPI */
  send_ipi(lapic_id, LAPIC_ICR_DELIV_START | page_vector);
  wait_ipi();
  /* Wait 200us */
  PIT_CHAN2_START_DELAY(chan2_value);
  PIT_CHAN2_WAIT_DELAY(pit_ticks);
  /**
   * It is possible that the first STARTUP IPI sent is ignored
   * so we send it twice.
   */
  send_ipi(lapic_id, LAPIC_ICR_DELIV_START | page_vector);
}
#endif
