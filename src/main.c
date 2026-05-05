/*
 * SPI loopback test for the nRF5340 DK application core.
 *
 * Hardware loopback:
 *   Connect Arduino D11 / P1.13 / MOSI to Arduino D12 / P1.14 / MISO.
 */

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/services/hrs.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/random/random.h>

LOG_MODULE_REGISTER(spi_loopback, LOG_LEVEL_DBG);

#define SPI_LOOPBACK_NODE DT_ALIAS(spi_loopback)
#define BLE_CONNECTED_LED_NODE DT_ALIAS(ble_connected_led)
#define BLE_DISCONNECTED_LED_NODE DT_ALIAS(ble_disconnected_led)
#define LOOPBACK_DELAY K_SECONDS(1)

static const struct spi_dt_spec spi_loopback = SPI_DT_SPEC_GET(
	SPI_LOOPBACK_NODE,
	SPI_OP_MODE_MASTER | SPI_TRANSFER_MSB | SPI_WORD_SET(8));
static const struct gpio_dt_spec ble_connected_led =
	GPIO_DT_SPEC_GET(BLE_CONNECTED_LED_NODE, gpios);
static const struct gpio_dt_spec ble_disconnected_led =
	GPIO_DT_SPEC_GET(BLE_DISCONNECTED_LED_NODE, gpios);

static bool hrs_notify_enabled;

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(BT_UUID_HRS_VAL)),
};

static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
		sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void ble_led_set(bool connected)
{
	gpio_pin_set_dt(&ble_connected_led, connected ? 1 : 0);
	gpio_pin_set_dt(&ble_disconnected_led, connected ? 0 : 1);
}

static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err != 0) {
		LOG_ERR("BLE connection failed: 0x%02x %s",
			err, bt_hci_err_to_str(err));
		return;
	}

	ble_led_set(true);
	LOG_INF("BLE connected");
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	ble_led_set(false);
	LOG_INF("BLE disconnected: 0x%02x %s",
		reason, bt_hci_err_to_str(reason));
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};

static void hrs_ntf_changed(bool enabled)
{
	hrs_notify_enabled = enabled;
	LOG_INF("Heart rate notifications %s", enabled ? "enabled" : "disabled");
}

static struct bt_hrs_cb hrs_cb = {
	.ntf_changed = hrs_ntf_changed,
};

static void log_buffer(const char *name, const uint8_t *buf, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		LOG_DBG("%s[%u] = 0x%02x", name, (unsigned int)i, buf[i]);
	}
}

static int spi_loopback_once(uint32_t counter)
{
	uint8_t tx_buf[] = "SPI LOOPBACK TEST";
	uint8_t rx_buf[sizeof(tx_buf)] = { 0 };

	const struct spi_buf tx_spi_buf = {
		.buf = tx_buf,
		.len = sizeof(tx_buf),
	};
	const struct spi_buf rx_spi_buf = {
		.buf = rx_buf,
		.len = sizeof(rx_buf),
	};
	const struct spi_buf_set tx_set = {
		.buffers = &tx_spi_buf,
		.count = 1,
	};
	const struct spi_buf_set rx_set = {
		.buffers = &rx_spi_buf,
		.count = 1,
	};

	LOG_INF("SPI loopback transfer %u at %u Hz",
		counter, spi_loopback.config.frequency);
	LOG_INF("TX text: %s", tx_buf);
	log_buffer("tx", tx_buf, sizeof(tx_buf));

	int ret = spi_transceive_dt(&spi_loopback, &tx_set, &rx_set);

	if (ret != 0) {
		LOG_ERR("spi_transceive failed: %d", ret);
		return ret;
	}

	log_buffer("rx", rx_buf, sizeof(rx_buf));
	LOG_INF("RX text: %s", rx_buf);

	if (memcmp(tx_buf, rx_buf, sizeof(tx_buf)) != 0) {
		LOG_ERR("Loopback mismatch. Check MOSI-to-MISO jumper and pin routing.");
		return -EIO;
	}

	LOG_INF("Loopback OK");
	return 0;
}

static int ble_leds_init(void)
{
	int ret;

	if (!gpio_is_ready_dt(&ble_connected_led)) {
		LOG_ERR("Connected LED GPIO is not ready");
		return -ENODEV;
	}

	if (!gpio_is_ready_dt(&ble_disconnected_led)) {
		LOG_ERR("Disconnected LED GPIO is not ready");
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&ble_connected_led, GPIO_OUTPUT_INACTIVE);
	if (ret != 0) {
		LOG_ERR("Connected LED configure failed: %d", ret);
		return ret;
	}

	ret = gpio_pin_configure_dt(&ble_disconnected_led, GPIO_OUTPUT_ACTIVE);
	if (ret != 0) {
		LOG_ERR("Disconnected LED configure failed: %d", ret);
		return ret;
	}

	LOG_INF("BLE LEDs ready: LED0=disconnected, LED1=connected");
	return 0;
}

static int ble_hrs_start(void)
{
	int ret = bt_enable(NULL);

	if (ret != 0) {
		LOG_ERR("Bluetooth init failed: %d", ret);
		return ret;
	}

	LOG_INF("Bluetooth initialized");

	ret = bt_hrs_cb_register(&hrs_cb);
	if (ret != 0) {
		LOG_ERR("HRS callback registration failed: %d", ret);
		return ret;
	}

	ret = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1,
			      ad, ARRAY_SIZE(ad),
			      sd, ARRAY_SIZE(sd));
	if (ret != 0) {
		LOG_ERR("BLE advertising failed to start: %d", ret);
		return ret;
	}

	LOG_INF("BLE advertising as \"%s\"", CONFIG_BT_DEVICE_NAME);
	return 0;
}

static void ble_hrs_notify_random(void)
{
	uint8_t heart_rate = 60U + (sys_rand8_get() % 61U);
	int ret;

	if (!hrs_notify_enabled) {
		LOG_DBG("Heart rate notification skipped, no subscriber");
		return;
	}

	ret = bt_hrs_notify(heart_rate);
	if (ret != 0) {
		LOG_ERR("Heart rate notify failed: %d", ret);
		return;
	}

	LOG_INF("Heart rate sent: %u bpm", heart_rate);
}

int main(void)
{
	uint32_t counter = 0;
	int ret;

	LOG_INF("nRF5340 DK SPI loopback test starting");
	LOG_INF("SPI bus: %s", spi_loopback.bus->name);
	LOG_INF("Wire MOSI P1.13 / D11 to MISO P1.14 / D12");

	if (!spi_is_ready_dt(&spi_loopback)) {
		LOG_ERR("SPI bus %s is not ready", spi_loopback.bus->name);
		return 0;
	}

	ret = ble_leds_init();
	if (ret != 0) {
		return 0;
	}

	ret = ble_hrs_start();
	if (ret != 0) {
		return 0;
	}

	while (1) {
		(void)spi_loopback_once(counter++);
		ble_hrs_notify_random();
		k_sleep(LOOPBACK_DELAY);
	}

	return 0;
}
