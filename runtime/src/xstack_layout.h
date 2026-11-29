// SPDX-License-Identifier: Apache-2.0
// Private layout shared by the xs_entry producer and its reverse-call consumer.
#pragma once

#define XS_ENTRY_STACK_ARGS 256
#define XS_ENTRY_GUEST_SP   XS_ENTRY_STACK_ARGS
#define XS_ENTRY_FP_LR      (XS_ENTRY_GUEST_SP + 16)
#define XS_ENTRY_OWNER      (XS_ENTRY_FP_LR + 16)
#define XS_ENTRY_Q0_Q1      (XS_ENTRY_OWNER + 16)
#define XS_ENTRY_Q2_Q3      (XS_ENTRY_Q0_Q1 + 32)
#define XS_ENTRY_BYTES      (XS_ENTRY_Q2_Q3 + 64)

#ifndef __ASSEMBLER__
#include <stdint.h>
typedef struct { uint64_t cur, top, bottom, gtop; } xs_slot;
#endif
