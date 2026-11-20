/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup RTEMSImplMemory
 *
 * @brief This source file contains the implementation of the section
 *   memory API
 */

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

#include <rtems/memory.h>
#include <rtems/memorybsp.h>

static rtems_memory_address_in_section_type in_section_type;

uintptr_t rtems_memory_base_section_start(rtems_memory_section section) {
  return _BSP_memory_section_start(section);
}

uintptr_t rtems_memory_base_section_end(rtems_memory_section section) {
  return _BSP_memory_section_end(section);
}

size_t rtems_memory_base_section_size(rtems_memory_section section) {
  return _BSP_memory_section_end(section) - _BSP_memory_section_start(section);
}

bool rtems_memory_base_address_in(rtems_memory_section section,
                                  uintptr_t addr) {
  return _BSP_memory_address_in(section, addr);
}

bool rtems_memory_base_address_in_type(rtems_memory_section_type section_type,
                                       uintptr_t addr) {
  return _BSP_memory_address_in_type(section_type, addr);
}

bool rtems_memory_address_in_type(rtems_memory_section_type section_type,
                                  uintptr_t addr) {
  if (rtems_memory_base_address_in_type(section_type, addr)) {
    return true;
  }
  if (in_section_type) {
    return in_section_type(section_type, addr);
  }
  return false;
}

rtems_memory_address_in_section_type rtems_memory_register_in_type_handler(
    rtems_memory_address_in_section_type handler) {
  rtems_memory_address_in_section_type cur_handler = in_section_type;
  in_section_type = handler;
  return cur_handler;
}
