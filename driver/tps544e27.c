// SPDX-License-Identifier: GPL-2.0-only
#include <linux/bitops.h>
#include <linux/capability.h>
#include <linux/hwmon.h>
#include <linux/hwmon-sysfs.h>
#include <linux/i2c.h>
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/slab.h>

#define E27_OPERATION		0x01
#define E27_ON_OFF_CONFIG	0x02
#define E27_VOUT_MODE		0x20
#define E27_FREQUENCY		0x33
#define E27_IOUT_OC_FAULT	0x46
#define E27_IOUT_OC_WARN	0x4a
#define E27_STATUS_IOUT		0x7b
#define E27_READ_VIN		0x88
#define E27_READ_IIN		0x89
#define E27_READ_VOUT		0x8b
#define E27_READ_IOUT		0x8c
#define E27_READ_TEMP		0x8d
#define E27_READ_PIN		0x97
#define E27_DEVICE_ID		0xad

struct e27_data {
	struct i2c_client *client;
	struct mutex lock; /* Serializes register updates and telemetry. */
};

struct e27_setting {
	unsigned int value;
	u8 first;
	u8 code;
};

static const struct e27_setting e27_frequencies[] = {
	{ 400000, 0, 3 }, { 600000, 4, 5 }, { 800000, 6, 6 },
	{ 1000000, 7, 8 }, { 1200000, 9, 9 }, { 1500000, 11, 12 },
	{ 1800000, 14, 14 }, { 2000000, 15, 15 },
};

static const struct e27_setting e27_fault_limits[] = {
	{ 10000, 0, 10 }, { 12500, 11, 12 }, { 15000, 13, 15 },
	{ 18750, 16, 18 }, { 20000, 19, 20 }, { 25000, 21, 25 },
	{ 30000, 26, 30 }, { 31250, 31, 31 }, { 37500, 32, 37 },
	{ 40000, 38, 40 }, { 43750, 41, 43 }, { 50000, 44, 50 },
};

static bool allow_config_writes;
module_param(allow_config_writes, bool, 0600);
MODULE_PARM_DESC(allow_config_writes, "Allow writes to regulator configuration");

static long e27_decode_setting(const struct e27_setting *table, size_t count,
			       unsigned int code)
{
	while (count > 1 && code < table[count - 1].first)
		count--;

	return table[count - 1].value;
}

static int e27_encode_setting(const struct e27_setting *table, size_t count,
			      long value)
{
	size_t i;

	for (i = 0; i < count; i++)
		if (table[i].value == value)
			return table[i].code;

	return -EINVAL;
}

static int e27_update(struct e27_data *data, u8 reg, u16 mask, u16 value,
		      bool word)
{
	struct i2c_client *client = data->client;
	int ret, current_value;

	lockdep_assert_held(&data->lock);

	current_value = word ? i2c_smbus_read_word_data(client, reg) :
			       i2c_smbus_read_byte_data(client, reg);
	if (current_value < 0)
		return current_value;

	value |= current_value & ~mask;
	if (value == current_value)
		return 0;

	ret = word ? i2c_smbus_write_word_data(client, reg, value) :
		     i2c_smbus_write_byte_data(client, reg, value);
	if (ret < 0)
		return ret;

	ret = word ? i2c_smbus_read_word_data(client, reg) :
		     i2c_smbus_read_byte_data(client, reg);
	if (ret < 0)
		return ret;

	return ((ret ^ value) & mask) ? -EIO : 0;
}

static int e27_read_reg(struct e27_data *data, u8 reg, bool word)
{
	int ret;

	mutex_lock(&data->lock);
	ret = word ? i2c_smbus_read_word_data(data->client, reg) :
		     i2c_smbus_read_byte_data(data->client, reg);
	mutex_unlock(&data->lock);

	return ret;
}

static int e27_linear11(u16 word, unsigned int scale, long *value)
{
	int exponent = sign_extend32(word >> 11, 4);
	s64 scaled = (s64)sign_extend32(word, 10) * scale;

	if (exponent >= 0)
		scaled *= 1 << exponent;
	else
		scaled = div_s64(scaled, 1 << -exponent);
	if (scaled > LONG_MAX || scaled < LONG_MIN)
		return -ERANGE;

	*value = scaled;
	return 0;
}

static umode_t e27_visible(const void *data, enum hwmon_sensor_types type,
			   u32 attr, int channel)
{
	if (type == hwmon_curr && (attr == hwmon_curr_max || attr == hwmon_curr_crit))
		return 0644;

	return 0444;
}

static int e27_read_string(struct device *dev, enum hwmon_sensor_types type,
			   u32 attr, int channel, const char **str)
{
	switch (type) {
	case hwmon_in:
		*str = channel ? "vin" : "vout";
		return 0;
	case hwmon_curr:
		*str = channel ? "iin" : "iout";
		return 0;
	case hwmon_power:
		*str = "pin";
		return 0;
	default:
		return -EOPNOTSUPP;
	}
}

static int e27_read(struct device *dev, enum hwmon_sensor_types type,
		    u32 attr, int channel, long *value)
{
	struct e27_data *data = dev_get_drvdata(dev);
	unsigned int scale = 1000;
	u8 reg;
	int ret;

	switch (type) {
	case hwmon_in:
		reg = channel ? E27_READ_VIN : E27_READ_VOUT;
		break;
	case hwmon_curr:
		switch (attr) {
		case hwmon_curr_input:
			reg = channel ? E27_READ_IIN : E27_READ_IOUT;
			break;
		case hwmon_curr_crit:
			reg = E27_IOUT_OC_FAULT;
			break;
		case hwmon_curr_max:
			reg = E27_IOUT_OC_WARN;
			break;
		case hwmon_curr_crit_alarm:
		case hwmon_curr_max_alarm:
			ret = e27_read_reg(data, E27_STATUS_IOUT, false);
			if (ret < 0)
				return ret;
			*value = !!(ret & BIT(attr == hwmon_curr_crit_alarm ? 7 : 5));
			return 0;
		default:
			return -EOPNOTSUPP;
		}
		break;
	case hwmon_temp:
		reg = E27_READ_TEMP;
		break;
	case hwmon_power:
		reg = E27_READ_PIN;
		scale = 1000000;
		break;
	default:
		return -EOPNOTSUPP;
	}

	ret = e27_read_reg(data, reg, true);
	if (ret < 0)
		return ret;

	if (reg == E27_READ_VOUT) {
		*value = (ret & GENMASK(12, 0)) * 1000L / 512;
		return 0;
	}
	if (reg == E27_IOUT_OC_FAULT) {
		*value = e27_decode_setting(e27_fault_limits,
					    ARRAY_SIZE(e27_fault_limits),
					    ret & GENMASK(5, 0));
		return 0;
	}

	return e27_linear11(ret, scale, value);
}

static int e27_write(struct device *dev, enum hwmon_sensor_types type,
		     u32 attr, int channel, long value)
{
	struct e27_data *data = dev_get_drvdata(dev);
	int ret, code;
	u8 reg, mask;

	if (type != hwmon_curr || channel)
		return -EOPNOTSUPP;
	if (!allow_config_writes || !capable(CAP_SYS_RAWIO))
		return -EPERM;

	switch (attr) {
	case hwmon_curr_crit:
		reg = E27_IOUT_OC_FAULT;
		mask = GENMASK(5, 0);
		code = e27_encode_setting(e27_fault_limits,
					  ARRAY_SIZE(e27_fault_limits), value);
		break;
	case hwmon_curr_max:
		if (value < 0 || value > 60000 || value % 4000)
			return -EINVAL;
		reg = E27_IOUT_OC_WARN;
		mask = GENMASK(3, 0);
		code = value / 4000;
		break;
	default:
		return -EOPNOTSUPP;
	}
	if (code < 0)
		return code;

	mutex_lock(&data->lock);
	ret = e27_update(data, reg, mask, code, true);
	mutex_unlock(&data->lock);

	return ret;
}

static ssize_t switching_frequency_hz_show(struct device *dev,
					   struct device_attribute *attr, char *buf)
{
	int ret = e27_read_reg(dev_get_drvdata(dev), E27_FREQUENCY, true);

	if (ret < 0)
		return ret;

	return sysfs_emit(buf, "%ld\n",
			  e27_decode_setting(e27_frequencies, ARRAY_SIZE(e27_frequencies),
					     ret & GENMASK(3, 0)));
}

static ssize_t switching_frequency_hz_store(struct device *dev,
					    struct device_attribute *attr,
					    const char *buf, size_t count)
{
	struct e27_data *data = dev_get_drvdata(dev);
	long frequency;
	int ret, code;

	if (!allow_config_writes || !capable(CAP_SYS_RAWIO))
		return -EPERM;
	ret = kstrtol(buf, 10, &frequency);
	if (ret < 0)
		return ret;
	code = e27_encode_setting(e27_frequencies, ARRAY_SIZE(e27_frequencies),
				  frequency);
	if (code < 0)
		return code;

	mutex_lock(&data->lock);
	ret = e27_update(data, E27_FREQUENCY, GENMASK(3, 0), code, true);
	mutex_unlock(&data->lock);

	return ret < 0 ? ret : count;
}

static ssize_t e27_show_available(char *buf, const struct e27_setting *table,
				  size_t count)
{
	ssize_t len = 0;
	size_t i;

	for (i = 0; i < count; i++)
		len += sysfs_emit_at(buf, len, "%u%c", table[i].value,
				     i + 1 == count ? '\n' : ' ');

	return len;
}

static ssize_t switching_frequency_hz_available_show(struct device *dev,
						     struct device_attribute *attr,
						     char *buf)
{
	return e27_show_available(buf, e27_frequencies, ARRAY_SIZE(e27_frequencies));
}

static ssize_t iout_oc_fault_limit_available_show(struct device *dev,
						  struct device_attribute *attr,
						  char *buf)
{
	return e27_show_available(buf, e27_fault_limits, ARRAY_SIZE(e27_fault_limits));
}

static ssize_t output_enable_show(struct device *dev, struct device_attribute *attr,
				  char *buf)
{
	int ret = e27_read_reg(dev_get_drvdata(dev), E27_OPERATION, false);

	if (ret < 0)
		return ret;

	return sysfs_emit(buf, "%u\n", !!(ret & BIT(7)));
}

static ssize_t output_enable_store(struct device *dev, struct device_attribute *attr,
				   const char *buf, size_t count)
{
	struct e27_data *data = dev_get_drvdata(dev);
	unsigned int enable;
	int ret;

	if (!allow_config_writes || !capable(CAP_SYS_RAWIO))
		return -EPERM;
	ret = kstrtouint(buf, 10, &enable);
	if (ret < 0)
		return ret;
	if (enable > 1)
		return -EINVAL;

	mutex_lock(&data->lock);
	ret = i2c_smbus_read_byte_data(data->client, E27_ON_OFF_CONFIG);
	if (ret >= 0) {
		if ((ret & (BIT(4) | BIT(3))) != (BIT(4) | BIT(3)))
			ret = -EOPNOTSUPP;
		else
			ret = e27_update(data, E27_OPERATION, BIT(7),
					 enable ? BIT(7) : 0, false);
	}
	mutex_unlock(&data->lock);

	return ret < 0 ? ret : count;
}

static DEVICE_ATTR_RW(switching_frequency_hz);
static DEVICE_ATTR_RO(switching_frequency_hz_available);
static DEVICE_ATTR_RO(iout_oc_fault_limit_available);
static DEVICE_ATTR_RW(output_enable);

static struct attribute *e27_function_attrs[] = {
	&dev_attr_switching_frequency_hz.attr,
	&dev_attr_switching_frequency_hz_available.attr,
	&dev_attr_iout_oc_fault_limit_available.attr,
	&dev_attr_output_enable.attr,
	NULL
};

static const struct attribute_group e27_function_group = {
	.name = "functions",
	.attrs = e27_function_attrs,
};

static ssize_t e27_raw_show(struct device *dev, struct device_attribute *attr,
			    char *buf)
{
	int index = to_sensor_dev_attr(attr)->index;
	bool word = index & BIT(8);
	int ret = e27_read_reg(dev_get_drvdata(dev), index & 0xff, word);

	if (ret < 0)
		return ret;

	return sysfs_emit(buf, "0x%0*x\n", word ? 4 : 2, ret);
}

static SENSOR_DEVICE_ATTR(operation, 0400, e27_raw_show, NULL, E27_OPERATION);
static SENSOR_DEVICE_ATTR(on_off_config, 0400, e27_raw_show, NULL, E27_ON_OFF_CONFIG);
static SENSOR_DEVICE_ATTR(write_protect, 0400, e27_raw_show, NULL, 0x10);
static SENSOR_DEVICE_ATTR(vout_mode, 0400, e27_raw_show, NULL, E27_VOUT_MODE);
static SENSOR_DEVICE_ATTR(frequency_switch, 0400, e27_raw_show, NULL, BIT(8) | E27_FREQUENCY);
static SENSOR_DEVICE_ATTR(vout_ov_fault_response, 0400, e27_raw_show, NULL, 0x41);
static SENSOR_DEVICE_ATTR(vout_uv_fault_response, 0400, e27_raw_show, NULL, 0x45);
static SENSOR_DEVICE_ATTR(iout_oc_fault_limit, 0400, e27_raw_show, NULL,
			  BIT(8) | E27_IOUT_OC_FAULT);
static SENSOR_DEVICE_ATTR(iout_oc_warn_limit, 0400, e27_raw_show, NULL, BIT(8) | E27_IOUT_OC_WARN);
static SENSOR_DEVICE_ATTR(status_byte, 0400, e27_raw_show, NULL, 0x78);
static SENSOR_DEVICE_ATTR(status_word, 0400, e27_raw_show, NULL, BIT(8) | 0x79);
static SENSOR_DEVICE_ATTR(status_vout, 0400, e27_raw_show, NULL, 0x7a);
static SENSOR_DEVICE_ATTR(status_iout, 0400, e27_raw_show, NULL, E27_STATUS_IOUT);
static SENSOR_DEVICE_ATTR(status_input, 0400, e27_raw_show, NULL, 0x7c);
static SENSOR_DEVICE_ATTR(status_temperature, 0400, e27_raw_show, NULL, 0x7d);
static SENSOR_DEVICE_ATTR(status_cml, 0400, e27_raw_show, NULL, 0x7e);
static SENSOR_DEVICE_ATTR(status_mfr_specific, 0400, e27_raw_show, NULL, 0x80);
static SENSOR_DEVICE_ATTR(read_vin, 0400, e27_raw_show, NULL, BIT(8) | E27_READ_VIN);
static SENSOR_DEVICE_ATTR(read_iin, 0400, e27_raw_show, NULL, BIT(8) | E27_READ_IIN);
static SENSOR_DEVICE_ATTR(read_vout, 0400, e27_raw_show, NULL, BIT(8) | E27_READ_VOUT);
static SENSOR_DEVICE_ATTR(read_iout, 0400, e27_raw_show, NULL, BIT(8) | E27_READ_IOUT);
static SENSOR_DEVICE_ATTR(read_temp1, 0400, e27_raw_show, NULL, BIT(8) | E27_READ_TEMP);
static SENSOR_DEVICE_ATTR(read_pin, 0400, e27_raw_show, NULL, BIT(8) | E27_READ_PIN);

static struct attribute *e27_register_attrs[] = {
	&sensor_dev_attr_operation.dev_attr.attr,
	&sensor_dev_attr_on_off_config.dev_attr.attr,
	&sensor_dev_attr_write_protect.dev_attr.attr,
	&sensor_dev_attr_vout_mode.dev_attr.attr,
	&sensor_dev_attr_frequency_switch.dev_attr.attr,
	&sensor_dev_attr_vout_ov_fault_response.dev_attr.attr,
	&sensor_dev_attr_vout_uv_fault_response.dev_attr.attr,
	&sensor_dev_attr_iout_oc_fault_limit.dev_attr.attr,
	&sensor_dev_attr_iout_oc_warn_limit.dev_attr.attr,
	&sensor_dev_attr_status_byte.dev_attr.attr,
	&sensor_dev_attr_status_word.dev_attr.attr,
	&sensor_dev_attr_status_vout.dev_attr.attr,
	&sensor_dev_attr_status_iout.dev_attr.attr,
	&sensor_dev_attr_status_input.dev_attr.attr,
	&sensor_dev_attr_status_temperature.dev_attr.attr,
	&sensor_dev_attr_status_cml.dev_attr.attr,
	&sensor_dev_attr_status_mfr_specific.dev_attr.attr,
	&sensor_dev_attr_read_vin.dev_attr.attr,
	&sensor_dev_attr_read_iin.dev_attr.attr,
	&sensor_dev_attr_read_vout.dev_attr.attr,
	&sensor_dev_attr_read_iout.dev_attr.attr,
	&sensor_dev_attr_read_temp1.dev_attr.attr,
	&sensor_dev_attr_read_pin.dev_attr.attr,
	NULL
};

static const struct attribute_group e27_register_group = {
	.name = "registers",
	.attrs = e27_register_attrs,
};

static const struct attribute_group *e27_groups[] = {
	&e27_function_group,
	&e27_register_group,
	NULL
};

static const struct hwmon_ops e27_hwmon_ops = {
	.is_visible = e27_visible,
	.read = e27_read,
	.read_string = e27_read_string,
	.write = e27_write,
};

static const struct hwmon_channel_info * const e27_channels[] = {
	HWMON_CHANNEL_INFO(in, HWMON_I_INPUT | HWMON_I_LABEL,
			   HWMON_I_INPUT | HWMON_I_LABEL),
	HWMON_CHANNEL_INFO(curr, HWMON_C_INPUT | HWMON_C_LABEL | HWMON_C_CRIT |
			   HWMON_C_CRIT_ALARM | HWMON_C_MAX | HWMON_C_MAX_ALARM,
			   HWMON_C_INPUT | HWMON_C_LABEL),
	HWMON_CHANNEL_INFO(temp, HWMON_T_INPUT),
	HWMON_CHANNEL_INFO(power, HWMON_P_INPUT | HWMON_P_LABEL),
	NULL
};

static const struct hwmon_chip_info e27_chip_info = {
	.ops = &e27_hwmon_ops,
	.info = e27_channels,
};

static int e27_probe(struct i2c_client *client)
{
	static const u8 expected_id[] = { 'T', 'I', 0x54, 0x4e, 0x27, 0 };
	u8 id[I2C_SMBUS_BLOCK_MAX];
	struct e27_data *data;
	struct device *hwmon;
	int ret;

	if (!i2c_check_functionality(client->adapter,
				     I2C_FUNC_SMBUS_BYTE_DATA | I2C_FUNC_SMBUS_WORD_DATA))
		return -EOPNOTSUPP;

	if (i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_READ_BLOCK_DATA)) {
		ret = i2c_smbus_read_block_data(client, E27_DEVICE_ID, id);
		if (ret < 0)
			return ret;
		if (ret != sizeof(expected_id) || memcmp(id, expected_id, sizeof(expected_id)))
			return dev_err_probe(&client->dev, -ENODEV,
					     "unexpected IC_DEVICE_ID\n");
	}

	ret = i2c_smbus_read_byte_data(client, E27_VOUT_MODE);
	if (ret < 0)
		return ret;
	if (ret != 0x97)
		return dev_err_probe(&client->dev, -ENODEV,
				     "unexpected VOUT_MODE %#x\n", ret);

	data = devm_kzalloc(&client->dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;
	data->client = client;
	mutex_init(&data->lock);

	hwmon = devm_hwmon_device_register_with_info(&client->dev, "tps544e27",
						     data, &e27_chip_info, e27_groups);
	return PTR_ERR_OR_ZERO(hwmon);
}

static const struct i2c_device_id e27_ids[] = {
	{ "tps544e27" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, e27_ids);

static const struct of_device_id e27_of_match[] = {
	{ .compatible = "ti,tps544e27" },
	{ }
};
MODULE_DEVICE_TABLE(of, e27_of_match);

static struct i2c_driver e27_driver = {
	.driver = {
		.name = "tps544e27",
		.of_match_table = e27_of_match,
	},
	.probe = e27_probe,
	.id_table = e27_ids,
};
module_i2c_driver(e27_driver);

MODULE_DESCRIPTION("TI TPS544E27 standalone hwmon driver");
MODULE_LICENSE("GPL");
