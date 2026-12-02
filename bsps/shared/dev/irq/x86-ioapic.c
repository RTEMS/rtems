/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup DevIRQX86IOAPIC
 *
 * @brief I/O APIC implementation shared by x86 BSPs.
 *
 * This file implements the IOAPIC helper functions used to create, register
 * and configure I/O APICs for x86-based BSPs.
 */

/*
 * Copyright (C) 2026 Mohammed Anees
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

#include <dev/irq/x86-ioapic.h>
#include <rtems.h>
#include <rtems/score/cpu.h>

static uint32_t ioapic_read(volatile uint32_t *ioapic_base, uint32_t reg)
{
    ioapic_base[IOAPIC_IOREGSEL] = reg;
    return ioapic_base[IOAPIC_IOWIN];
}

static void ioapic_write(volatile uint32_t *ioapic_base, uint32_t reg, uint32_t value)
{
    ioapic_base[IOAPIC_IOREGSEL] = reg;
    ioapic_base[IOAPIC_IOWIN] = value;
}

ioapic_t ioapic_create(struct ioapic *ioapic, struct ioapic_intsrc *pins,
                       uint32_t pin_capacity, uint32_t addr, uint8_t cpu_id,
                       uint8_t apic_id, uint32_t intbase)
{
    struct ioapic_intsrc *intpin;
    uint32_t value;
    uint32_t i, numintr;

    value = ioapic_read((volatile uint32_t *)(uintptr_t)addr, IOAPIC_VER);

    if (value == 0xFFFFFFFF) {
        return NULL;
    }

    numintr = ((value & IOAPIC_VER_MAXREDIR) >> IOAPIC_VER_SHIFT) + 1;
    ioapic->base_addr = (volatile uint32_t *)(uintptr_t)addr;
    ioapic->apic_id = apic_id;
    ioapic->intbase = intbase;
    ioapic->numintr = numintr;
    ioapic->haseoi = (value & IOAPIC_VER_VERSION) >= 0x20;
    ioapic->numpins = numintr < pin_capacity ? numintr : pin_capacity;
    ioapic->io_pins = pins;

    for (i = 0; i < numintr; i++) {
        value = ioapic_read(ioapic->base_addr, IOAPIC_REDTBL_LO(i));
        ioapic_write(ioapic->base_addr, IOAPIC_REDTBL_LO(i),
                     value | IOAPIC_REDTBL_INTMSET);
    }

    for (intpin = ioapic->io_pins, i = 0; i < ioapic->numpins; intpin++, i++) {
        intpin->intpin = i;
        intpin->irq = intbase + i;
        intpin->cpu = cpu_id;
        intpin->masked = true;

        if (intpin->irq < IOAPIC_ISA_INTS) {
            intpin->active_high = true;
            intpin->edge_triggered = true;
        } else {
            intpin->active_high = false;
            intpin->edge_triggered = false;
        }
    }

    rtems_interrupt_lock_initialize(&ioapic->lock, "IOAPIC");
    return ioapic;
}

static uint32_t ioapic_get_entry_low(const struct ioapic_intsrc *intpin)
{
    uint32_t low;

    low = IOAPIC_REDTBL_DESTPHY | IOAPIC_REDTBL_DELFIXED | intpin->vector;

    if (intpin->edge_triggered)
        low |= IOAPIC_REDTBL_TRGREDG;
    else
        low |= IOAPIC_REDTBL_TRGRLVL;

    if (intpin->active_high)
        low |= IOAPIC_REDTBL_INTAHI;
    else
        low |= IOAPIC_REDTBL_INTALO;

    if (intpin->masked)
        low |= IOAPIC_REDTBL_INTMSET;

    return low;
}

/* The caller owns the lock of the I/O APIC */
static void ioapic_write_entry(ioapic_t ioapic,
                               const struct ioapic_intsrc *intpin)
{
    ioapic_write(ioapic->base_addr, IOAPIC_REDTBL_HI(intpin->intpin),
                 (uint32_t)intpin->cpu << APIC_ID_SHIFT);
    ioapic_write(ioapic->base_addr, IOAPIC_REDTBL_LO(intpin->intpin),
                 ioapic_get_entry_low(intpin));
}

void ioapic_register(ioapic_t ioapic)
{
    struct ioapic_intsrc *intpin;
    uint32_t low;
    uint32_t i;

    if (ioapic == NULL)
        return;

    rtems_interrupt_lock_context lock_context;
    rtems_interrupt_lock_acquire(&ioapic->lock, &lock_context);
    for (intpin = ioapic->io_pins, i = 0; i < ioapic->numpins; intpin++, i++) {
        /*
         * Skip disabled pins and pins with no vector assigned.
         * Ensure they are masked in hardware.
         */
        if (intpin->disabled || intpin->vector == 0) {
            low = ioapic_read(ioapic->base_addr, IOAPIC_REDTBL_LO(intpin->intpin));
            if ((low & IOAPIC_REDTBL_INTMASK) == IOAPIC_REDTBL_INTMCLR)
                ioapic_write(ioapic->base_addr, IOAPIC_REDTBL_LO(intpin->intpin),
                             low | IOAPIC_REDTBL_INTMSET);
            continue;
        }

        ioapic_write_entry(ioapic, intpin);
    }
    rtems_interrupt_lock_release(&ioapic->lock, &lock_context);
}

int ioapic_remap_irq(ioapic_t ioapic, uint8_t intpin, uint32_t irq)
{
    if (intpin >= ioapic->numpins) {
        return -1;
    }
    ioapic->io_pins[intpin].irq = irq;
    return 0;
}

int ioapic_get_irq(ioapic_t ioapic, uint8_t intpin)
{
    if (intpin >= ioapic->numpins) {
        return -1;
    }
    return ioapic->io_pins[intpin].irq;
}

int ioapic_disable_vector(ioapic_t ioapic, uint8_t intpin)
{
    if (intpin >= ioapic->numpins) {
        return -1;
    }
    ioapic->io_pins[intpin].disabled = true;
    return 0;
}

/* Writes the entry of a pin with a vector, the caller owns the lock */
static void ioapic_update_entry(ioapic_t ioapic, uint8_t intpin)
{
    struct ioapic_intsrc *pin;

    pin = &ioapic->io_pins[intpin];

    if (pin->vector != 0) {
        ioapic_write_entry(ioapic, pin);
    }
}

int ioapic_set_triggermode(ioapic_t ioapic, uint8_t intpin, bool edge_triggered)
{
    rtems_interrupt_lock_context lock_context;

    if (intpin >= ioapic->numpins) {
        return -1;
    }
    rtems_interrupt_lock_acquire(&ioapic->lock, &lock_context);
    ioapic->io_pins[intpin].edge_triggered = edge_triggered;
    ioapic_update_entry(ioapic, intpin);
    rtems_interrupt_lock_release(&ioapic->lock, &lock_context);
    return 0;
}

int ioapic_set_polarity(ioapic_t ioapic, uint8_t intpin, bool active_high)
{
    rtems_interrupt_lock_context lock_context;

    if (intpin >= ioapic->numpins) {
        return -1;
    }
    rtems_interrupt_lock_acquire(&ioapic->lock, &lock_context);
    ioapic->io_pins[intpin].active_high = active_high;
    ioapic_update_entry(ioapic, intpin);
    rtems_interrupt_lock_release(&ioapic->lock, &lock_context);
    return 0;
}

bool ioapic_is_disabled(ioapic_t ioapic, uint8_t intpin)
{
    return ioapic->io_pins[intpin].disabled;
}

bool ioapic_is_edge_triggered(ioapic_t ioapic, uint8_t intpin)
{
    return ioapic->io_pins[intpin].edge_triggered;
}

bool ioapic_is_active_high(ioapic_t ioapic, uint8_t intpin)
{
    return ioapic->io_pins[intpin].active_high;
}

void ioapic_set_vector(ioapic_t ioapic, uint8_t intpin, uint8_t vector)
{
    rtems_interrupt_lock_context lock_context;
    struct ioapic_intsrc *pin;

    pin = &ioapic->io_pins[intpin];
    rtems_interrupt_lock_acquire(&ioapic->lock, &lock_context);
    pin->vector = vector;
    ioapic_write_entry(ioapic, pin);
    rtems_interrupt_lock_release(&ioapic->lock, &lock_context);
}

void ioapic_set_destination(ioapic_t ioapic, uint8_t intpin, uint8_t apic_id)
{
    rtems_interrupt_lock_context lock_context;
    struct ioapic_intsrc *pin;

    pin = &ioapic->io_pins[intpin];
    rtems_interrupt_lock_acquire(&ioapic->lock, &lock_context);
    pin->cpu = apic_id;

    if (pin->vector != 0) {
        ioapic_write(ioapic->base_addr, IOAPIC_REDTBL_HI(intpin),
                     (uint32_t)apic_id << APIC_ID_SHIFT);
    }

    rtems_interrupt_lock_release(&ioapic->lock, &lock_context);
}

void ioapic_set_masked(ioapic_t ioapic, uint8_t intpin, bool masked)
{
    rtems_interrupt_lock_context lock_context;
    struct ioapic_intsrc *pin;

    pin = &ioapic->io_pins[intpin];
    rtems_interrupt_lock_acquire(&ioapic->lock, &lock_context);
    pin->masked = masked;
    ioapic_write(ioapic->base_addr, IOAPIC_REDTBL_LO(intpin),
                 ioapic_get_entry_low(pin));
    rtems_interrupt_lock_release(&ioapic->lock, &lock_context);
}
