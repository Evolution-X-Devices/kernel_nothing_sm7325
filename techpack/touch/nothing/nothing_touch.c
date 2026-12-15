// SPDX-License-Identifier: GPL-2.0-only

#include "nothing_touch.h"

static struct nothing_touch_pdata *touch_pdata;
static struct platform_device *nt_pdev;

static int nothing_touch_dev_open(struct inode *inode, struct file *file)
{
	struct nothing_touch *dev = nothing_touch_dev_get(iminor(inode));

	if (!dev || !dev->dev)
		return -ENODEV;

	file->private_data = dev_get_drvdata(dev->dev);
	if (!file->private_data)
		return -ENODEV;
	return 0;
}

static long nothing_touch_dev_ioctl(struct file *file, unsigned int cmd,
					unsigned long arg)
{
	int ret = 0;
	int buf[NT_MAX_BUF_SIZE] = { 0, };
	struct nothing_touch_pdata *pdata = file->private_data;
	struct nothing_touch_interface *touch_data = NULL;
	void __user *argp = (void __user *)arg;
	struct nothing_touch *dev = pdata->device;
	int user_cmd = _IOC_NR(cmd);

	mutex_lock(&dev->mutex);
	if (copy_from_user(buf, argp, sizeof(buf))) {
		mutex_unlock(&dev->mutex);
		return -EFAULT;
	}

	if (buf[0] < 0 || buf[0] >= NT_MAX_TOUCH_ID) {
		mutex_unlock(&dev->mutex);
		return -EINVAL;
	}

	touch_data = pdata->touch_data[buf[0]];
	if (!touch_data) {
		mutex_unlock(&dev->mutex);
		return -ENODEV;
	}

	pr_info("%s cmd:%d, touchId:%d, mode:%d, value:%d\n", __func__,
		user_cmd, buf[0], buf[1], buf[2]);

	switch (user_cmd) {
	case NT_SET_CUR_VALUE:
		if (touch_data->set_mode_value)
			buf[0] = touch_data->set_mode_value(buf[1], buf[2]);
		break;
	case NT_GET_CUR_VALUE:
	case NT_GET_DEF_VALUE:
	case NT_GET_MIN_VALUE:
	case NT_GET_MAX_VALUE:
		if (touch_data->get_mode_value)
			buf[0] = touch_data->get_mode_value(buf[1], user_cmd);
		break;
	case NT_GET_MODE_VALUE:
		if (touch_data->get_mode_all)
			ret = touch_data->get_mode_all(buf[1], buf);
		break;
	case NT_RESET_MODE:
		if (touch_data->reset_mode)
			buf[0] = touch_data->reset_mode(buf[1]);
		break;
	case NT_SET_LONG_VALUE:
		/* payload starts at buf[3] */
		if (buf[2] < 0 || buf[2] > NT_MAX_BUF_SIZE - 3) {
			ret = -EINVAL;
			break;
		}
		if (touch_data->set_mode_long_value)
			ret = touch_data->set_mode_long_value(buf[1], buf[2],
								  &buf[3]);
		break;
	default:
		pr_err("%s unsupported cmd\n", __func__);
		ret = -EINVAL;
		break;
	}

	if (ret >= 0 && copy_to_user(argp, buf, sizeof(buf)))
		ret = -EFAULT;

	mutex_unlock(&dev->mutex);
	return ret < 0 ? ret : 0;
}

static int nothing_touch_dev_release(struct inode *inode, struct file *file)
{
	return 0;
}

static const struct file_operations nothing_touch_dev_fops = {
	.owner = THIS_MODULE,
	.open = nothing_touch_dev_open,
	.unlocked_ioctl = nothing_touch_dev_ioctl,
	.compat_ioctl = nothing_touch_dev_ioctl,
	.release = nothing_touch_dev_release,
	.llseek = no_llseek,
};

static struct nothing_touch nothing_touch_dev = {
	.misc_dev = {
		.minor = MISC_DYNAMIC_MINOR,
		.name = "nothing-touch",
		.fops = &nothing_touch_dev_fops,
	},
	.mutex = __MUTEX_INITIALIZER(nothing_touch_dev.mutex),
	.palm_mutex = __MUTEX_INITIALIZER(nothing_touch_dev.palm_mutex),
	.prox_mutex = __MUTEX_INITIALIZER(nothing_touch_dev.prox_mutex),
	.wait_queue = __WAIT_QUEUE_HEAD_INITIALIZER(nothing_touch_dev.wait_queue),
};

struct nothing_touch *nothing_touch_dev_get(int minor)
{
	if (nothing_touch_dev.misc_dev.minor == minor)
		return &nothing_touch_dev;
	return NULL;
}

struct class *get_nothing_touch_class(void)
{
	return nothing_touch_dev.class;
}
EXPORT_SYMBOL_GPL(get_nothing_touch_class);

int nothing_touch_register_interface(int touch_id,
					 struct nothing_touch_interface *data)
{
	struct nothing_touch_interface *touch_data;

	if (!touch_pdata || touch_id < 0 || touch_id >= NT_MAX_TOUCH_ID)
		return -ENODEV;

	touch_data = touch_pdata->touch_data[touch_id];
	if (!touch_data)
		return -ENODEV;

	mutex_lock(&nothing_touch_dev.mutex);
	if (data->set_mode_value)
		touch_data->set_mode_value = data->set_mode_value;
	if (data->get_mode_value)
		touch_data->get_mode_value = data->get_mode_value;
	if (data->reset_mode)
		touch_data->reset_mode = data->reset_mode;
	if (data->get_mode_all)
		touch_data->get_mode_all = data->get_mode_all;
	if (data->set_mode_long_value)
		touch_data->set_mode_long_value = data->set_mode_long_value;
	if (data->palm_sensor_read)
		touch_data->palm_sensor_read = data->palm_sensor_read;
	if (data->palm_sensor_write)
		touch_data->palm_sensor_write = data->palm_sensor_write;
	if (data->prox_sensor_read)
		touch_data->prox_sensor_read = data->prox_sensor_read;
	if (data->prox_sensor_write)
		touch_data->prox_sensor_write = data->prox_sensor_write;
	if (data->panel_vendor_read)
		touch_data->panel_vendor_read = data->panel_vendor_read;
	if (data->panel_color_read)
		touch_data->panel_color_read = data->panel_color_read;
	if (data->panel_display_read)
		touch_data->panel_display_read = data->panel_display_read;
	if (data->touch_vendor_read)
		touch_data->touch_vendor_read = data->touch_vendor_read;
	mutex_unlock(&nothing_touch_dev.mutex);

	return 0;
}
EXPORT_SYMBOL_GPL(nothing_touch_register_interface);

int update_palm_sensor_value(int value)
{
	mutex_lock(&nothing_touch_dev.palm_mutex);
	if (!touch_pdata || !nothing_touch_dev.dev) {
		mutex_unlock(&nothing_touch_dev.palm_mutex);
		return -ENODEV;
	}

	if (value != touch_pdata->palm_value) {
		touch_pdata->palm_value = value;
		touch_pdata->palm_changed = true;
		sysfs_notify(&nothing_touch_dev.dev->kobj, NULL, "palm_sensor");
	}
	mutex_unlock(&nothing_touch_dev.palm_mutex);

	return 0;
}
EXPORT_SYMBOL_GPL(update_palm_sensor_value);

int update_prox_sensor_value(int value)
{
	mutex_lock(&nothing_touch_dev.prox_mutex);
	if (!touch_pdata || !nothing_touch_dev.dev) {
		mutex_unlock(&nothing_touch_dev.prox_mutex);
		return -ENODEV;
	}

	if (value != touch_pdata->prox_value) {
		touch_pdata->prox_value = value;
		touch_pdata->prox_changed = true;
		sysfs_notify(&nothing_touch_dev.dev->kobj, NULL, "prox_sensor");
	}
	mutex_unlock(&nothing_touch_dev.prox_mutex);

	return 0;
}
EXPORT_SYMBOL_GPL(update_prox_sensor_value);

#define NT_SHOW_SENSOR(_name, _member) \
static ssize_t _name##_show(struct device *dev, \
		struct device_attribute *attr, char *buf) \
{ \
	struct nothing_touch_pdata *pdata = dev_get_drvdata(dev); \
	pdata->_member##_changed = false; \
	return snprintf(buf, PAGE_SIZE, "%d\n", pdata->_member##_value); \
}

/* read-only attribute backed by a touch_data[0] callback */
#define NT_SHOW_ATTR(_name, _func, _fmt) \
static ssize_t _name##_show(struct device *dev, \
		struct device_attribute *attr, char *buf) \
{ \
	struct nothing_touch_pdata *pdata = dev_get_drvdata(dev); \
	if (!pdata->touch_data[0]->_func) \
		return -ENODEV; \
	return snprintf(buf, PAGE_SIZE, _fmt "\n", \
			pdata->touch_data[0]->_func()); \
}

NT_SHOW_SENSOR(palm_sensor, palm)
NT_SHOW_SENSOR(prox_sensor, prox)

static ssize_t palm_sensor_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	unsigned int input;
	struct nothing_touch_pdata *pdata = dev_get_drvdata(dev);

	if (kstrtouint(buf, 0, &input))
		return -EINVAL;

	if (pdata->touch_data[0]->palm_sensor_write)
		pdata->touch_data[0]->palm_sensor_write(!!input);

	return count;
}

static ssize_t prox_sensor_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	unsigned int input;
	struct nothing_touch_pdata *pdata = dev_get_drvdata(dev);

	if (kstrtouint(buf, 0, &input))
		return -EINVAL;

	if (pdata->touch_data[0]->prox_sensor_write)
		pdata->touch_data[0]->prox_sensor_write(!!input);

	return count;
}

/* generic userspace mode access: echo "<mode> <value>" > touch_mode */
static ssize_t touch_mode_store(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	unsigned int mode;
	int value;
	struct nothing_touch_pdata *pdata = dev_get_drvdata(dev);

	if (sscanf(buf, "%u %d", &mode, &value) != 2)
		return -EINVAL;

	if (mode >= NT_Mode_NUM)
		return -EINVAL;

	if (pdata->touch_data[0]->set_mode_value)
		pdata->touch_data[0]->set_mode_value(mode, value);

	return count;
}

static ssize_t touch_mode_show(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct nothing_touch_pdata *pdata = dev_get_drvdata(dev);
	int mode, len = 0;

	if (!pdata->touch_data[0]->get_mode_value)
		return -ENODEV;

	for (mode = 0; mode < NT_Mode_NUM; mode++)
		len += scnprintf(buf + len, PAGE_SIZE - len, "%d %d\n", mode,
				 pdata->touch_data[0]->get_mode_value(mode,
							  NT_GET_CUR_VALUE));
	return len;
}

NT_SHOW_ATTR(panel_vendor, panel_vendor_read, "%c")
NT_SHOW_ATTR(panel_color, panel_color_read, "%c")
NT_SHOW_ATTR(panel_display, panel_display_read, "%c")
NT_SHOW_ATTR(touch_vendor, touch_vendor_read, "%c")

static DEVICE_ATTR(palm_sensor, (S_IRUGO | S_IWUSR | S_IWGRP),
		   palm_sensor_show, palm_sensor_store);
static DEVICE_ATTR(prox_sensor, (S_IRUGO | S_IWUSR | S_IWGRP),
		   prox_sensor_show, prox_sensor_store);
static DEVICE_ATTR(touch_mode, (S_IRUGO | S_IWUSR | S_IWGRP),
		   touch_mode_show, touch_mode_store);
static DEVICE_ATTR(panel_vendor, S_IRUGO, panel_vendor_show, NULL);
static DEVICE_ATTR(panel_color, S_IRUGO, panel_color_show, NULL);
static DEVICE_ATTR(panel_display, S_IRUGO, panel_display_show, NULL);
static DEVICE_ATTR(touch_vendor, S_IRUGO, touch_vendor_show, NULL);

static struct attribute *ntouch_attr_group[] = {
	&dev_attr_palm_sensor.attr,
	&dev_attr_prox_sensor.attr,
	&dev_attr_touch_mode.attr,
	&dev_attr_panel_vendor.attr,
	&dev_attr_panel_color.attr,
	&dev_attr_panel_display.attr,
	&dev_attr_touch_vendor.attr,
	NULL,
};

static int nothing_touch_probe(struct platform_device *pdev)
{
	int i, ret = 0;
	struct device *dev = &pdev->dev;
	struct nothing_touch_pdata *pdata;

	pdata = devm_kzalloc(dev, sizeof(*pdata), GFP_KERNEL);
	if (!pdata)
		return -ENOMEM;

	ret = misc_register(&nothing_touch_dev.misc_dev);
	if (ret) {
		pr_err("%s misc_register err:%d\n", __func__, ret);
		return ret;
	}

	if (!nothing_touch_dev.class)
		nothing_touch_dev.class = class_create(THIS_MODULE, "ntouch");
	if (IS_ERR(nothing_touch_dev.class)) {
		ret = PTR_ERR(nothing_touch_dev.class);
		nothing_touch_dev.class = NULL;
		goto misc_err;
	}

	nothing_touch_dev.dev = device_create(nothing_touch_dev.class, NULL,
						  0, pdata, "ntouch_dev");
	if (IS_ERR(nothing_touch_dev.dev)) {
		ret = PTR_ERR(nothing_touch_dev.dev);
		nothing_touch_dev.dev = NULL;
		goto class_err;
	}

	for (i = 0; i < NT_MAX_TOUCH_ID; i++) {
		pdata->touch_data[i] = kzalloc(sizeof(struct nothing_touch_interface),
						   GFP_KERNEL);
		if (!pdata->touch_data[i]) {
			ret = -ENOMEM;
			goto data_err;
		}
	}

	pdata->device = &nothing_touch_dev;
	dev_set_drvdata(nothing_touch_dev.dev, pdata);

	nothing_touch_dev.attrs.attrs = ntouch_attr_group;
	ret = sysfs_create_group(&nothing_touch_dev.dev->kobj,
				 &nothing_touch_dev.attrs);
	if (ret)
		goto data_err;

	touch_pdata = pdata;
	pr_info("%s probe success\n", __func__);
	return 0;

data_err:
	for (i = 0; i < NT_MAX_TOUCH_ID; i++) {
		kfree(pdata->touch_data[i]);
		pdata->touch_data[i] = NULL;
	}
	device_destroy(nothing_touch_dev.class, 0);
	nothing_touch_dev.dev = NULL;
class_err:
	class_destroy(nothing_touch_dev.class);
	nothing_touch_dev.class = NULL;
misc_err:
	misc_deregister(&nothing_touch_dev.misc_dev);
	return ret;
}

static int nothing_touch_remove(struct platform_device *pdev)
{
	int i;
	struct nothing_touch_pdata *pdata = touch_pdata;

	touch_pdata = NULL;
	sysfs_remove_group(&nothing_touch_dev.dev->kobj,
			   &nothing_touch_dev.attrs);
	device_destroy(nothing_touch_dev.class, 0);
	nothing_touch_dev.dev = NULL;
	class_destroy(nothing_touch_dev.class);
	nothing_touch_dev.class = NULL;
	misc_deregister(&nothing_touch_dev.misc_dev);

	if (pdata)
		for (i = 0; i < NT_MAX_TOUCH_ID; i++)
			kfree(pdata->touch_data[i]);

	return 0;
}

static const struct of_device_id nothing_touch_of_match[] = {
	{ .compatible = "nothing,ntouch", },
	{},
};

static struct platform_driver nothing_touch_driver = {
	.probe = nothing_touch_probe,
	.remove = nothing_touch_remove,
	.driver = {
		.name = "nothing-touch",
		.of_match_table = of_match_ptr(nothing_touch_of_match),
	},
};

/*
 * One init path only: register the driver, then self-register the device
 * when the device tree has no nothing,ntouch node. The probe therefore
 * completes inside init, before any module/initcall that depends on the
 * exported symbols (e.g. goodix_ts) can run.
 */
static int __init nothing_touch_init(void)
{
	struct device_node *np;
	int ret;

	ret = platform_driver_register(&nothing_touch_driver);
	if (ret)
		return ret;

	np = of_find_compatible_node(NULL, NULL, "nothing,ntouch");
	if (np) {
		of_node_put(np);
		return 0;
	}

	nt_pdev = platform_device_register_simple("nothing-touch", -1, NULL, 0);
	if (IS_ERR(nt_pdev)) {
		ret = PTR_ERR(nt_pdev);
		nt_pdev = NULL;
		platform_driver_unregister(&nothing_touch_driver);
		return ret;
	}
	return 0;
}

static void __exit nothing_touch_exit(void)
{
	if (nt_pdev)
		platform_device_unregister(nt_pdev);
	platform_driver_unregister(&nothing_touch_driver);
}

module_init(nothing_touch_init);
module_exit(nothing_touch_exit);

MODULE_DESCRIPTION("Nothing touch feature framework");
MODULE_LICENSE("GPL");
