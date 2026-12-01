# 19_vedio — ESP32-S3 录音/播放示例

基于 **ESP-IDF 5.4**（目标芯片 esp32s3），VSCode + C/C++ 开发。

## 功能

- INMP441 麦克风 I2S 录音（16kHz / 16bit / 单声道）
- MAX98357A 功放 I2S 播放
- SPIFFS 存储 WAV 文件（`/spiffs/record.wav`）
- GPIO38 LED 状态指示（录音/播放时点亮）

## 硬件连接

| 信号 | GPIO |
| --- | --- |
| I2S BCLK | 15 |
| I2S WS | 16 |
| INMP441 DATA | 17 |
| MAX98357A DATA | 18 |
| LED | 38 |

> 注意：INMP441 的 L/R 引脚需接地（选择左声道，配合 WS 低电平采样）。

## 构建与烧录

```bash
idf.py build
idf.py -p COM6 flash monitor   # 端口按实际修改
```

## 分区表

`partitions.csv`（自定义分区表）：

- `factory`：2 MB（App）
- `spiffs`：4 MB（录音文件存储）

## 代码结构

```
main/                    # 主程序：SPIFFS → I2S → 录音 → 播放
components/
  AUDIO_I2S/             # I2S 驱动（INMP441 RX + MAX98357 TX）
  RECORDER/              # 录音 → WAV 文件
  PLAYER/                # 播放 WAV 文件
  WAV/                   # WAV 头封装
  LED/                   # GPIO38 LED 控制
```

## 修复记录

- **录音进度日志不再刷不出来**：原来用 `recorded_samples % SAMPLE_RATE == 0` 判断，
  因为每次读 512 个点、而 16000 不能被 512 整除，这个条件几乎永远不成立。
  改为按整秒比较（`进度秒数 > 上次秒数`），现在监视器里能看到 0%→100% 的进度。
- **修复潜在的栈溢出崩溃**：`audio_i2s_read/write` 里的 `int32_t temp_buffer[512]`（2KB）
  加上录音/播放各自的 1KB 缓冲区，超过 `app_main` 默认 3584 字节的主任务栈，
  可能在监视器里出现 `A stack overflow in task main has been detected`。
  这些缓冲区已改为 `static`，不再占用栈空间。
- **防止死循环 / 卡死**：当 I2S 读不到或写不进数据时（返回长度 0），
  新增退出判断，避免死循环触发看门狗复位。
- **录音不再超时**：每次只读「剩余需要」的采样数，最后一帧不再多读，
  录音长度严格等于设定秒数。
- **播放校验更完整**：新增声道数（`num_channels`）校验；
  格式/采样率/位宽不匹配时给出明确错误。
- **完善错误处理**：WAV 头写入 / 头部回写现在返回并检查错误；
  文件打开失败会打印具体文件名；I2S 初始化失败会回收已申请的资源。
