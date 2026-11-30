/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * Copyright (C) 2026 On-Line Applications Research (OAR). All rights reserved.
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

#include <dlfcn.h>
#include <stdint.h>

#include <rtems/imfs.h>
#include <rtems/rtl/rtl-allocator.h>

#include "tmacros.h"
#include "dl15-tar.h"

#define JAL_RANGE ( 1024U * 1024U )

typedef int ( *call_t )( int, int );

const char rtems_test_name[] = "libdl (RTL) 15";

static rtems_rtl_allocator previous_allocator;

static void allocate(
  rtems_rtl_alloc_cmd cmd,
  rtems_rtl_alloc_tag tag,
  void              **address,
  size_t              size
)
{
  /* Leave a JAL-sized gap after each module, whichever one loads first. */
  if (
    tag == RTEMS_RTL_ALLOC_READ_EXEC &&
    ( cmd == RTEMS_RTL_ALLOC_NEW || cmd == RTEMS_RTL_ALLOC_RESIZE )
  ) {
    size += JAL_RANGE;
  }

  previous_allocator( cmd, tag, address, size );
}

static void *open_module( const char *name )
{
  void *handle;

  handle = dlopen( name, RTLD_NOW | RTLD_GLOBAL );
  rtems_test_assert( handle != NULL );

  return handle;
}

static void test_load( bool deferred )
{
  void     *provider;
  void     *caller;
  call_t    call;
  uintptr_t site;
  uintptr_t target;
  uintptr_t distance;
  int       status;

  if ( deferred ) {
    /* Load the caller first to exercise deferred relocation. */
    caller = open_module( "/caller.o" );
    provider = open_module( "/provider.o" );
  } else {
    /* Load the provider first to exercise immediate relocation. */
    provider = open_module( "/provider.o" );
    caller = open_module( "/caller.o" );
  }

  site = (uintptr_t) dlsym( caller, "dl15_jal" );
  rtems_test_assert( site != 0 );

  target = (uintptr_t) dlsym( provider, "dl15_return" );
  rtems_test_assert( target != 0 );

  /* The JAL targets the add instruction 4 bytes before dl15_return. */
  target -= 4;

  if ( site < target ) {
    distance = target - site;
  } else {
    distance = site - target;
  }

  rtems_test_assert( distance > JAL_RANGE );

  call = dlsym( caller, "dl15_call" );
  rtems_test_assert( call != NULL );
  rtems_test_assert( call( 5, 7 ) == 12 );

  status = dlclose( caller );
  rtems_test_assert( status == 0 );

  status = dlclose( provider );
  rtems_test_assert( status == 0 );
}

static rtems_task Init( rtems_task_argument arg )
{
  int status;

  (void) arg;

  TEST_BEGIN();

  status = rtems_tarfs_load( "/", dl15_tar, dl15_tar_size );
  rtems_test_assert( status == 0 );

  previous_allocator = rtems_rtl_alloc_hook( allocate );

  /* Test immediate relocation (provider loaded before caller). */
  test_load( false );

  /* Test deferred relocation (caller loaded before provider). */
  test_load( true );

  rtems_rtl_alloc_hook( previous_allocator );

  TEST_END();

  rtems_test_exit( 0 );
}

#define CONFIGURE_APPLICATION_NEEDS_SIMPLE_CONSOLE_DRIVER
#define CONFIGURE_APPLICATION_DOES_NOT_NEED_CLOCK_DRIVER

#define CONFIGURE_MAXIMUM_FILE_DESCRIPTORS 4
#define CONFIGURE_MAXIMUM_TASKS            1
#define CONFIGURE_MAXIMUM_SEMAPHORES       1

#define CONFIGURE_INITIAL_EXTENSIONS RTEMS_TEST_INITIAL_EXTENSION

#define CONFIGURE_RTEMS_INIT_TASKS_TABLE

#define CONFIGURE_INIT_TASK_STACK_SIZE \
  ( CONFIGURE_MINIMUM_TASK_STACK_SIZE + ( 4U * 1024U ) )

#define CONFIGURE_INIT_TASK_ATTRIBUTES RTEMS_FLOATING_POINT

#define CONFIGURE_INIT

#include <rtems/confdefs.h>
