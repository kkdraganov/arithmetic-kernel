// SPDX-License-Identifier: GPL-2.0
/*
 * calc.c - /dev/calc: signed 32-bit integer arithmetic via ioctl.
 * Interface: include/calc_ioctl.h. Stateless, so no locking is needed.
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/nospec.h>
#include <linux/overflow.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <linux/version.h>

#include "calc_ioctl.h"

static int calc_add(s32 a, s32 b, s32 *res)
{
	return check_add_overflow(a, b, res) ? -EOVERFLOW : 0;
}

static int calc_sub(s32 a, s32 b, s32 *res)
{
	return check_sub_overflow(a, b, res) ? -EOVERFLOW : 0;
}

static int calc_mul(s32 a, s32 b, s32 *res)
{
	return check_mul_overflow(a, b, res) ? -EOVERFLOW : 0;
}

static int calc_div(s32 a, s32 b, s32 *res)
{
	if (b == 0)
		return -EDOM;
	/* S32_MIN / -1 = 2^31 does not fit in s32. */
	if (a == S32_MIN && b == -1)
		return -EOVERFLOW;
	*res = a / b;
	return 0;
}

struct calc_op_desc {
	const char *name;
	const char *symbol;
	int (*fn)(s32 a, s32 b, s32 *res);
};

/* CALC_IOC_LIST_OPS reports this table, so new entries are announced to clients. */
static const struct calc_op_desc calc_ops[CALC_OP_COUNT] = {
	[CALC_OP_ADD] = { "ADD", "+", calc_add },
	[CALC_OP_SUB] = { "SUB", "-", calc_sub },
	[CALC_OP_MUL] = { "MUL", "*", calc_mul },
	[CALC_OP_DIV] = { "DIV", "/", calc_div },
};

static long calc_ioctl_compute(struct calc_req __user *ureq)
{
	const struct calc_op_desc *desc;
	struct calc_req req;
	s32 res;
	int ret;

	if (copy_from_user(&req, ureq, sizeof(req)))
		return -EFAULT;

	if (req.op >= CALC_OP_COUNT) {
		pr_info("Unknown operator %u\n", req.op);
		return -EINVAL;
	}
	/* req.op is user-controlled: prevent speculative out-of-bounds reads. */
	desc = &calc_ops[array_index_nospec(req.op, CALC_OP_COUNT)];

	pr_info("Calculating %d %s %d!\n", req.a, desc->symbol, req.b);

	ret = desc->fn(req.a, req.b, &res);
	if (ret) {
		pr_info("%s(%d, %d) failed: %d\n", desc->name, req.a, req.b, ret);
		return ret;
	}

	if (put_user(res, &ureq->result))
		return -EFAULT;

	return 0;
}

static long calc_ioctl_list_ops(struct calc_ops_list __user *ulist)
{
	struct calc_ops_list list;
	unsigned int i;

	BUILD_BUG_ON(CALC_OP_COUNT > CALC_MAX_OPS);

	/* Zero the padding too, so no kernel stack leaks to userspace. */
	memset(&list, 0, sizeof(list));

	list.count = CALC_OP_COUNT;
	for (i = 0; i < CALC_OP_COUNT; i++) {
		list.ops[i].op = i;
		strscpy(list.ops[i].name, calc_ops[i].name,
			sizeof(list.ops[i].name));
		strscpy(list.ops[i].symbol, calc_ops[i].symbol,
			sizeof(list.ops[i].symbol));
	}

	if (copy_to_user(ulist, &list, sizeof(list)))
		return -EFAULT;

	return 0;
}

static long calc_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	void __user *uarg = (void __user *)arg;

	switch (cmd) {
	case CALC_IOC_COMPUTE:
		return calc_ioctl_compute(uarg);
	case CALC_IOC_LIST_OPS:
		return calc_ioctl_list_ops(uarg);
	default:
		return -ENOTTY;
	}
}

static int calc_open(struct inode *inode, struct file *file)
{
	pr_info("Device opened!\n");
	return nonseekable_open(inode, file);
}

static int calc_release(struct inode *inode, struct file *file)
{
	pr_info("Device closed!\n");
	return 0;
}

static const struct file_operations calc_fops = {
	.owner		= THIS_MODULE,
	.open		= calc_open,
	.release	= calc_release,
	.unlocked_ioctl	= calc_ioctl,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 5, 0)
	.compat_ioctl	= compat_ptr_ioctl,
#endif
};

static struct miscdevice calc_miscdev = {
	.minor	= MISC_DYNAMIC_MINOR,
	.name	= CALC_DEVICE_NAME,
	.fops	= &calc_fops,
	.mode	= 0666,	/* so the server does not need root */
};

static int __init calc_init(void)
{
	int ret;

	ret = misc_register(&calc_miscdev);
	if (ret) {
		pr_err("misc_register failed: %d\n", ret);
		return ret;
	}

	pr_info("Loaded, %s ready (minor %d)\n", CALC_DEVICE_PATH,
		calc_miscdev.minor);
	return 0;
}

static void __exit calc_exit(void)
{
	misc_deregister(&calc_miscdev);
	pr_info("Unloaded\n");
}

module_init(calc_init);
module_exit(calc_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Kaloyan Draganov");
MODULE_DESCRIPTION("Character device for basic signed integer arithmetic");
MODULE_VERSION("0.1");
