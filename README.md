# La Rose

通用具身感知套件：Seeed XIAO ESP32S3 Sense + MPU6050 + 锂电池，通过 2.4G WiFi 和 MQTT 接入各个网页项目，并带一个本地后台。

架构与协议见 [ARCHITECTURE.md](ARCHITECTURE.md)。当前进度：v0.1（WiFi 与配网热点、本地后台、MQTT 上的状态 / IMU 数据 / 需求 / 指令）和 v0.2（摄像头、设备网关、网页触发拍照、AI 描述、登录）已完成，网关部署在 Vercel。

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

修改 WiFi 时建议点"扫描附近的 WiFi"从列表里选，不要手打名称：名称必须逐字符一致，iPhone 热点名里的撇号（`’`）尤其容易打错。连接失败后，后台的 WiFi 设置一栏会显示原因（找不到网络 / 密码不正确）。

## 设备网关与测试网页

网关是一个独立的小项目，三个接口：

| 接口 | 调用方 | 作用 |
|---|---|---|
| `POST /api/media` | 板子（设备 token） | 上传一张 JPEG，返回媒体 ID |
| `GET /api/media/<id>` | 已登录的网页 | 读取照片 |
| `POST /api/describe` | 已登录的网页 | 让 Gemini 描述照片 |
| `GET / POST / DELETE /api/session` | 网页 | 查询登录状态、登录、退出 |

网页登录和 Alex Workspace 是同一种方式：输入访问口令，网关签发一个 30 天有效的会话 cookie（httpOnly、SameSite=Strict），并把 MQTT 网页账号交给已登录的页面。其他服务（非浏览器）可以改用 `GATEWAY_WEB_TOKEN` 作为 Bearer token 访问照片和描述接口。

本地运行：

```bash
cd gateway && npm install && npm run dev
```

配置在 `gateway/.env.local`（不进 Git，模板见 `.env.example`）：

- `GATEWAY_DEVICE_TOKEN`、`GATEWAY_WEB_TOKEN`：板子和其他服务用的 token。
- `GATEWAY_ACCESS_KEY`：网页登录口令，至少 20 位。`GATEWAY_SESSION_SECRET`：签名会话用，至少 32 位。
- `MQTT_WEB_HOST`、`MQTT_WEB_PORT`、`MQTT_WEB_USER`、`MQTT_WEB_PASS`：发给已登录网页的 MQTT 账号。
- 可选的 `GEMINI_API_KEY`（在 Google AI Studio 里创建；默认模型 `gemini-4-hydrogen`，可用 `GEMINI_MODEL` 改）。
- 可选的 `MEDIA_RETENTION_DAYS`：照片保留天数，默认 7，填 0 表示永久保留。每次有新照片上传时，网关顺带删除过期的照片。没有配置 Blob 存储时，照片保存在 `gateway/.data/` 下，仅用于开发。

打开 `http://localhost:3210` 就是测试网页（La Rose 控制台）。页面按协议分成三块：顶部是设备总览（电量、信号、固件、IMU 实测和各能力是否在用）；中间是感知层和媒体层；底部是"协议与调试"，显示本页正在发出的需求报文、板子上实际生效的全部需求，以及消息日志。

1. 输入访问口令登录，页面会自动连接 MQTT，设备上线后出现在列表里。刷新页面不用重新登录。
2. 打开"需要 IMU"可看实时曲线；关掉开关或关闭页面后板子停止上报（异常断开时最长 30 秒后过期）。"模拟异常断开"按钮会停止续期但不通知板子，用来验证过期机制，页面会显示板子实际隔了多久停止。
3. 在"环境感知"一栏打开开关：板子每隔几秒在本地把画面和声音算成四个数再上报（相对亮度、估算色温、相对响度、主频率），画面和声音本身不发出来，流量很小。
4. "媒体总开关"每次开机默认关闭。实时画面和拍照都要先在这里开启（10、30 或 60 分钟，到时间自动关回）。也可以在板子后台里禁止从网页远程开启。
5. 在"实时画面"一栏打开开关：板子通过 MQTT 持续推送画面，不保存、不经过 AI。可选尺寸、帧率和自动停止时间，页面会显示实际帧率和流量占用。关闭页面或关掉开关后板子停止推送。
6. 在"拍照与 AI 描述"一栏点"拍照"：网页发指令，板子拍一张上传到网关，网页显示照片和 AI 描述。这和实时画面是两个独立的接口。

板子要能访问网关：本地开发时 `secrets.h` 里的 `GATEWAY_URL` 填这台电脑的局域网地址（如 `http://192.168.0.6:3210`），板子和电脑须在同一网络。电脑的局域网地址变了要改这个值并重新烧录。

## 已知限制

- 本地后台使用 HTTP 基本认证，未加密，只应在自己的热点或可信网络内使用。
- 电量是估算值，不是测量值。板子没有把电池电压接到任何引脚，固件按各工作状态的典型耗电（Seeed 公布的数据：WiFi 工作约 110 mA，摄像头推流约 155 mA）从"充满"那一刻起累加。需要在充满后点一次"电池已充满"；用充电头充电时板子察觉不到，估算不会回升；只有 USB 连着电脑时才按充电（假定 50 mA）计算。
- 唯一真实的低电量信号是"低电压重启"次数：供电跌到让芯片重启时会记录一次。
- 没有睡眠省电。
- IMU "关闭"只是停止采样上报，传感器本身没有断电。
- 摄像头开机后一直保持初始化状态，不用时没有断电。
- 实时预览是连续请求单张照片，不是视频流，帧率较低。
- 过期照片只在有新照片上传时才清理，长时间不拍照则旧照片会一直留着。
- 环境感知的数值都未经校准。亮度是把画面亮度除以曝光时间和增益得到的相对值（对数刻度），不是勒克斯，并且只支持 OV3660 / OV5640 传感器；色温是在固定日光白平衡下按画面平均颜色估算的，画面里有大片有色物体时会偏；响度是相对于麦克风满量程的分贝，不是声压级；主频率只在有明显音调时给出。
- 环境感知和实时画面同时开启时不提供色温。
- 板子本地后台的拍照预览不受媒体开关限制（它需要同一网络和后台口令）。
- 实时画面走 MQTT，会消耗 EMQX 的流量额度（上下行都计入）。320×240、2 帧/秒时每小时约几十 MB，免费额度每月 1 GB。
- 实时画面开启时，IMU 采样的间隔抖动会变大，因为拍一帧要占用主循环几十毫秒。
- IMU 采样由主循环驱动，平均速率准确，但单个采样间隔会有几毫秒到几十毫秒的抖动。
- 登录接口没有限制尝试次数，安全性依赖访问口令足够长。
- 其他域名下的网页项目还不能用会话登录（cookie 不跨站），接入方式待 JS SDK 阶段确定。
- 麦克风尚未接入。
