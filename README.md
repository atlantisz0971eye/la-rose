# La Rose

通用具身感知套件：Seeed XIAO ESP32S3 Sense + MPU6050 + 锂电池，通过 2.4G WiFi 和 MQTT 接入各个网页项目，并带一个本地后台。

架构与协议见 [ARCHITECTURE.md](ARCHITECTURE.md)。当前版本 v0.1：WiFi 与配网热点、本地后台、MQTT 上的状态 / IMU 数据 / 需求 / 指令、测试网页。

## 目录

```
firmware/larose/     主固件
firmware/imu_test/   独立的 IMU 接线测试
web/test/            协议测试网页
```

## 准备

1. 安装 Arduino IDE，并在开发板管理器里安装 `esp32 by Espressif Systems`（当前使用 3.3.12）。
2. 安装两个库：`PubSubClient`（2.8）和 `ArduinoJson`（7.4.3）。
3. 把 `firmware/larose/secrets.example.h` 复制为 `secrets.h`，填入：
   - 板子要连接的 2.4G 网络名称和密码
   - MQTT 板子账号（`larose-device`）的密码
   - 本地后台口令（至少 8 位）

`secrets.h` 不进 Git，不要把真实密码写进其他文件。

## 编译与烧录

用 Arduino IDE 打开 `firmware/larose/larose.ino`，开发板选 `XIAO_ESP32S3`，`USB CDC On Boot` 选 `Enabled`。

或者用命令行（在仓库根目录执行）：

```bash
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:CDCOnBoot=cdc firmware/larose
```

```bash
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn esp32:esp32:XIAO_ESP32S3:CDCOnBoot=cdc firmware/larose
```

上传失败并提示 `No serial data received` 时：拔掉 USB，按住板上的 B 键再插入，然后重新上传。

## 本地后台

板子启动后串口（115200）会打印设备 ID 和地址。电脑或手机连到同一个网络后打开：

```
http://<设备ID>.local
```

用户名 `admin`，密码是 `secrets.h` 里的 `ADMIN_PASS`。

板子 15 秒内连不上 WiFi 时会开启名为 `LaRose-xxxxxx` 的配网热点（密码同样是 `ADMIN_PASS`），连上后打开 `http://192.168.4.1` 修改 WiFi。热点 3 分钟无人连接会自动重启重试。

## 测试网页

```bash
python3 -m http.server 8791 --directory web/test
```

打开 `http://localhost:8791`，输入网页账号（`larose-web`）的密码并连接。设备上线后会自动出现在列表里，勾选"需要 IMU"即可看到实时曲线；取消勾选或关闭页面后，板子会在需求过期（最长 30 秒）后停止上报。

## 已知限制（v0.1）

- 本地后台使用 HTTP 基本认证，未加密，只应在自己的热点或可信网络内使用。
- 没有电量检测和睡眠省电。
- IMU "关闭"只是停止采样上报，传感器本身没有断电。
- 摄像头和麦克风尚未接入。
