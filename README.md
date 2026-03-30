# tmp102-i2c-driver

A Linux kernel driver for the **TI TMP102** I2C temperature sensor, targeting Raspberry Pi. It integrates with the Linux hardware monitoring (`hwmon`) subsystem and exposes live temperature readings through sysfs.

```
$ cat /sys/class/hwmon/hwmon1/temp1_input
23562
```

Readings are in **millidegrees Celsius** — divide by 1000 for °C. Standard tools like `sensors` (from `lm-sensors`) work out of the box.

---

## Hardware

**Wiring — Raspberry Pi 40-pin header:**

| TMP102 Pin | Raspberry Pi Pin         |
|------------|--------------------------|
| VCC        | Pin 1 — 3.3V             |
| GND        | Pin 6 — GND              |
| SDA        | Pin 3 — GPIO 2 / I2C SDA |
| SCL        | Pin 5 — GPIO 3 / I2C SCL |
| ADD0       | Pin 6 — GND (address 0x48) |

> Tie ADD0 to VCC (pin 1) for address 0x49. Update `reg` in `tmp102-overlay.dts` to match.

---

## Requirements

- Raspberry Pi running **Raspberry Pi OS Bookworm** (64-bit recommended)
- Kernel headers: `sudo apt install raspberrypi-kernel-headers`
- Build tools: `sudo apt install build-essential`
- Device tree compiler: `sudo apt install device-tree-compiler`
- I2C tools (optional): `sudo apt install i2c-tools`

---

## Installation

### 1. Enable I2C

```bash
sudo raspi-config
# Interface Options → I2C → Enable
```

Or add `dtparam=i2c_arm=on` to `/boot/firmware/config.txt` and reboot.

### 2. Verify the sensor is visible

```bash
sudo i2cdetect -y 1
# Should show 0x48 in the grid
```

### 3. Build and install the device tree overlay

```bash
make dtbo
make install-overlay
# Then add to /boot/firmware/config.txt:
echo "dtoverlay=tmp102-overlay" | sudo tee -a /boot/firmware/config.txt
sudo reboot
```

### 4. Build and load the driver

```bash
make
sudo insmod tmp102.ko
dmesg | grep tmp102
```

Expected output:
```
tmp102 1-0048: TMP102 at 0x48, temperature: 23.562°C
```

### 5. Read the temperature

```bash
cat /sys/class/hwmon/hwmon*/temp1_input
# e.g. 23562  (= 23.562°C)
```

Or with lm-sensors:
```bash
sudo apt install lm-sensors
sensors
```

---

## Unloading

```bash
make uninstall
# or: sudo rmmod tmp102
```

---

## Files

| File | Description |
|------|-------------|
| `tmp102.c` | Kernel driver source |
| `tmp102-overlay.dts` | Device tree overlay source |
| `Makefile` | Build, install, and clean targets |

---

## How It Works

The driver implements the standard Linux I2C driver pattern:

1. **Device tree matching** — the `"ti,tmp102"` compatible string in the overlay links the hardware description to this driver.
2. **Probe** — on match, `tmp102_probe()` allocates private state, verifies the sensor responds, and registers with hwmon.
3. **sysfs attribute** — `SENSOR_DEVICE_ATTR` creates `temp1_input`; each read calls `i2c_smbus_read_word_swapped()` and converts the raw 12-bit two's-complement value to millidegrees.
4. **Cleanup** — all resources use `devm_` managed allocation; the kernel handles cleanup automatically on module removal.

---

## License

The kernel driver (`tmp102.c`) is licensed under **GPL-2.0**, as required for Linux kernel modules.  
All other files are licensed under the **MIT License** — see [LICENSE](LICENSE).
