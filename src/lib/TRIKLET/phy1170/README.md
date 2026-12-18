# PHY 1170 for the ESP32-C3 and ESP32-S3

`esp32c3/` and `esp32s3/` each hold `libphy.a` and `libbtbb.a`, Espressif's radio
libraries for that chip, vendored here unmodified. `scripts/phy1170.py` links them in
place of the framework's on the ESP32-C3 and ESP32-S3 triklet envs. The ESP32 keeps the
framework's PHY.

## Source

The `esp32c3/` and `esp32s3/` archives of
[esp-phy-lib](https://github.com/espressif/esp-phy-lib) at `e7463f7` ("update c3 s3
libphy, fix coex bug", PHY version 1170). ESP-IDF v4.4.8 pins `d05e614`, whose archives
for both chips are the same files. The script checks every archive's SHA-256 and refuses
any others.

## Why

ExpressLRS builds the ESP32 targets on Arduino core 2.0.17, which is ESP-IDF v4.4.7 with
PHY 1150. On 1150 the receiver's camera link often failed to connect with the controller
error 0x3E (connection failed to be established). Espressif's fixes between 1150 and 1170
are a BLE receive fault on the C3 and S3 (1160) and a coexistence fault (1170). On a C3
with only the archives swapped, 1150 hit 0x3E twice in 36 connects and 1170 not once in
72. A receiver with 1170 and the camera link at +9 dBm connected at the first attempt on
12 of 12 boots. The S3 takes the same commit's archives for the same faults; it is not
measured yet.

Only these two archives change. The BT controller and everything else stay at v4.4.7, a
pairing Espressif did not ship.

## Removal

Delete this folder and `scripts/phy1170.py` once ExpressLRS builds on ESP-IDF v4.4.8 or
later, which ships 1170 itself. The script refuses any framework other than core 2.0.17,
so a framework update fails the build until then.

## Licence

Copyright (C) 2015-2021 Espressif Systems. The archives are provided under the Apache
License 2.0, the licence of ESP-IDF, in `LICENSE`.
