// SPDX-License-Identifier: GPL-2.0
/*
 * tmp102.c - Driver for the TI TMP102 I2C temperature sensor.
 *
 * I wrote this to get live temperature readings from a TMP102 into the
 * hwmon subsystem on a Raspberry Pi. Once loaded, the reading shows up
 * at /sys/class/hwmon/hwmonN/temp1_input in millidegrees Celsius, which
 * means lm-sensors just works without any extra configuration.
 *
 * Tested on Raspberry Pi 4B and 5. Needs the accompanying device tree
 * overlay (tmp102-overlay.dts) to tell the kernel the sensor is there.
 *
 * Copyright (C) 2025
 */

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/hwmon.h>
#include <linux/hwmon-sysfs.h>
#include <linux/mutex.h>
#include <linux/of.h>

#define TMP102_TEMP_REG  0x00

struct tmp102_data {
	struct i2c_client *client;
	struct mutex lock;
};

/*
 * Read the temperature register and convert to millidegrees Celsius.
 *
 * The TMP102 sends back a 16-bit big-endian word. After swapping the bytes,
 * bits [15:4] hold a 12-bit two's-complement temperature value where each
 * count is 0.0625°C. The lower four bits are don't-care padding, so I shift
 * them out before doing the conversion.
 *
 * Returns millidegrees Celsius, or a negative errno if the read fails.
 */
static long tmp102_read_temperature(struct i2c_client *client)
{
	s32 raw;
	s16 value;

	raw = i2c_smbus_read_word_swapped(client, TMP102_TEMP_REG);
	if (raw < 0)
		return raw;

	value = (s16)raw >> 4;
	return (value * 1000) / 16;
}

static ssize_t temp_show(struct device *dev,
			 struct device_attribute *attr,
			 char *buf)
{
	struct tmp102_data *data = dev_get_drvdata(dev);
	long temp;

	mutex_lock(&data->lock);
	temp = tmp102_read_temperature(data->client);
	mutex_unlock(&data->lock);

	if (temp < 0)
		return temp;

	return sprintf(buf, "%ld\n", temp);
}

static SENSOR_DEVICE_ATTR(temp1_input, 0444, temp_show, NULL, 0);

static struct attribute *tmp102_attrs[] = {
	&sensor_dev_attr_temp1_input.dev_attr.attr,
	NULL
};
ATTRIBUTE_GROUPS(tmp102);

static int tmp102_probe(struct i2c_client *client,
			const struct i2c_device_id *id)
{
	struct device *dev = &client->dev;
	struct tmp102_data *data;
	long initial_temp;

	data = devm_kzalloc(dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	data->client = client;
	mutex_init(&data->lock);
	i2c_set_clientdata(client, data);

	/* Do a quick read at probe time to catch wiring problems early. */
	initial_temp = tmp102_read_temperature(client);
	if (initial_temp < 0) {
		dev_err(dev, "failed to read from TMP102 — check wiring\n");
		return initial_temp;
	}

	dev_info(dev, "TMP102 at 0x%02x, temperature: %ld.%03ld°C\n",
		 client->addr,
		 initial_temp / 1000,
		 abs(initial_temp % 1000));

	devm_hwmon_device_register_with_groups(dev, "tmp102", data, tmp102_groups);

	return 0;
}

static int tmp102_remove(struct i2c_client *client)
{
	dev_info(&client->dev, "TMP102 removed\n");
	return 0;
}

static const struct of_device_id tmp102_of_match[] = {
	{ .compatible = "ti,tmp102" },
	{ }
};
MODULE_DEVICE_TABLE(of, tmp102_of_match);

static const struct i2c_device_id tmp102_id[] = {
	{ "tmp102", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, tmp102_id);

static struct i2c_driver tmp102_driver = {
	.driver = {
		.name           = "tmp102",
		.of_match_table = tmp102_of_match,
		.owner          = THIS_MODULE,
	},
	.probe     = tmp102_probe,
	.remove    = tmp102_remove,
	.id_table  = tmp102_id,
};

module_i2c_driver(tmp102_driver);

MODULE_AUTHOR("Supun Sriyananda <supunsriyananda@gmail.com>");
MODULE_DESCRIPTION("TI TMP102 I2C temperature sensor driver");
MODULE_LICENSE("GPL");