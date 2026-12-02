/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup DevIRQX86IOAPIC
 *
 * @brief I/O APIC definitions and declarations for x86 platforms.
 *
 * This header defines IOAPIC registers, masks and the interface used by the
 * I/O APIC implementation in bsps/shared/dev/irq/x86-ioapic.c.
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

#ifndef BSPS_INCLUDE_DEV_IRQ_X86_IOAPIC_H
#define BSPS_INCLUDE_DEV_IRQ_X86_IOAPIC_H

#include <stdint.h>
#include <stdbool.h>
#include <rtems/thread.h>
#include <bsp/irq.h>

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @defgroup DevIRQX86IOAPIC x86 I/O APIC Support
 *
 * @ingroup RTEMSImplClassicIntr
 *
 * @brief This group contains the Interrupt Manager implementation parts
 *   specific to the x86 I/O APIC.
 *
 * @{
 */

#define IOAPIC_OFFSET(val)   ((val) >> 2)

#define IOAPIC_IOREGSEL      IOAPIC_OFFSET(0x00)
#define IOAPIC_IOWIN         IOAPIC_OFFSET(0x10)

#define IOAPIC_ID            0x00
#define IOAPIC_VER           0x01
#define IOAPIC_ARB           0x02
#define IOAPIC_REDTBL        0x10
#define IOAPIC_REDTBL0       IOAPIC_REDTBL
#define IOAPIC_REDTBL1       (IOAPIC_REDTBL + 0x02)
#define IOAPIC_REDTBL2       (IOAPIC_REDTBL + 0x04)
#define IOAPIC_REDTBL3       (IOAPIC_REDTBL + 0x06)
#define IOAPIC_REDTBL4       (IOAPIC_REDTBL + 0x08)
#define IOAPIC_REDTBL5       (IOAPIC_REDTBL + 0x0a)
#define IOAPIC_REDTBL6       (IOAPIC_REDTBL + 0x0c)
#define IOAPIC_REDTBL7       (IOAPIC_REDTBL + 0x0e)
#define IOAPIC_REDTBL8       (IOAPIC_REDTBL + 0x10)
#define IOAPIC_REDTBL9       (IOAPIC_REDTBL + 0x12)
#define IOAPIC_REDTBL10      (IOAPIC_REDTBL + 0x14)
#define IOAPIC_REDTBL11      (IOAPIC_REDTBL + 0x16)
#define IOAPIC_REDTBL12      (IOAPIC_REDTBL + 0x18)
#define IOAPIC_REDTBL13      (IOAPIC_REDTBL + 0x1a)
#define IOAPIC_REDTBL14      (IOAPIC_REDTBL + 0x1c)
#define IOAPIC_REDTBL15      (IOAPIC_REDTBL + 0x1e)
#define IOAPIC_REDTBL16      (IOAPIC_REDTBL + 0x20)
#define IOAPIC_REDTBL17      (IOAPIC_REDTBL + 0x22)
#define IOAPIC_REDTBL18      (IOAPIC_REDTBL + 0x24)
#define IOAPIC_REDTBL19      (IOAPIC_REDTBL + 0x26)
#define IOAPIC_REDTBL20      (IOAPIC_REDTBL + 0x28)
#define IOAPIC_REDTBL21      (IOAPIC_REDTBL + 0x2a)
#define IOAPIC_REDTBL22      (IOAPIC_REDTBL + 0x2c)
#define IOAPIC_REDTBL23      (IOAPIC_REDTBL + 0x2e)

#define IOAPIC_VER_VERSION   0x000000ff
#define IOAPIC_VER_MAXREDIR  0x00ff0000
#define IOAPIC_VER_SHIFT     16

#define IOAPIC_ISA_INTS      16
#define IOAPIC_MAX_IOAPICS   0xff

#define IOAPIC_REDTBL_LO(i)  (IOAPIC_REDTBL + ((i) * 2))
#define IOAPIC_REDTBL_HI(i)  (IOAPIC_REDTBL_LO(i) + 1)

/* Destination */
#define IOAPIC_REDTBL_DEST          0xff000000

/* Reserved */
#define IOAPIC_REDTBL_RESV          0x00fe0000

/* Interrupt Mask */
#define IOAPIC_REDTBL_INTMASK       0x00010000
#define IOAPIC_REDTBL_INTMCLR       0x00000000
#define IOAPIC_REDTBL_INTMSET       0x00010000

/* Trigger Mode */
#define IOAPIC_REDTBL_TRGRMOD       0x00008000
#define IOAPIC_REDTBL_TRGREDG       0x00000000
#define IOAPIC_REDTBL_TRGRLVL       0x00008000

/* Remote IRR */
#define IOAPIC_REDTBL_REM_IRR       0x00004000

/* Interrupt Polarity */
#define IOAPIC_REDTBL_INTPOL        0x00002000
#define IOAPIC_REDTBL_INTAHI        0x00000000
#define IOAPIC_REDTBL_INTALO        0x00002000

/* Delivery Status */
#define IOAPIC_REDTBL_DELIVS        0x00001000

/* Destination Mode */
#define IOAPIC_REDTBL_DESTMOD       0x00000800
#define IOAPIC_REDTBL_DESTPHY       0x00000000
#define IOAPIC_REDTBL_DESTLOG       0x00000800

/* Delivery Mode */
#define IOAPIC_REDTBL_DELMOD        0x00000700
#define IOAPIC_REDTBL_DELFIXED      0x00000000
#define IOAPIC_REDTBL_DELLOPRI      0x00000100
#define IOAPIC_REDTBL_DELSMI        0x00000200
#define IOAPIC_REDTBL_DELRSV1       0x00000300
#define IOAPIC_REDTBL_DELNMI        0x00000400
#define IOAPIC_REDTBL_DELINIT       0x00000500
#define IOAPIC_REDTBL_DELRSV2       0x00000600
#define IOAPIC_REDTBL_DELEXINT      0x00000700

/* Interrupt Vector Field */
#define IOAPIC_REDTBL_VECTOR        0x000000ff

#define APIC_ID_SHIFT 24

typedef struct ioapic *ioapic_t;

struct ioapic_intsrc {
    uint32_t irq;
    uint8_t vector;
    uint8_t intpin;
    uint8_t cpu;
    bool active_high;
    bool edge_triggered;
    bool masked;
    bool disabled;
};

struct ioapic {
    volatile uint32_t *base_addr;
    rtems_interrupt_lock lock;
    uint8_t apic_id;
    uint32_t intbase;
    uint8_t numintr;
    bool haseoi;
    uint32_t numpins;
    struct ioapic_intsrc *io_pins;
};

/**
 * @brief Creates the I/O APIC in the storage of the caller and masks all its
 *   pins.
 *
 * The I/O APIC keeps a state for its first pins up to the pin capacity.  The
 * other pins stay masked.
 *
 * @param ioapic is the storage of the I/O APIC.
 *
 * @param pins is the storage of the pin states.
 *
 * @param pin_capacity is the count of pin states which fit into the storage.
 *
 * @param addr is the physical address of the I/O APIC registers.
 *
 * @param cpu_id is the Local APIC ID of the target processor.
 *
 * @param apic_id is the I/O APIC ID.
 *
 * @param intbase is the first global system interrupt of the I/O APIC.
 *
 * @return Returns the I/O APIC, or NULL if the I/O APIC does not respond.
 */
ioapic_t ioapic_create(struct ioapic *ioapic, struct ioapic_intsrc *pins,
                       uint32_t pin_capacity, uint32_t addr, uint8_t cpu_id,
                       uint8_t apic_id, uint32_t intbase);

void ioapic_register(ioapic_t ioapic);

int ioapic_remap_irq(ioapic_t ioapic, uint8_t intpin, uint32_t irq);

int ioapic_get_irq(ioapic_t ioapic, uint8_t intpin);

int ioapic_disable_vector(ioapic_t ioapic, uint8_t intpin);

int ioapic_set_triggermode(ioapic_t ioapic, uint8_t intpin, bool edge_triggered);

int ioapic_set_polarity(ioapic_t ioapic, uint8_t intpin, bool active_high);

/**
 * @brief Checks if the pin is disabled.
 *
 * An interrupt source override disables the pin of the ISA interrupt which it
 * moves to another pin.
 *
 * @param ioapic is the I/O APIC.
 *
 * @param intpin is the pin.  It shall be less than the pin count.
 *
 * @return Returns true, if the pin is disabled, otherwise false.
 */
bool ioapic_is_disabled(ioapic_t ioapic, uint8_t intpin);

/**
 * @brief Checks if the pin is edge triggered.
 *
 * @param ioapic is the I/O APIC.
 *
 * @param intpin is the pin.  It shall be less than the pin count.
 *
 * @return Returns true, if the pin is edge triggered, otherwise false.
 */
bool ioapic_is_edge_triggered(ioapic_t ioapic, uint8_t intpin);

/**
 * @brief Checks if the pin is active high.
 *
 * @param ioapic is the I/O APIC.
 *
 * @param intpin is the pin.  It shall be less than the pin count.
 *
 * @return Returns true, if the pin is active high, otherwise false.
 */
bool ioapic_is_active_high(ioapic_t ioapic, uint8_t intpin);

/**
 * @brief Sets the vector of the pin and writes its redirection entry.
 *
 * The mask state of the pin stays as it is.
 *
 * @param ioapic is the I/O APIC.
 *
 * @param intpin is the pin.  It shall be less than the pin count.
 *
 * @param vector is the IDT vector.
 */
void ioapic_set_vector(ioapic_t ioapic, uint8_t intpin, uint8_t vector);

/**
 * @brief Sets the destination of the pin.
 *
 * The call writes only the destination of the redirection entry.  The mask
 * state of the pin stays as it is.
 *
 * @param ioapic is the I/O APIC.
 *
 * @param intpin is the pin.  It shall be less than the pin count.
 *
 * @param apic_id is the Local APIC ID of the target processor.
 */
void ioapic_set_destination(ioapic_t ioapic, uint8_t intpin, uint8_t apic_id);

/**
 * @brief Masks or unmasks the pin.
 *
 * @param ioapic is the I/O APIC.
 *
 * @param intpin is the pin.  It shall be less than the pin count.
 *
 * @param masked is true, if the pin shall be masked, otherwise false.
 */
void ioapic_set_masked(ioapic_t ioapic, uint8_t intpin, bool masked);

/** @} */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* BSPS_INCLUDE_DEV_IRQ_X86_IOAPIC_H */
