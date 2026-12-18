# RDK X5 语音聊天机器人

基于 TuyaOpen 的 your_chat_bot，面向 RDK X5、USB 麦克风及扬声器和 1024 × 600 显示屏。无须触摸屏。当前示例使用摄像头的音频设备，不提供视频问答。

## 源码结构

- config/X5_UI.config 选择板型、ALSA、SDL2 和 LVGL。
- src/x5 实现硬件注册、SDL 显示和按键采集。应用入口调用 x5_register_hardware，不替换 SDK 的 board_register_hardware。
- src/ces_ui 保存显示界面。src/app_chat_bot.c 初始化 TuyaOpen 对话流程。
- cmake/x5_linux.cmake 在平台未提供 X5 专用库时复用同平台的 AArch64 预编译库目录 Raspberry_Pi。交叉编译板型仍为 RDK_X5。Windows Git 未还原 ALSA 符号链接时，在工程构建目录生成本地链接副本。

## 构建

验证目标为 TuyaOpen e8db05df56b3500a12f5f78b644e51a6ae96cc33 和 TuyaOpen-ubuntu 47acd27cbbbb0ac9718b2711eb6309d84a8be1a2。初始化官方 SDK 和对应的 Linux 平台、子模块、AArch64 GCC 14.2 及 CMake 3.19 或更新版本。在应用根目录执行：

```sh
tos.py config choice -d -c X5_UI.config
tos.py build
```

IDE 外部示例的配置路径为 config/X5_UI.config。生成工程后检查 source/embedded/app_default.config 中的 RDK_X5、ALSA、SDL 和键盘输入。配置中的 PID 应与设备授权和目标产品一致。

## 在 X5 上运行

1. 使用桌面镜像，接入 USB 音频和屏幕。确认 ALSA 能识别录音及播放设备，SSH 用户能访问对应桌面会话。
2. 将 ELF 复制到独立目录。检查目标机的 glibc、libstdc++ 和 ALSA 依赖。若镜像需要配套运行库，先在板端准备。唤醒模型按配置放在用户目录的 tuyaopen_models 下。
3. 首次运行通过板端环境变量 X5_TUYA_UUID 和 X5_TUYA_AUTHKEY 传入每台设备的授权，后续读取板端存储。切勿提交设备密钥。仓库不包含运行库、模型或授权文件。
4. 前台运行时可用终端 S 键。SSH 终端不提供松开事件，键盘按住状态通过重复输入和 600 ms 超时模拟。

## 可选的板载 KEY

应用只接管名称为 gpio-keys、只上报 KEY_WAKEUP 的专用输入设备。运行期间独占该设备，退出自动释放。示例通过 SDK 按键框架处理按下和松开，默认按住说话模式的长按阈值为 400 ms。双击交给 SDK 切换模式。板端未授权时使用键盘。请在真机上验证按键和系统唤醒行为后再安排课堂演示。

如需开启，先核对 /proc/bus/input/devices 和用户的 gpio 组。将 tools/99-rdk-x5-chatbot.rules 复制到板端当前目录，然后在板上执行：

```sh
sudo install -m 0644 99-rdk-x5-chatbot.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=input --sysname-match='event*' --action=change
```

重新运行应用，查找 X5 KEY ready 日志。规则只授予 gpio 组对匹配节点的读取权限。删除这条规则并重启即可恢复。无需使用 root 身份运行聊天程序。

## 来源

源自 TuyaOpen 应用及 RDK X5 的板级适配，代码许可见 LICENSE。界面使用的 Lora、Manrope 和 Noto CJK 字体许可见 licenses。
