# esp32-Audio-Record-Playback-System

基于 **ESP32-S3** 的录音 / 播放演示系统：用 **INMP441** 麦克风通过 I2S 录音，存成 WAV 文件写到 **SPIFFS** 分区，再通过 **MAX98357A** 功放把同一段音频播出来。

配合自定义分区表，4 MB 的 SPIFFS 足够存放约 2 分钟 16 kHz / 16 bit / 单声道的音频。

---

## 功能特性

- **录音**：INMP441 全向 MEMS 麦克风，16 kHz / 16 bit / 单声道，录 5 秒（时长可配置）
- **存储**：WAV 文件写入 SPIFFS（`/spiffs/record.wav`），文件头在录音结束后回填真实数据长度，可直接拷到电脑播放
- **播放**：读取 WAV 头并校验格式（PCM / 声道 / 采样率 / 位宽），再经 I2S 输出到 MAX98357A
- **LED 指示**：GPIO38 在录音和播放期间常亮，其余时间熄灭
- **健壮性**：I2S 读不到数据、文件打开/写入失败均会打日志并安全退出，不会死循环触发看门狗

---

## 硬件与接线

主控：ESP32-S3，I2S 使用 `I2S_NUM_0` 主模式，RX / TX 共用同一组 BCLK 与 WS。

| 信号 | GPIO | 说明 |
| --- | --- | --- |
| I2S BCLK | 15 | 位时钟（INMP441 与 MAX98357A 共用） |
| I2S WS | 16 | 声道选择 / 帧时钟（共用） |
| INMP441 DATA | 17 | 麦克风 SD → ESP32 `din` |
| MAX98357A DATA | 18 | ESP32 `dout` → 功放 DIN |
| LED | 38 | 录音 / 播放状态指示 |

其它接线：

- INMP441 的 `L/R` 引脚接 **GND**（选左声道，配合 WS 低电平采样）；`VDD` 接 3V3，`GND` 共地
- MAX98357A 的 `GAIN` 按需悬空或接电阻设置增益；喇叭接 `+` / `-`
- 两个模块与 ESP32 必须共地

> LED 默认按**高电平点亮**处理（`components/LED/led.h` 中有说明）；如果模块是低电平点亮，互换 `led_on()` / `led_off()` 里的电平即可。

---

## 运行流程

```
app_main
  ├── led_init() / led_off()
  ├── spiffs_init()         挂载 /spiffs（挂载失败自动格式化）
  ├── audio_i2s_init()      I2S0 主模式，RX/TX 双通道
  │
  ├── led_on()  → recorder_start("/spiffs/record.wav", 5)  → led_off()
  │                  先写 44 字节空 WAV 头 → 循环读 I2S → 写 PCM → 回填头
  ├── vTaskDelay(2000)      间隔 2 秒
  ├── led_on()  → player_start("/spiffs/record.wav")       → led_off()
  │                  读并校验 WAV 头 → 循环读 PCM → 写 I2S
  └── while(1)              演示结束，空转
```

录音时串口监视器每秒打印一次进度：

```
I (3120) RECORDER: Recording: 16000 / 80000 samples (20%)
...
I (8130) RECORDER: Recording finished!
I (8130) RECORDER: Audio data: 160000 bytes (80000 samples)
```

---

## 目录结构

```
.
├── CMakeLists.txt              # 顶层工程（project(19_vedio)）
├── partitions.csv              # 自定义分区表：factory 2 MB + spiffs 4 MB
├── main/
│   └── main.c                  # app_main：SPIFFS → I2S → 录音 → 播放
├── components/
│   ├── AUDIO_I2S/              # I2S 驱动（INMP441 RX + MAX98357A TX，32↔16 bit 转换）
│   ├── RECORDER/               # 录音 → 写 WAV 文件
│   ├── PLAYER/                 # 读 WAV 文件 → 播放
│   ├── WAV/                    # WAV 头结构体、创建/写/回填
│   └── LED/                    # GPIO38 LED 控制
└── .vscode/ .devcontainer/     # 开发环境配置
```

---

## 音频参数

| 参数 | 值 | 定义位置 |
| --- | --- | --- |
| 采样率 | 16000 Hz | `audio_i2s.h` `SAMPLE_RATE` |
| 位宽（PCM） | 16 bit | `AUDIO_BITS` |
| 声道数 | 1（单声道） | `AUDIO_CHANNELS` |
| I2S 硬件位宽 | 32 bit 槽位 | `audio_i2s.c`（INMP441 数据在 32 bit 帧内，软件转换为 int16） |
| 单次缓冲 | 512 采样点 | `AUDIO_I2S` 的 `I2S_IO_CHUNK`、录音/播放各 512 |
| 录音时长 | 5 秒 | `main.c` `RECORD_SECONDS` |

想改录音时长，改 `main.c` 里的 `RECORD_SECONDS` 即可（`总采样数 = SAMPLE_RATE × 秒数`，5 秒 = 80000 个采样点 = 160 KB）。

---

## 分区表

`partitions.csv`：

```
# Name,   Type, SubType, Offset,  Size,    Flags
nvs,      data, nvs,     0x9000,  0x6000,
phy_init, data, phy,     0xf000,  0x1000,
factory,  app,  factory, 0x10000, 0x200000,
spiffs,   data, spiffs,  0x210000,0x400000,
```

| 分区 | 大小 | 用途 |
| --- | --- | --- |
| nvs | 24 KB | 系统 NVS |
| phy_init | 4 KB | RF 校准数据 |
| factory | 2 MB | 应用程序 |
| spiffs | 4 MB | 录音文件存储 |

按 16 kHz / 16 bit / 单声道计算，4 MB SPIFFS 约可存 **2 分钟**音频。

---

## 编译与烧录

需要 **ESP-IDF v5.4**（`i2s_std` 新驱动 API，v4.x 不适用）。

```bash
# 1. 激活 ESP-IDF 环境（Windows: export.bat / PowerShell: export.ps1）

# 2. 编译
idf.py set-target esp32s3
idf.py build

# 3. 烧录并打开监视器
idf.py -p <你的串口> flash monitor
```

`-p` 后面填实际串口，Windows 上形如 `COM6`（设备管理器里查看），macOS 上形如 `/dev/cu.usbserial-xxxx`，Linux 上形如 `/dev/ttyUSB0`。

> `sdkconfig` / `sdkconfig.old` / `build/` 是本机构建产物，已在 `.gitignore` 中忽略；首次 `idf.py build` 会自动生成，无需从仓库拉取。

---

## 实现要点（踩坑记录）

都是实际调试中踩过并修掉的问题，供参考：

- **录音进度日志不打印**：原先用 `recorded_samples % SAMPLE_RATE == 0` 判断整秒，但每次读 512 个点、16000 不能被 512 整除，条件几乎永不成立。改为比较整秒数（`进度秒数 > 上次秒数`）后，监视器里能看到 0%→100% 的进度。
- **任务栈溢出崩溃**：`audio_i2s_read/write` 里 `int32_t temp_buffer[512]`（2 KB）加上录音/播放各自的 1 KB 缓冲，超过 `app_main` 默认 3584 字节的主任务栈，会出现 `A stack overflow in task main has been detected`。这些缓冲区已改为 `static`，不再占用栈空间。
- **开机会一直输出很响的杂音**：I2S TX 通道默认 `auto_clear = false`，没数据可发时 DMA 会反复重发缓冲区里的旧数据。打开 `chan_cfg.auto_clear = true` 后，空闲时自动发 0（静音）。
- **防止死循环卡死**：I2S 读不到或写不进数据（返回长度 0）时新增退出判断，避免死循环触发看门狗复位。
- **录音不再超时**：每次只读「剩余还需要」的采样数，最后一帧不再多读，录音长度严格等于设定秒数。
- **播放校验更完整**：新增声道数（`num_channels`）校验；格式、采样率、位宽不匹配时给出明确错误；并对 `data_size` 做越界钳制，防止外部 WAV 头虚报导致读越界。
- **完善错误处理**：WAV 头写入 / 回填现在返回并检查错误；文件打开失败会打印具体文件名；I2S 初始化失败会回收已申请的资源。

---

## 常见问题

**Q：想把录音文件拷到电脑上听？**
用 `esptool.py` 或 ESP-IDF 的 `spiffs` 工具把分区读出来（例如 `esptool.py -p <端口> read_flash 0x210000 0x400000 spiffs.bin`），再用 `mkspiffs` 解包；也可以改成通过串口把 PCM 数据直接吐出来。

**Q：播放时没有声音？**
先确认 MAX98357A 的 `SD`（关断）引脚没有被拉低、喇叭接线与供电正常；再看监视器里是否打印了 `Sample rate mismatch` 之类的格式不匹配错误——播放只接受 16 kHz / 16 bit / 单声道 PCM。

**Q：换成其他采样率？**
同时改 `audio_i2s.h` 里的 `SAMPLE_RATE` 即可（录音与播放共用该宏，播放校验也读它），并根据需要在 `main.c` 里调整录音时长。

---

## License

未指定。如需开源协议，可自行补充（MIT / Apache-2.0 等）。
