/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
/*
 * calc_ioctl.h - userspace <-> kernel interface for /dev/calc.
 *
 * CALC_IOC_COMPUTE errors: EINVAL unknown operator, EDOM division by zero,
 * EOVERFLOW result out of s32 range. Division truncates toward zero.
 */
#ifndef CALC_IOCTL_H
#define CALC_IOCTL_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define CALC_DEVICE_NAME "calc"
#define CALC_DEVICE_PATH "/dev/" CALC_DEVICE_NAME

enum calc_op {
	CALC_OP_ADD = 0,
	CALC_OP_SUB = 1,
	CALC_OP_MUL = 2,
	CALC_OP_DIV = 3,
	CALC_OP_COUNT
};

/* a, b, op are inputs; result is written on success only. */
struct calc_req {
	__s32 a;
	__s32 b;
	__u32 op;		/* enum calc_op */
	__s32 result;
};

#define CALC_OP_NAME_LEN	8	/* "ADD", NUL-padded */
#define CALC_OP_SYMBOL_LEN	4	/* "+",   NUL-padded */
#define CALC_MAX_OPS		16

struct calc_op_info {
	__u32 op;			/* enum calc_op */
	char name[CALC_OP_NAME_LEN];
	char symbol[CALC_OP_SYMBOL_LEN];
};

/* Service announcement: only ops[0 .. count-1] are valid. */
struct calc_ops_list {
	__u32 count;
	struct calc_op_info ops[CALC_MAX_OPS];
};

/* Values: COMPUTE = 0xC010CA01, LIST_OPS = 0x8104CA02 (x86, arm). */
#define CALC_IOC_MAGIC		0xCA
#define CALC_IOC_COMPUTE	_IOWR(CALC_IOC_MAGIC, 1, struct calc_req)
#define CALC_IOC_LIST_OPS	_IOR(CALC_IOC_MAGIC, 2, struct calc_ops_list)

#endif /* CALC_IOCTL_H */
