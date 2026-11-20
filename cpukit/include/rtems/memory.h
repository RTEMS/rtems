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
 * @brief This header file provides the interfaces of the section memory calls.
 */

#if !defined(_RTEMS_MEMORY_H_)
#define _RTEMS_MEMORY_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @defgroup rtems_memory RTEMS Memory Sections
 *
 * @ingroup RTEMSAPI
 *
 * The module implements call to provide memory section address ranges
 * for the base image.
 *
 * The base image is the statically linked RTEMS executable boot
 * loaders pass control to. The base image is a term used to
 * distinguish the static executable from any run time or dynamically
 * loaded code.
 *
 * The section types are:
 *  - code : executable code
 *  - data : read/write variables
 *  - const : read only data or constants
 *  - bss : uniniialised variables
 *
 * These are the types of sections RTEMS supports.
 *
 * The section name are:
 *  - start : executable code used during BSP start up
 *  - text : executable code
 *  - data : read/write variables
 *  - rodata : read only data or constants
 *  - bss : uniniialised variables
 *
 * Calls for each section of a base image are:
 *  - start : start of the section
 *  - end : end of the section
 *  - size : size of the section
 *  - in : check if an address is in the named section
 *
 * The end address is the next aligned address past the included in
 * the region, ie the size is [start, end).
 *
 * The size must be less the maximum value uintptr_t can hold.
 *
 * There are calls for each section type that checks if an address is
 * inside the specified type of section. The base image is checked and
 * if not in the base sections a registered handler is called.
 *
 * A handler can be registererd that is called to check extra regions
 * of memory.
 *
 * @{
 */

/**
 * @brief Section names used to access a specific section
 * attributes. An architecture or BSP may use different naming
 * internally and map that name to ones listed here.
 */
enum rtems_memory_section {
  rtems_memory_start,
  rtems_memory_text,
  rtems_memory_data,
  rtems_memory_rodata,
  rtems_memory_bss
};

typedef enum rtems_memory_section rtems_memory_section;

/**
 * Section types RTEMS supports A query with a section type may span a
 * number of sections all of the specified type.
 */
enum rtems_memory_section_type {
  rtems_memory_code_type,
  rtems_memory_data_type,
  rtems_memory_const_type,
  rtems_memory_bss_type
};

typedef enum rtems_memory_section_type rtems_memory_section_type;

/**
 * A callback to check if the address is in a type of section?
 */
typedef bool (*rtems_memory_address_in_section_type)(rtems_memory_section_type,
                                                     uintptr_t);

/**
 * Get the base image start address for a given section.
 *
 * @return uintptr_t The base image section start address
 */
uintptr_t rtems_memory_base_section_start(rtems_memory_section section);

/**
 * Get the base image end address for a given section.
 *
 * @return uintptr_t The base image section end address
 */
uintptr_t rtems_memory_base_section_end(rtems_memory_section section);

/**
 * Get the base image section size.
 *
 * @return uintptr_t The base image section size
 */
size_t rtems_memory_base_section_size(rtems_memory_section section);

/**
 * Is the address inside a section of the base image?
 *
 * @retval true The address is inside base image section
 */
bool rtems_memory_base_address_in(rtems_memory_section section, uintptr_t addr);

/**
 * Is the address inside a type of section in the base image? An
 * architecture or BSP may have more than one section of this type.
 *
 * @retval true The address is inside base image section type
 */
bool rtems_memory_base_address_in_type(rtems_memory_section_type section_type,
                                       uintptr_t addr);

/**
 * Is the address inside a section type?.
 *
 * @retval true The address is inside the type of section
 */
bool rtems_memory_address_in_type(rtems_memory_section_type section_type,
                                  uintptr_t addr);

/**
 * Register an in section type check handler. The current handler is
 * returned.
 */
rtems_memory_address_in_section_type rtems_memory_register_in_type_handler(
    rtems_memory_address_in_section_type handler);

/** @} */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif
