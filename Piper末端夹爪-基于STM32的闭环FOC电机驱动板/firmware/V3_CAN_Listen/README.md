# V3 独立 CAN 接收验证

本固件仅验证 V3 接收 1 Mbps Classic CAN。FDCAN 运行在监听模式，PA12 不配置为发送功能，JP5 保持物理开路。电机桥始终关闭。串口沿用 J4 和 ESP32 中继，115200、8E1。

## 接线

1. 断电，拔掉 J2 电机线。V3 继续使用原先核验过的独立 24 V 限流电源。先核实 JP5 仍为开路。
2. 在 V3 实板上用通断档识别 J1 的小信号针。通到 U8.7 的是 CANH，通到 U8.6 的是 CANL。CAN 台架与 V3 共信号地。V21 插头的实物针位曾与 V3 不同，插接前逐线核对。用已正确端接的测试总线时，V3 作为支路，JP1 保持开路。
3. 台架需要发帧端和提供 ACK 的另一台正常 CAN 节点，V3 保持只听。仅凭发帧端加 V3 两个节点的通信超时，不能判定 V3 接收故障。

## 试验

关闭串口监视器后，用之前验证的方式让 V3 进入 BOOT，JP2 保持断开。在本目录执行 `powershell -ExecutionPolicy Bypass -File .\Flash-V3Can.ps1 -Port COM9`。随后复位正常运行，并执行 `powershell -ExecutionPolicy Bypass -File .\Monitor-V3Can.ps1 -Port COM9`。串口未及时打开时，可再次正常复位读取启动行。

1. 看到 `V3 CAN LISTEN 1M HSE8 8E1 | bridge off` 后，先记录无报文时的状态。
2. 在独立台架发送低速的标准数据帧，例如 ID `0x321`、DLC 8、数据 `11 22 33 44 55 66 77 88`，每秒约 5 帧。确认 V3 日志出现 `CAN RX=` 正计数、`LAST_STD=0x321 DLC=8 DATA=1122334455667788`，且 `FIFO_LOST=0`。停发后计数回到零。
3. `ID417`、`ID427` 是之后核对 PiPER J6 流量用的计数。串口每个统计周期只显示最后一帧，适用于低发帧率的台架检查。若日志出现 FIFO 丢失标志，可降低台架发帧频率再核对。

后续可用同一串口烧录方式切换至 [PiPER J6 自动版](../V3_PiPER_J6_Final/)。重新构建需要 Arm Compiler 6 和 LLVM 的 `ld.lld`、`llvm-objcopy`。默认从 PATH 查找工具，也可给 `Build-V3Can.ps1` 指定 `-ArmClang` 和 `-LlvmBin`。
