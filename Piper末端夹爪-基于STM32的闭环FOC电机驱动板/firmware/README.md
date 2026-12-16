# V3 固件

| 用途 | 固件与源码 | 验证状态 |
|---|---|---|
| PiPER J6 自动转动 | [自动版](V3_PiPER_J6_Final/) · [V3_J6_FINAL.hex](V3_PiPER_J6_Final/V3_J6_FINAL.hex) | 上电自动建立目标基准，真实夹爪指令触发空载正反转。无需串口授权 |
| 独立 CAN 只听 | [CAN 诊断版](V3_CAN_Listen/) · [V3_CAN.hex](V3_CAN_Listen/V3_CAN.hex) | 1 Mbps Classic CAN 台架收到已知测试报文，电机桥保持关闭 |
| 串口转动和测角 | [运动与测角诊断](V3_Motor_Jog/) · [V3_JOG.hex](V3_Motor_Jog/V3_JOG.hex) | 旧版串口 90° 动作与 AS5600 单独读取已实测，整合版已构建，动态角度待验证 |

## 烧录与接线

V3 用独立 24 V 限流电源供电，烧录时断开 J2 电机线。已验证的串口中继为 ESP32 的 D17 TX 接 J4.3、D16 RX 接 J4.2、GND 接 J4.1。ESP32 由电脑 USB 供电，J4 只接信号和地。串口为 115200、8E1，示例端口为 COM9。

保持 JP2 断开，按住 SW1，点按并松开 SW2，再松开 SW1。到对应固件目录运行烧录脚本，等待 CubeProgrammer 回读校验完成，松开 SW1 后单按 SW2 启动。脚本中的 COM9 可按实物端口修改。安装路径不同可用脚本的 `-Programmer` 参数指定 CubeProgrammer。

PiPER 联调时保持 JP5 开路。断电后核对 J1 的 CANH 到 U8.7、CANL 到 U8.6、GND 到板地，PiPER 的 +24 V 不接入 V3 的独立电源。V3 作为已端接总线的支路时，JP1 保持开路。 [J1 转接与实测](../docs/V3_PiPER_J6台架联调_2026-12-16.md)

协议与早期调试参考 [V21 J6 点动固件](../../Piper末端夹爪-基于TMC2209的步进电机驱动板/firmware/V21_PiPER_J6_Auto_Jog/) 和 [V21 AS5600 检查固件](../../Piper末端夹爪-基于TMC2209的步进电机驱动板/firmware/V21_AS5600_Check/)。
