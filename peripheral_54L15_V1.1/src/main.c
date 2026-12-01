/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/** @file
 *  @brief Nordic UART Bridge Service (NUS) sample
 */


#include <zephyr/types.h>
#include <soc.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/settings/settings.h>
#include <zephyr/drivers/watchdog.h>

#include <stdio.h>
#include <string.h>

#include "RS485_deal.h"
#include "zigbee_deal.h"
#include "dw3000_node.h"
#include "ledlight.h"

#include "nus_manage.h"
#include "peripheral_manage.h"
#include "central_manage.h"
#include "nus_central_scan.h"
#include "sensordeal.h"
#include "config.h"
#include "bma253_example.h"
#include "nfc_config_tag.h"
#include "build_info.h"

void error(void)
{
	while (true) {
		/* Spin for ever */
		k_sleep(K_MSEC(1000));
	}
}

#define WATCHDOG_TIMEOUT_MS              25000U
static const struct device *const watchdog = DEVICE_DT_GET(DT_ALIAS(watchdog0));
static int watchdog_init(void)
{
	static const struct wdt_timeout_cfg config = {
		.window = {
			.min = 0,
			.max = WATCHDOG_TIMEOUT_MS,
		},
		.callback = NULL,
		.flags = WDT_FLAG_RESET_SOC,
	};
	int channel_id;
	int err;

	if (!device_is_ready(watchdog)) {
		printk("Watchdog device is not ready\n");
		return -ENODEV;
	}

	channel_id = wdt_install_timeout(watchdog, &config);
	if (channel_id < 0) {
		printk("Failed to install watchdog timeout: %d\n", channel_id);
		return channel_id;
	}

	err = wdt_setup(watchdog, 0);
	if (err) {
		printk("Failed to start watchdog: %d\n", err);
		return err;
	}

	printk("Watchdog started with a %u ms timeout\n", WATCHDOG_TIMEOUT_MS);
	return channel_id;
}

int main(void)
{
	printk("build time is %s\n", BUILD_TIME_STR);

	int watchdog_channel = watchdog_init();
	if (watchdog_channel < 0) {
		return watchdog_channel;
	}

	nrfConfigInit();
	LedLightInit();

	Zigbee_deal_init();
	RS485_deal_init();
	
	dw3000_hw_node_init();

	int err = 0;
	nus_security_init();
	err = bt_enable(NULL);
	if (err) {
		error();
	}

	printk("[%s %d]Bluetooth initialized\n", __func__, __LINE__);

	if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}
	

	err = nus_peripheral_init();
	if (err) {
		printk("[%s %d]Failed to initialize peripheral (err: %d)\n", __func__, __LINE__, err);
		return 0;
	}

	err = nus1_central_init();
	if (err) {
		printk("[%s %d]Failed to initialize central service (err: %d)\n", __func__, __LINE__, err);
		return 0;
	}

	bt_central_scan_init();
	bt_centralscan_start();

	RS485_dealsetuartReceive();
	Zigbee_dealsetuartReceive();

	dw3000_node_run();

	nfc_config_tag_init();
	bma253_example_init();

	for (;;) {
		Function_of_indicator_lights();
		k_msleep(150);
		Sensor_Info_Respone_Interval();
		bma253_example_poll();
		sendAuthorTotag();
		if (wdt_feed(watchdog, watchdog_channel) != 0) 
		{
			printk("Watchdog feed failed\n");
			return -EIO;
		}
	}
}

