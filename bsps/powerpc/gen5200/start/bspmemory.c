/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup RTEMSImplMemory
 *
 * @brief This source file supports gen200 linkersymbols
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

#include <rtems.h>
#include <rtems/memory.h>
#include <rtems/memorybsp.h>

#include <bsp/linker-symbols-arch.h>

LINKER_SYMBOL(bsp_section_text_start);
LINKER_SYMBOL(bsp_section_text_end);
LINKER_SYMBOL(bsp_section_data_start);
LINKER_SYMBOL(bsp_section_data_end);
LINKER_SYMBOL(bsp_section_sdata_begin);
LINKER_SYMBOL(bsp_section_sdata_end);
LINKER_SYMBOL(bsp_section_rodata_start);
LINKER_SYMBOL(bsp_section_rodata_end);
LINKER_SYMBOL(bsp_section_bss_start);
LINKER_SYMBOL(bsp_section_bss_end);

uintptr_t _BSP_memory_section_start(rtems_memory_section section) {
  uintptr_t addr = 0;
  switch (section) {
  case rtems_memory_start:
    addr = 0;
    break;
  case rtems_memory_text:
    addr = (uintptr_t)bsp_section_text_start;
    break;
  case rtems_memory_data:
    addr = (uintptr_t)bsp_section_data_start;
    break;
  case rtems_memory_rodata:
    addr = (uintptr_t)bsp_section_rodata_start;
    break;
  case rtems_memory_bss:
    addr = (uintptr_t)bsp_section_bss_start;
    break;
  default:
    break;
  }
  return addr;
}

uintptr_t _BSP_memory_section_end(rtems_memory_section section) {
  uintptr_t addr = 0;
  switch (section) {
  case rtems_memory_start:
    addr = 0;
    break;
  case rtems_memory_text:
    addr = (uintptr_t)bsp_section_text_end;
    break;
  case rtems_memory_data:
    addr = (uintptr_t)bsp_section_data_end;
    break;
  case rtems_memory_rodata:
    addr = (uintptr_t)bsp_section_rodata_end;
    break;
  case rtems_memory_bss:
    addr = (uintptr_t)bsp_section_bss_end;
    break;
  default:
    break;
  }
  return addr;
}

static bool inside(uintptr_t addr, uintptr_t start, uintptr_t end) {
  if ((end - start) == 0) {
    return false;
  }
  return addr >= start && addr < end;
}

bool _BSP_memory_address_in(rtems_memory_section section, uintptr_t addr) {
  bool in = false;
  switch (section) {
  case rtems_memory_start:
    break;
  case rtems_memory_text:
    in = inside(addr, (uintptr_t)bsp_section_text_start,
                (uintptr_t)bsp_section_text_end);
    break;
  case rtems_memory_data:
    in = inside(addr, (uintptr_t)bsp_section_data_start,
                (uintptr_t)bsp_section_data_end);
    break;
  case rtems_memory_rodata:
    in = inside(addr, (uintptr_t)bsp_section_rodata_start,
                (uintptr_t)bsp_section_rodata_end);
    break;
  case rtems_memory_bss:
    in = inside(addr, (uintptr_t)bsp_section_bss_start,
                (uintptr_t)bsp_section_bss_end);
    break;
  default:
    break;
  }
  return in;
}

bool _BSP_memory_address_in_type(rtems_memory_section_type section_type,
                                 uintptr_t addr) {
  bool in = false;
  switch (section_type) {
  case rtems_memory_code_type:
    in = inside(addr, (uintptr_t)bsp_section_text_start,
                (uintptr_t)bsp_section_text_end);
    break;
  case rtems_memory_data_type:
    in = inside(addr, (uintptr_t)bsp_section_data_start,
                (uintptr_t)bsp_section_data_end) ||
         inside(addr, (uintptr_t)bsp_section_sdata_begin,
                (uintptr_t)bsp_section_sdata_end);
    break;
  case rtems_memory_const_type:
    in = inside(addr, (uintptr_t)bsp_section_rodata_start,
                (uintptr_t)bsp_section_rodata_end);
    break;
  case rtems_memory_bss_type:
    in = inside(addr, (uintptr_t)bsp_section_bss_start,
                (uintptr_t)bsp_section_bss_end);
    break;
  default:
    break;
  }
  return in;
}
