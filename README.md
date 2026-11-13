# La Rose

通用具身感知套件：Seeed XIAO ESP32S3 Sense + MPU6050 + 锂电池，通过 2.4G WiFi 和 MQTT 接入各个网页项目，并带一个本地后台。

架构与协议见 [ARCHITECTURE.md](ARCHITECTURE.md)。当前进度：v0.1 已完成（WiFi 与配网热点、本地后台、MQTT 上的状态 / IMU 数据 / 需求 / 指令、测试网页）；v0.2 进行中，摄像头可在本地后台拍照预览，也可由网页通过 MQTT 触发拍照并上传到设备网关，网关目前只在本地运行，尚未部署。

## 目录

```
firmware/larose/     主固件
firmware/imu_test/   独立的 IMU 接线测试
gateway/             设备网关（接收照片、调用视觉模型）和协议测试网页
```

## 准备

1. 安装 Arduino IDE，并在开发板管理器里安装 `esp32 by Espressif Systems`（当前使用 3.3.12）。
2. 安装两个库：`PubSubClient`（2.8）和 `ArduinoJson`（7.4.3）。
3. 把 `firmware/larose/secrets.example.h` 复制为 `secrets.h`，填入：
   - 板子要连接的 2.4G 网络名称和密码
   - MQTT 板子账号（`larose-device`）的密码
   - 本地后台口令（至少 8 位）
   - 可选：设备网关的地址和设备 token（不填则"拍照"指令会返回错误）

`secrets.h` 不进 Git，不要把真实密码写进其他文件。

## 编译与烧录

用 Arduino IDE 打开 `firmware/larose/larose.ino`，开发板选 `XIAO_ESP32S3`，`Tools` 菜单里 `USB CDC On Boot` 选 `Enabled`，`PSRAM` 选 `OPI PSRAM`（摄像头需要，不选则摄像头不可用）。

或者用命令行（在仓库根目录执行）：

```bash
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi firmware/larose
```

```bash
arduino-cli upload -p /dev/cu.usbmodem101 --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi firmware/larose
```

上传失败并提示 `No serial data received` 时：拔掉 USB，按住板上的 B 键再插入，然后重新上传。

## 本地后台

板子启动后串口（115200）会打印设备 ID 和地址。电脑或手机连到同一个网络后打开：

```
http://<设备ID>.local
```

用户名 `admin`，密码是 `secrets.h` 里的 `ADMIN_PASS`。

后台里可以查看设备状态和 IMU 读数、拍照和实时预览、手动开关功能、修改 WiFi。单张照片也可以直接访问 `http://<设备ID>.local/snapshot?size=VGA`（可选 `QVGA`、`VGA`、`SVGA`）。

板子 15 秒内连不上 WiFi 时会开启名为 `LaRose-xxxxxx` 的配网热点（密码同样是 `ADMIN_PASS`），连上后打开 `http://192.168.4.1` 修改 WiFi。热点 3 分钟无人连接会自动重启重试。

## 设备网关与测试网页

网关是一个独立的小项目，三个接口：

| 接口 | 调用方 | 作用 |
|---|---|---|
| `POST /api/media` | 板子（设备 token） | 上传一张 JPEG，返回媒体 ID |
| `GET /api/media/<id>` | 网页（网页 token） | 读取照片 |
| `POST /api/describe` | 网页（网页 token） | 让 Gemini 描述照片 |

本地运行：

```bash
cd gateway && npm install && npm run dev
```

配置在 `gateway/.env.local`（不进 Git，模板见 `.env.example`）：两个 token，以及可选的 `GEMINI_API_KEY`（在 Google AI Studio 里创建；默认模型 `gemini-4-hydrogen`，可用 `GEMINI_MODEL` 改）。没有配置 Blob 存储时，照片保存在 `gateway/.data/` 下，仅用于开发。

打开 `http://localhost:3210` 就是测试网页：

1. 输入网页账号（`larose-web`）的密码并连接，设备上线后会自动出现在列表里。
2. 勾选"需要 IMU"可看实时曲线；取消勾选或关闭页面后板子停止上报（异常断开时最长 30 秒后过期）。
3. 在"摄像头"一栏填入 `GATEWAY_WEB_TOKEN`，点"拍照"：网页发指令，板子拍照上传到网关，网页显示照片和 AI 描述。

板子要能访问网关：本地开发时 `secrets.h` 里的 `GATEWAY_URL` 填这台电脑的局域网地址（如 `http://192.168.0.6:3210`），板子和电脑须在同一网络。电脑的局域网地址变了要改这个值并重新烧录。

## 已知限制

- 本地后台使用 HTTP 基本认证，未加密，只应在自己的热点或可信网络内使用。
- 没有电量检测和睡眠省电。
- IMU "关闭"只是停止采样上报，传感器本身没有断电。
- 摄像头开机后一直保持初始化状态，不用时没有断电。
- 实时预览是连续请求单张照片，不是视频流，帧率较低。
- 网关尚未部署到 Vercel；Vercel Blob 存储那条代码路径没有运行过。
- 网页 token 由使用者在页面里手动输入，还没有登录机制。
- 麦克风尚未接入。
