# f46ret6-learn-01

基于 **STM32F446RET6** 的裸机学习工程。工程由 STM32CubeMX 生成，使用 **CMake + Ninja + GNU Arm Embedded（arm-none-eabi-gcc）** 构建，VS Code + clangd 作为编辑与代码索引环境。

- MCU：STM32F446RET6（Cortex-M4F，512 KB Flash / 128 KB SRAM，LQFP64）
- 当前功能：`HAL_Init()` → 配置 HSI 16 MHz 系统时钟 → 空主循环（后续外设通过 CubeMX 添加）
- 固件包：STM32Cube FW_F4 V1.28.3

---

## 目录结构

```
.
├── Core/                       # 应用代码（CubeMX 生成）
│   ├── Inc/                    # main.h、stm32f4xx_hal_conf.h（HAL 模块开关）、stm32f4xx_it.h
│   └── Src/                    # main.c、stm32f4xx_it.c（中断服务）、stm32f4xx_hal_msp.c（外设底层初始化）、
│                               # system_stm32f4xx.c（系统时钟）、sysmem.c / syscalls.c（newlib 系统调用桩）
├── Drivers/                    # ST 官方库（CubeMX 复制，勿手动修改）
│   ├── CMSIS/                  # Cortex-M4 内核头文件、设备头文件 stm32f446xx.h
│   └── STM32F4xx_HAL_Driver/   # HAL 驱动源码（Src/）与头文件（Inc/、Inc/Legacy/）
├── cmake/
│   ├── gcc-arm-none-eabi.cmake # GCC 交叉编译工具链文件（当前使用）
│   ├── starm-clang.cmake       # ST ARM clang 工具链文件（备选）
│   └── stm32cubemx/            # CubeMX 生成的构建脚本：源文件清单、宏定义、include 路径
├── build/                      # 构建输出（被 .gitignore 忽略）；按 preset 编译时实际位于 build/Debug、build/Release
├── .vscode/                    # 编辑器配置：clangd 格式化、CMake Tools、文件排除等
├── .settings/                  # STM32 VS Code 扩展的工程元数据（设备型号、工具链 bundle 记录）
├── .claude/                    # 本机 Claude Code 权限配置（与固件无关）
├── .cache/                     # clangd 索引缓存（可删除，会自动重建）
├── startup_stm32f446xx.s       # 启动文件：中断向量表、复位入口、调用 SystemInit / main
├── STM32F446xx_FLASH.ld        # 链接脚本：Flash 512 KB、RAM 128 KB 的段布局
├── CMakeLists.txt              # 顶层构建入口（可手工添加源文件/库）
├── CMakePresets.json           # Debug/Release 预设，指定工具链文件与构建目录
├── f46ret6-learn-01.ioc        # CubeMX 工程文件（引脚、时钟、外设配置的图形化定义）
├── .mxproject                  # CubeMX 生成的文件依赖清单（自动生成，勿改）
├── .clang-format               # C/C++ 代码格式化规则（保存时由 clangd 调用）
├── compile_commands.json       # 符号链接 → build/Debug/compile_commands.json，供 clangd 使用
└── .gitignore                  # 忽略 build/、mx.scratch，保留 .settings/
```

### 需要重点了解的几个部分

| 路径 | 说明 |
|---|---|
| `Core/Inc/stm32f4xx_hal_conf.h` | HAL 模块裁剪开关（`HAL_xxx_MODULE_ENABLED`），由 CubeMX 维护 |
| `Core/Src/main.c` | 用户代码写在各 `/* USER CODE BEGIN ... END */` 区块内，重新生成代码时会被保留 |
| `cmake/stm32cubemx/CMakeLists.txt` | 每次 GENERATE CODE 都会重写，**不要手改**；自定义源文件加到顶层 `CMakeLists.txt` |
| `build/Debug/` | Debug 构建目录：`.elf`、`.map`、`compile_commands.json` 都在这里 |
| `compile_commands.json` | clangd 的编译数据库；`build/Debug` 变化后需重新指向（见下文） |

---

## 工具链

| 组件 | 版本 | 位置 / 说明 |
|---|---|---|
| STM32CubeMX | 6.18.1 | `/data/STM32CubeMX6181`，用于修改 `.ioc` 并重新生成代码 |
| STM32Cube FW_F4 | V1.28.3 | HAL 驱动来源（`Drivers/` 即由它复制而来） |
| CMake | 3.28.3 | `/usr/bin/cmake` |
| Ninja | 1.11.1 | `/usr/bin/ninja` |
| arm-none-eabi-gcc | 13.2.1 | `/usr/bin/arm-none-eabi-gcc`（Ubuntu 包 `gcc-arm-none-eabi`） |
| arm-none-eabi-objcopy/size | 随 binutils 安装 | `/usr/bin` |
| STM32CubeProgrammer CLI | 2.23.0 | `~/.local/share/stm32cube/bundles/programmer/2.23.0/bin/STM32_Programmer_CLI` |
| ST-LINK GDB Server | ST bundle | `~/.local/share/stm32cube/bundles/stlink-gdbserver/` |
| arm-none-eabi-gdb | 14.3.1+st.2 | `~/.local/share/stm32cube/bundles/gnu-gdb-for-stm32/14.3.1+st.2/bin/` |
| clangd | VS Code 扩展 | 通过 `compile_commands.json` 提供跳转、补全、诊断 |

> 注：`.settings/bundles.store.json` 中记录的工具链是 ST 的 `gnu-tools-for-stm32 14.3.1`，但该 bundle 目前并未实际安装；命令行编译使用的是系统 apt 安装的 GCC 13.2.1，两者都可正常构建 F4 HAL。

---

## 编译

### 1. 配置（首次或 CMakeLists.txt 变更后）

```bash
cmake --preset Debug
```

### 2. 编译

```bash
cmake --build --preset Debug
```

产物：

```
build/Debug/f46ret6-learn-01.elf    # 可执行文件，用于烧录/调试
build/Debug/f46ret6-learn-01.map    # 链接映射，用于分析内存布局
```

构建结束会打印占用：

```
Memory region   Used Size  Region Size  %age Used
       RAM:       1584 B     128 KB      1.21%
     FLASH:       5508 B     512 KB      1.05%
```

### 3. Release 构建

```bash
cmake --preset Release
cmake --build --preset Release
```

### 4. 清理

```bash
cmake --build --preset Debug --target clean
# 或彻底清理
rm -rf build
```

### ⚠️ 不要直接使用 `cmake -S . -B build`

CubeMX 生成的项目**没有**在 `CMakeLists.txt` 里指定工具链，工具链文件只写在 `CMakePresets.json` 中。直接 `cmake -S . -B build` 会让 CMake 选用主机的 `/usr/bin/cc`，编译时报：

```
no such instruction: `isb 0xF'
no such instruction: `sev'
```

（因为用 x86 汇编器去编译 Cortex-M4 代码）。如果确实想手动指定构建目录：

```bash
cmake -S . -B build -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake \
      -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
```

### 5. 生成 .bin / .hex（可选）

```bash
arm-none-eabi-objcopy -O binary build/Debug/f46ret6-learn-01.elf build/Debug/f46ret6-learn-01.bin
arm-none-eabi-objcopy -O ihex   build/Debug/f46ret6-learn-01.elf build/Debug/f46ret6-learn-01.hex
```

### 6. clangd 索引

- 编译数据库由 CMake 生成在 `build/Debug/compile_commands.json`
- 项目根目录的 `compile_commands.json` 是指向它的符号链接：

```bash
ln -sfn build/Debug/compile_commands.json compile_commands.json
```

- 若 VSCode 中仍有头文件红波浪线，执行 `Ctrl+Shift+P → clangd: Restart language server`

---

## 烧录到 STM32F446RE

### 硬件准备

- ST-Link V2/V3 调试器（Nucleo 板载 ST-Link 可直接用 USB 连接）
- 外部 ST-Link 接线：

| ST-Link | 目标板 |
|---|---|
| SWDIO | PA13 |
| SWCLK | PA14 |
| GND | GND |
| 3V3 | 3V3（目标板自供电时可不接） |
| NRST（可选） | NRST |

- BOOT0 拉低（从 Flash 启动）
- 插上 USB 后可用 `lsusb` 确认，应出现 `STMicroelectronics ST-LINK`（VID `0483`）

### USB 权限（首次）

**典型症状**：串口 `/dev/ttyACM0` 能正常出现，但烧录时报：

```
libusb: error [get_usbfs_fd] libusb couldn't open USB device /dev/bus/usb/003/005, errno=13
libusb: error [get_usbfs_fd] libusb requires write access to USB device nodes
```

这不是烧录命令写错了。`ttyACM0` 是 ST-Link 的虚拟串口（CDC ACM，系统默认规则把它归入 `dialout` 组），而 SWD 烧录是 CubeProgrammer 通过 libusb 直接打开 **USB 原始设备节点**，需要该节点对当前用户可写。两者是独立通路，**串口能用不代表能烧录**。

当前用户已在 `plugdev` 组，缺的只是把 ST-Link 节点归到 `plugdev` 的 udev 规则。任选一种方式安装。

**方式 A：安装 ST 的规则包**（会显示 ST SLA0048 许可证，需输入 `y` 确认）：

```bash
# 不要用 apt install：apt 调用 dpkg 时 preinst 的交互提示拿不到有效输入，
# 许可证会默认回答 N，导致安装中止（dpkg-pre-installation script 返回 1）
sudo dpkg -i ~/.local/share/stm32cube/bundles/stlink-udev-rules/1.0.3-3+st.3/bin/st-stlink-udev-rules-1.0.3-3-linux-all.deb
# 看到 "I ACCEPT (y) / I DO NOT ACCEPT (N)" 时输入 y

# 或在非交互环境安装（等同于接受该许可证）：
# sudo env LICENSE_ALREADY_ACCEPTED=1 dpkg -i <上面这个 deb 的路径>
```

**方式 B：不装 deb，手写等价的单条规则**（覆盖 ST-LINK/V2-1，即 Nucleo 板载 ST-Link）：

```bash
echo 'SUBSYSTEMS=="usb", ATTRS{idVendor}=="0483", ATTRS{idProduct}=="374b", MODE="660", GROUP="plugdev", TAG+="uaccess", ENV{ID_MM_DEVICE_IGNORE}="1", SYMLINK+="stlinkv2-1_%n"' \
  | sudo tee /etc/udev/rules.d/49-stlinkv2-1.rules
```

方式 A/B 之后重新加载规则：

```bash
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=usb --action=add
```

**必须重新插拔一次 USB**——udev 权限和 ACL 在设备接入时应用，`trigger` 不一定能补齐。

验证（均不需要 sudo）：

```bash
lsusb -d 0483:                      # 应显示 ST-LINK/V2.1
ls -l /dev/bus/usb/003/xxx          # 期望 "root plugdev"、权限 crw-rw----（末尾 + 表示 uaccess ACL）
getfacl /dev/bus/usb/003/xxx        # 应能看到 user:<你的用户名>:rw-

PROG=~/.local/share/stm32cube/bundles/programmer/2.23.0/bin/STM32_Programmer_CLI
$PROG -l                            # 应列出 ST-Link 序列号与固件版本
```

> 重新插拔后 USB 设备号会变化（例如 `003/005` → `003/007`），按 `lsusb` 的实际输出查看，不要硬编码。
>
> 若使用其它型号的调试器，把规则中的 `idProduct` 换成对应 PID（ST-Link/V2 为 `3748`，ST-Link/V3 为 `374e` 等），或直接安装方式 A 的 deb（已包含全部型号）。

### 方式一：STM32CubeProgrammer CLI（命令行）

```bash
PROG=~/.local/share/stm32cube/bundles/programmer/2.23.0/bin/STM32_Programmer_CLI

# 列出已连接的 ST-Link
$PROG -l

# 烧录 ELF（自动按段地址写入）+ 校验 + 复位运行
$PROG -c port=SWD -w build/Debug/f46ret6-learn-01.elf -v -rst
```

常用参数：

| 参数 | 含义 |
|---|---|
| `-c port=SWD` | 通过 SWD 连接目标 |
| `-w <file> [addr]` | 写入文件；`.bin` 需要显式给地址 |
| `-v` | 写入后校验 |
| `-rst` | 烧录完成后复位 |
| `-e all` | 全片擦除 |
| `-l` | 列出已连接的调试器 |

烧录 `.bin` 时需指定 Flash 起始地址：

```bash
$PROG -c port=SWD -w build/Debug/f46ret6-learn-01.bin 0x08000000 -v -rst
```

### 方式二：VS Code 中直接调试/下载

1. 在 VS Code 中打开项目根目录，启用 STM32Cube 的 ST-Link GDB Server 扩展并连接板子。
2. 在**运行和调试**中选择 **STM32Cube: Launch ST-Link GDB Server**，按 `F5`。
3. 项目的 [launch.json](.vscode/launch.json) 会先运行 [tasks.json](.vscode/tasks.json) 中的 CMake Debug 任务，再将 `build/Debug/f46ret6-learn-01.elf` 烧录到板子、校验并停在 `main`。

再次按 `F5` 可以继续运行到源码中的断点。

> 没有 ST-Link 时，也可将 BOOT0 拉高、通过 USB DFU 用 STM32CubeProgrammer 烧录，烧完再把 BOOT0 拉低复位。

---

## 修改工程配置的正确流程

1. 用 STM32CubeMX 打开 `f46ret6-learn-01.ioc`
2. 配置引脚 / 时钟 / 外设，Project Manager 中确认 **Toolchain/IDE = CMake**
3. 点击 **GENERATE CODE**
4. 回到命令行重新构建：

```bash
cmake --preset Debug
cmake --build --preset Debug
```

注意事项：

- 自己的代码只写在 `/* USER CODE BEGIN ... */` 与 `/* USER CODE END ... */` 之间
- 不要修改 `Drivers/`、`cmake/stm32cubemx/`、`.mxproject`，这些会被重新生成覆盖
- 新增用户源文件时，改顶层 `CMakeLists.txt` 的 `target_sources(...)`

---

## 常见问题

| 现象 | 原因与处理 |
|---|---|
| `stm32f4xx_hal.h: file not found` | 缺少 `Drivers/` 或 clangd 没有编译数据库。确认 `Drivers/` 存在并重新生成 `compile_commands.json`，然后重启 clangd |
| 编译报 `no such instruction: 'isb 0xF'` | 用了主机 x86 编译器。改用 `cmake --preset Debug`，不要直接 `cmake -S . -B build` |
| `CMake Error: ... CMAKE_C_COMPILER not found` | 未安装 `arm-none-eabi-gcc`：`sudo apt install gcc-arm-none-eabi` |
| `libusb ... errno=13` / `libusb requires write access to USB device nodes` | USB 设备节点权限不足（与 `ttyACM0` 是否正常无关）。按 [USB 权限（首次）](#usb-权限首次) 安装 udev 规则，然后重新插拔 USB |
| `No STM32 target found` / 无法连接 | 检查 SWD 接线、BOOT0、供电；确认 udev 规则已生效（`STM32_Programmer_CLI -l` 能识别 ST-Link） |
| 烧录后程序不运行 | 确认烧录地址为 `0x08000000`（ELF 自动处理）、BOOT0=0、复位一次 |
| clangd 提示与编译结果不一致 | 重启 clangd；确认根的 `compile_commands.json` 指向 `build/Debug/compile_commands.json` |

---

## 参考

- STM32CubeF4 固件包：<https://github.com/STMicroelectronics/STM32CubeF4>
- STM32CubeMX：<https://www.st.com/en/development-tools/stm32cubemx.html>
- STM32CubeProgrammer：<https://www.st.com/en/development-tools/stm32cubeprog.html>
- 芯片数据手册与参考手册：STM32F446RE（RM0390 / DS10693）

---

## 学习笔记（docs/）

- [01 · 从软件到硬件：认识 STM32F446 与第一个工程](docs/01-STM32F446-入门指南.md)
- [02 · GPIO 深入：输入、按键、外部中断与复用功能](docs/02-STM32F446-GPIO深入.md)
- [附 · C 语言中的 static 函数：链接属性与 STM32 工程实践](docs/C语言-static函数.md)
