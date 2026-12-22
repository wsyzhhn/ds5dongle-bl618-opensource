#ifndef OPUS_CONFIG_H
#define OPUS_CONFIG_H

#define FIXED_POINT        1
#define DISABLE_FLOAT_API  1
#define OPUS_BUILD         1
#define VAR_ARRAYS         1

#define PACKAGE_VERSION    "1.5.2-bl616"

#define HAVE_LRINTF        1

/* Keep Opus hot code/data in TCM on RISC-V.
 * The E907 DSP inline assembly is only enabled when the compiler explicitly
 * advertises the XThead MAC extension, or when a legacy toolchain opts in.
 * Standard Bouffalo GCC 14.3 does not enable XThead mnemonics, so it uses
 * the portable fixed-point C implementation instead of emitting invalid asm. */
#if defined(__riscv)
#define OPUS_TCM_CODE      __attribute__((section(".tcm_code")))
#define OPUS_TCM_CONST     __attribute__((section(".tcm_const")))
#if defined(__riscv_xtheadmac) || defined(OPUS_E907_DSP)
#define E907_OPUS_DSP      1
#define E907_DISABLE_FF1   1
#endif
#else
#define OPUS_TCM_CODE
#define OPUS_TCM_CONST
#endif

#include <stdlib.h>
#include <string.h>

#endif
