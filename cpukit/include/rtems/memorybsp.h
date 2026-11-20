/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * COPYRIGHT (c) 2026 Chris Johns <chris@contemporary.software>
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

/**
 * @file
 *
 * @ingroup rtems_memory
 *
 * @brief This header file provides the interfaces of the section memory BSP calls.
 */

#if !defined(_RTEMS_MEMORYBSP_H_)
#define _RTEMS_MEMORYBSP_H_

#include <rtems/memory.h>

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @defgroup rtems_memory RTEMS Memory Sections BSP Interface
 *
 * @ingroup RTEMSAPI
 *
 * The memory section implementation header provides BSP required interfaces.
 *
 * Return 0 if a section is not supported in an architecture or BSP. A
 * start and end of 0 makes the length 0.
 *
 * @{
 */

/**
 * BSP interface to return the start address of a section. Return 0
 * if not supported.
 */
uintptr_t _BSP_memory_section_start(rtems_memory_section section);

/**
 * BSP interface to return the end address of a section
 */
uintptr_t _BSP_memory_section_end(rtems_memory_section section);

/**
 * BSP interface to check if an address is in the section?
 */
bool _BSP_memory_address_in(rtems_memory_section section, uintptr_t addr);

/**
 * BSP interface to check if an address is in the type of section?
 */
bool _BSP_memory_address_in_type(rtems_memory_section_type section_type,
                                 uintptr_t addr);

/** @} */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif
