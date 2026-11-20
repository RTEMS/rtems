/* SPDX-License-Identifier: BSD-2-Clause */

/**
 * @file
 *
 * @ingroup tests
 *
 * @brief Block device tests.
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

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <inttypes.h>
#include <stdio.h>

#include <rtems/memory.h>

#include "tmacros.h"

const char rtems_test_name[] = "MEMORY 1";

static uintptr_t start_start;
static uintptr_t start_end;
static uintptr_t start_size;
static uintptr_t text_start;
static uintptr_t text_end;
static uintptr_t text_size;
static uintptr_t data_start;
static uintptr_t data_end;
static uintptr_t data_size;
static uintptr_t rodata_start;
static uintptr_t rodata_end;
static uintptr_t rodata_size;
static uintptr_t bss_start;
static uintptr_t bss_end;
static uintptr_t bss_size;

static bool test_memory_handler(rtems_memory_section_type section_type,
                                uintptr_t addr) {
  bool r = false;
  switch (section_type) {
  case rtems_memory_code_type:
    if (addr >= text_end + 100 && addr < text_end + 200) {
      r = true;
    }
    break;
  case rtems_memory_data_type:
    if (addr >= data_end + 100 && addr < data_end + 200) {
      r = true;
    }
    break;
  case rtems_memory_const_type:
    if (addr >= rodata_end + 100 && addr < rodata_end + 200) {
      r = true;
    }
    break;
  case rtems_memory_bss_type:
    if (addr >= bss_end + 100 && addr < bss_end + 200) {
      r = true;
    }
    break;
  default:
    break;
  }
  return r;
}

static void print_addr(const char* label, uintptr_t addr) {
  printf("%-6s : 0x%0*" PRIxPTR "\n", label, 8, addr);
}

static void test_memory(void) {

  /* A fatal error is generated if no support provided by an
   * architecture */

  start_start = rtems_memory_base_section_start(rtems_memory_start);
  start_end = rtems_memory_base_section_end(rtems_memory_start);
  start_size = rtems_memory_base_section_size(rtems_memory_start);

  text_start = rtems_memory_base_section_start(rtems_memory_text);
  text_end = rtems_memory_base_section_end(rtems_memory_text);
  text_size = rtems_memory_base_section_size(rtems_memory_text);

  data_start = rtems_memory_base_section_start(rtems_memory_data);
  data_end = rtems_memory_base_section_end(rtems_memory_data);
  data_size = rtems_memory_base_section_size(rtems_memory_data);

  rodata_start = rtems_memory_base_section_start(rtems_memory_rodata);
  rodata_end = rtems_memory_base_section_end(rtems_memory_rodata);
  rodata_size = rtems_memory_base_section_size(rtems_memory_rodata);

  bss_start = rtems_memory_base_section_start(rtems_memory_bss);
  bss_end = rtems_memory_base_section_end(rtems_memory_bss);
  bss_size = rtems_memory_base_section_size(rtems_memory_bss);

  /* Dump the memory map */
  printf("\nrtems_mem_start_text:\n");
  print_addr(" begin", start_start);
  print_addr(" end", start_end);
  printf(" size  : %zu\n", start_size);
  printf("rtems_memory_text:\n");
  print_addr(" begin", text_start);
  print_addr(" end", text_end);
  printf(" size  : %zu\n", text_size);
  printf("rtems_memory_data:\n");
  print_addr(" begin", data_start);
  print_addr(" end", data_end);
  printf(" size  : %zu\n", data_size);
  printf("rtems_memory_rodata:\n");
  print_addr(" begin", rodata_start);
  print_addr(" end", rodata_end);
  printf(" size  : %zu\n", rodata_size);
  printf("rtems_memory_bss:\n");
  print_addr(" begin", bss_start);
  print_addr(" end", bss_end);
  printf(" size  : %zu\n", bss_size);

  /* Check if any regions overlap. */

  /* The end symbols addresses are an alignment unit pass valid
   * section addresses if the section is not empty. This makes a size
   * calculation easier because it is `end - start` however empty
   * sections have the same start and end address and those values are
   * shared with the start of the next section. This means a start and
   * end address of one sestion may overlap with another section. */

  if (start_size != 0) {
    start_end -= sizeof(uintptr_t);
  }
  if (text_size != 0) {
    text_end -= sizeof(uintptr_t);
  }
  if (data_size != 0) {
    data_end -= sizeof(uintptr_t);
  }
  if (rodata_size != 0) {
    rodata_end -= sizeof(uintptr_t);
  }
  if (bss_size != 0) {
    bss_end -= sizeof(uintptr_t);
  }

  if (start_size != 0) {
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_start, start_start));
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_start, start_end));
  }
  if (text_size != 0) {
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_text, text_start));
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_text, text_end));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_code_type, text_start));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_code_type, text_end));
  }
  if (data_size != 0) {
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_data, data_start));
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_data, data_end));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_data_type, data_start));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_data_type, data_end));
  }
  if (rodata_size != 0) {
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_rodata, rodata_start));
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_rodata, rodata_end));
    rtems_test_assert(rtems_memory_base_address_in_type(rtems_memory_const_type,
                                                        rodata_start));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_const_type, rodata_end));
  }
  if (bss_size != 0) {
    rtems_test_assert(
        rtems_memory_base_address_in(rtems_memory_bss, bss_start));
    rtems_test_assert(rtems_memory_base_address_in(rtems_memory_bss, bss_end));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_bss_type, bss_start));
    rtems_test_assert(
        rtems_memory_base_address_in_type(rtems_memory_bss_type, bss_end));
  }

  if (text_size != 0) {
    if (data_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_text, data_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_text, data_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_code_type, data_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_code_type, data_end));
    }
    if (rodata_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_text, rodata_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_text, rodata_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_code_type, rodata_start));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_code_type, rodata_end));
    }
    if (bss_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_text, bss_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_text, bss_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_code_type, bss_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_code_type, bss_end));
    }
  }

  if (data_size != 0) {
    if (text_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_data, text_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_data, text_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_data_type, text_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_data_type, text_end));
    }
    if (rodata_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_data, rodata_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_data, rodata_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_data_type, rodata_start));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_data_type, rodata_end));
    }
    if (bss_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_data, bss_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_data, bss_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_data_type, bss_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_data_type, bss_end));
    }
  }

  if (rodata_size != 0) {
    if (text_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_rodata, text_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_rodata, text_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_const_type, text_start));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_const_type, text_end));
    }
    if (data_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_rodata, data_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_rodata, data_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_const_type, data_start));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_const_type, data_end));
    }
    if (bss_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_rodata, bss_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_rodata, bss_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_const_type, bss_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_const_type, bss_end));
    }
  }

  if (bss_size != 0) {
    if (text_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_bss, text_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_bss, text_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_bss_type, text_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_bss_type, text_end));
    }
    if (data_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_bss, data_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_bss, data_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_bss_type, data_start));
      rtems_test_assert(
          !rtems_memory_base_address_in_type(rtems_memory_bss_type, data_end));
    }
    if (rodata_size != 0) {
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_bss, rodata_start));
      rtems_test_assert(
          !rtems_memory_base_address_in(rtems_memory_bss, rodata_end));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_bss_type, rodata_start));
      rtems_test_assert(!rtems_memory_base_address_in_type(
          rtems_memory_bss_type, rodata_end));
    }
  }

  rtems_memory_register_in_type_handler(test_memory_handler);

  if (text_size != 0) {
    rtems_test_assert(
        rtems_memory_address_in_type(rtems_memory_code_type, text_end + 101));
    rtems_test_assert(
        !rtems_memory_address_in_type(rtems_memory_code_type, text_end + 200));
  }
  if (data_size != 0) {
    rtems_test_assert(
        rtems_memory_address_in_type(rtems_memory_data_type, data_end + 101));
    rtems_test_assert(
        !rtems_memory_address_in_type(rtems_memory_data_type, data_end + 200));
  }
  if (rodata_size != 0) {
    rtems_test_assert(rtems_memory_address_in_type(rtems_memory_const_type,
                                                   rodata_end + 101));
    rtems_test_assert(!rtems_memory_address_in_type(rtems_memory_const_type,
                                                    rodata_end + 200));
  }
  if (bss_size != 0) {
    rtems_test_assert(
        rtems_memory_address_in_type(rtems_memory_bss_type, bss_end + 101));
    rtems_test_assert(
        !rtems_memory_address_in_type(rtems_memory_bss_type, bss_end + 200));
  }
}

static rtems_task Init(rtems_task_argument argument) {
  (void)argument;

  TEST_BEGIN();

  test_memory();

  TEST_END();

  exit(0);
}

#define CONFIGURE_INIT

#define CONFIGURE_APPLICATION_DOES_NOT_NEED_CLOCK_DRIVER
#define CONFIGURE_APPLICATION_NEEDS_SIMPLE_CONSOLE_DRIVER

#define CONFIGURE_MAXIMUM_FILE_DESCRIPTORS 3

#define CONFIGURE_MAXIMUM_TASKS 1

#define CONFIGURE_INITIAL_EXTENSIONS RTEMS_TEST_INITIAL_EXTENSION

#define CONFIGURE_RTEMS_INIT_TASKS_TABLE

#include <rtems/confdefs.h>
