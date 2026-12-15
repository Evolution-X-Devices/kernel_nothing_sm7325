// SPDX-License-Identifier: GPL-2.0-only

#ifndef __NOTHING_TOUCH_H
#define __NOTHING_TOUCH_H

#include <linux/device.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/wait.h>
#include <linux/types.h>
#include <linux/ioctl.h>
#include <linux/miscdevice.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/debugfs.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/poll.h>
#include <linux/slab.h>
#include <linux/export.h>
#include <linux/mutex.h>

/*
 * Nothing Touch (NT) userspace interface.
 * Values/ABI intentionally mirror the xiaomi_touch layout so existing
 * userspace tooling only needs the renamed node/ioctls.
 */

#define NT_VALUE_TYPE_SIZE	6
#define NT_MAX_BUF_SIZE		256
#define NT_MAX_TOUCH_ID		2

/* ioctl commands, ABI-compatible numbering with xiaomi_touch MODE_CMD.
 * The same numbers double as the second index of touch_mode[][]. */
enum NT_CMD {
	NT_SET_CUR_VALUE = 0,
	NT_GET_CUR_VALUE,
	NT_GET_DEF_VALUE,
	NT_GET_MIN_VALUE,
	NT_GET_MAX_VALUE,
	NT_GET_MODE_VALUE,
	NT_RESET_MODE,
	NT_SET_LONG_VALUE,
};

#define NT_TOUCH_IOC_MAGIC	'N'
#define NT_TOUCH_IOC_SET_CUR_VALUE \
	_IOW(NT_TOUCH_IOC_MAGIC, NT_SET_CUR_VALUE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_GET_CUR_VALUE \
	_IOWR(NT_TOUCH_IOC_MAGIC, NT_GET_CUR_VALUE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_GET_DEF_VALUE \
	_IOWR(NT_TOUCH_IOC_MAGIC, NT_GET_DEF_VALUE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_GET_MIN_VALUE \
	_IOWR(NT_TOUCH_IOC_MAGIC, NT_GET_MIN_VALUE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_GET_MAX_VALUE \
	_IOWR(NT_TOUCH_IOC_MAGIC, NT_GET_MAX_VALUE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_GET_MODE_VALUE \
	_IOWR(NT_TOUCH_IOC_MAGIC, NT_GET_MODE_VALUE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_RESET_MODE \
	_IOW(NT_TOUCH_IOC_MAGIC, NT_RESET_MODE, int[NT_MAX_BUF_SIZE])
#define NT_TOUCH_IOC_SET_LONG_VALUE \
	_IOW(NT_TOUCH_IOC_MAGIC, NT_SET_LONG_VALUE, int[NT_MAX_BUF_SIZE])

/* keep ABI in sync with xiaomi_touch MODE_TYPE numbering */
enum NT_MODE_TYPE {
	NT_Game_Mode = 0,
	NT_Active_Mode = 1,
	NT_UP_THRESHOLD = 2,
	NT_Tolerance = 3,
	NT_Aim_Sensitivity = 4,
	NT_Tap_Stability = 5,
	NT_Expert_Mode = 6,
	NT_Edge_Filter = 7,
	NT_Panel_Orientation = 8,
	NT_Report_Rate = 9,
	NT_Fod_Enable = 10,
	NT_Aod_Enable = 11,
	NT_Resist_RF = 12,
	NT_Idle_Time = 13,
	NT_Doubletap_Mode = 14,
	NT_Grip_Mode = 15,
	NT_Power_Status = 19,
	NT_Mode_NUM = 20,
};

struct nothing_touch_interface {
	int touch_mode[NT_Mode_NUM][NT_VALUE_TYPE_SIZE];
	int (*set_mode_value)(int mode, int value);
	int (*set_mode_long_value)(int mode, int value_len, int *value);
	int (*get_mode_value)(int mode, int value_type);
	int (*get_mode_all)(int mode, int *modevalue);
	int (*reset_mode)(int mode);
	int (*prox_sensor_read)(void);
	int (*prox_sensor_write)(int on);
	int (*palm_sensor_read)(void);
	int (*palm_sensor_write)(int on);
	u8 (*panel_vendor_read)(void);
	u8 (*panel_color_read)(void);
	u8 (*panel_display_read)(void);
	char (*touch_vendor_read)(void);
};

struct nothing_touch {
	struct miscdevice misc_dev;
	struct device *dev;
	struct class *class;
	struct attribute_group attrs;
	struct mutex mutex;
	struct mutex palm_mutex;
	struct mutex prox_mutex;
	wait_queue_head_t wait_queue;
};

struct nothing_touch_pdata {
	struct nothing_touch *device;
	struct nothing_touch_interface *touch_data[NT_MAX_TOUCH_ID];
	int palm_value;
	bool palm_changed;
	int prox_value;
	bool prox_changed;
};

struct nothing_touch *nothing_touch_dev_get(int minor);

extern struct class *get_nothing_touch_class(void);

extern int update_palm_sensor_value(int value);

extern int update_prox_sensor_value(int value);

extern int nothing_touch_register_interface(int touch_id,
						struct nothing_touch_interface *data);

#endif /* __NOTHING_TOUCH_H */
