/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * This file contains the mandatory defines to support the irq.h and
 * irq-generic.c interfaces (initialized finally with bsp_interrupt_initialize).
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

#ifndef LIBBSP_GENERIC_AMD64_IRQ_H
#define LIBBSP_GENERIC_AMD64_IRQ_H

#ifndef ASM

#include <rtems.h>
#include <rtems/irq.h>
#include <rtems/irq-extension.h>

/*
 * The interrupt vectors 0 up to AMD64_INTERRUPT_GSI_COUNT - 1 are the global
 * system interrupts of the I/O APICs.  The block of the message signalled
 * interrupts follows.  The vectors of the Local APIC come last.
 */
#define AMD64_INTERRUPT_GSI_COUNT 128

/* First vector of the message signalled interrupts */
#define AMD64_INTERRUPT_MSI_FIRST AMD64_INTERRUPT_GSI_COUNT

/* Count of the vectors for message signalled interrupts */
#define AMD64_INTERRUPT_MSI_COUNT 96

/* First vector of the Local APIC */
#define AMD64_INTERRUPT_LAPIC_FIRST \
  ( AMD64_INTERRUPT_MSI_FIRST + AMD64_INTERRUPT_MSI_COUNT )

/* Vector of the Local APIC timer */
#define BSP_VECTOR_APIC_TIMER AMD64_INTERRUPT_LAPIC_FIRST

/* Vector of the interprocessor interrupt */
#define BSP_VECTOR_IPI ( AMD64_INTERRUPT_LAPIC_FIRST + 1 )

/* Vector of the interrupt raised by software */
#define BSP_VECTOR_SOFTWARE ( AMD64_INTERRUPT_LAPIC_FIRST + 2 )

#define BSP_INTERRUPT_VECTOR_COUNT ( AMD64_INTERRUPT_LAPIC_FIRST + 3 )

/*
 * Only the global system interrupts of an I/O APIC pin and the vectors of
 * the Local APIC are valid.
 */
#define BSP_INTERRUPT_CUSTOM_VALID_VECTOR

#endif /* !ASM */
#endif /* LIBBSP_GENERIC_RISCV_IRQ_H */
