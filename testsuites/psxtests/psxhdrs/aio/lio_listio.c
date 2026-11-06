/* SPDX-License-Identifier: BSD-2-Clause */

/**
 *  @file
 *  @brief lio_listio() API Conformance Test
 */

/*
 * Copyright (C) 2026 Aaditya Agarwal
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

#define _POSIX_C_SOURCE 202405L

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <aio.h>

#ifndef _POSIX_ASYNCHRONOUS_IO
#error "rtems is supposed to have lio_listio"
#endif

int test( void );

int test( void )
{
  struct aiocb        cb_read = { 0 };
  struct aiocb        cb_write = { 0 };
  struct aiocb        cb_nop = { 0 };
  struct aiocb *const list[ 3 ] = { &cb_read, &cb_write, &cb_nop };
  struct sigevent     sig = { 0 };
  int                 nent = 3;
  int                 result;

  cb_read.aio_lio_opcode = LIO_READ;
  cb_write.aio_lio_opcode = LIO_WRITE;
  cb_nop.aio_lio_opcode = LIO_NOP;
  sig.sigev_notify = SIGEV_NONE;

  result = lio_listio( LIO_WAIT, list, nent, &sig );
  result |= lio_listio( LIO_NOWAIT, list, nent, &sig );

  return result;
}
