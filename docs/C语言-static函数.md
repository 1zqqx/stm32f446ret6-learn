# C 语言中的 static 函数：链接属性与 STM32 工程实践

> **读者**：有 C 语言基础、正在用 STM32 HAL 写裸机程序的软件工程师
> **示例工程**：`f46ret6-learn-01`，以 [Core/Src/main.c](../Core/Src/main.c) 为例
> **一句话**：函数前的 `static` 不改变函数怎么执行，只改变函数**对谁可见**——把符号的链接属性从「外部」改成「内部」，只允许当前 `.c` 文件内的代码调用。

---

## 1. 先分清 `static` 的两种含义

`static` 在 C 里有两种完全不同的作用，取决于它修饰什么：

| 写法 | 位置 | 起作用的方式 | 含义 |
|---|---|---|---|
| `static void foo(void);` | 函数（文件作用域） | **链接属性** | 只有当前 `.c` 能调用，符号不导出 |
| `static int counter;`（文件作用域） | 全局变量 | **链接属性** | 只有当前 `.c` 能访问 |
| `static int counter;`（写在函数里） | 局部变量 | **存储期** | 只初始化一次，函数返回后值保留 |

本文只讨论第一种。第三种只是写法相同，和函数毫无关系，不要混淆。

---

## 2. `static` 函数到底改变了什么

### 2.1 链接属性：external → internal

C 的函数默认是 **external linkage**（外部链接）：

```c
void foo(void) { }   /* 默认：其他 .c 也可以通过 extern 声明调用 */
```

加 `static` 后变成 **internal linkage**（内部链接）：

```c
static void foo(void) { }   /* 只在本 .c 内可见 */
```

具体影响：

1. **作用域限制在翻译单元（translation unit，约等于一个 `.c` + 它包含的头文件）内**。本文件里的任何函数都能调用它，但其他 `.c` 即使写了 `extern void foo(void);` 也链接不到，最终报 `undefined reference to 'foo'`。
2. **不同 `.c` 可以各有同名 static 函数，互不冲突**。例如 `uart.c` 和 `spi.c` 都可以有 `static void init(void)`，链接器不会报重复定义。
3. **不污染全局符号表**。工程里几十个模块各自的小工具函数不会全挤在全局命名空间里，降低重名风险。

### 2.2 符号表里能看到差别：小写 `t` vs 大写 `T`

编译后用 `nm` 看目标文件，符号类型的**大小写**就代表链接属性：

| 符号 | 类型 | 含义 |
|---|---|---|
| `T` | 全局 text | external linkage 的函数 |
| `t` | 局部 text | internal linkage（static）的函数 |
| `D` / `d` | data | 已初始化全局变量（大小写同理） |
| `B` / `b` | bss | 未初始化全局变量 |
| `U` | undefined | 本文件引用、别处定义 |

本工程 `main.c.obj` 的实测输出：

```text
$ NM=~/.local/share/stm32cube/bundles/gnu-tools-for-stm32/14.3.1+st.2/bin/arm-none-eabi-nm
$ $NM -S build/Debug/CMakeFiles/f46ret6-learn-01.dir/Core/Src/main.c.obj | grep -E ' [Tt] '
00000000 0000000c T Error_Handler
00000000 00000078 T main
00000000 00000064 t MX_GPIO_Init
00000000 000000c0 T SystemClock_Config
```

`MX_GPIO_Init` 是小写 `t`（static），其余是大写 `T`。这正好对应第 3 节的分析。

> CMake 使用的是 STM32Cube 扩展自带的工具链，`nm` 一般不在 PATH 里，所以上面用 `NM` 变量指向 bundle 中的可执行文件（版本号以实际安装为准）。

### 2.3 给编译器更多优化空间

- 编译器能看到这个函数的**全部调用点**，因此更容易做内联、常量传播、删除死代码。外部链接的函数可能被其他目标文件调用，编译器不能假设「没人再用」。
- 定义了但没用的 static 函数，在 `-O2` 下通常会被直接删掉；同时 `-Wall` 会给出 `defined but not used [-Wunused-function]` 警告，帮你发现「写了没用的代码」。
- 注意：**static 不会让函数本身变快**。参数传递、栈帧、调用约定和普通函数完全一样；收益只来自「编译器知道所有调用者」带来的优化机会。

### 2.4 `static` 不改变的事情

- 不影响 ABI、参数传递、返回值
- 不影响能否调试（调试信息里仍保留函数符号）
- 不影响递归、可重入
- 一个 static 函数定义仍然只编译一份，不会复制进 Flash

---

## 3. 对照本工程：哪些函数该 static，哪些不该

`main.c` 里的函数正好覆盖了主要场景：

| 函数 | 当前链接属性 | 为什么 |
|---|---|---|
| `main` | 外部 | 启动文件 `Reset_Handler` 最后 `bl main`，必须能被外部引用 |
| `SystemClock_Config` | 外部（CubeMX 生成） | 目前只在 `main.c` 调用；CubeMX 按惯例生成非 static。理论上可以 static，但它位于生成区，不要手改 |
| `MX_GPIO_Init` | **static** | 只被 `main.c` 的 `main()` 调用；CubeMX 有意把它隐藏在本文件内 |
| `Error_Handler` | 外部 | 在 [main.h](../Core/Inc/main.h) 中声明，属于全工程的错误处理入口，其他生成模块也可能调用 |
| `assert_failed` | 外部 | `assert_param` 宏会在**每个**启用断言的 HAL `.c` 里展开，那些翻译单元都要链接到这个函数 |
| `SysTick_Handler` / `*_IRQHandler` | 外部 | 启动文件的向量表按名字引用它们（`.word SysTick_Handler`），static 会导致链接失败 |
| `HAL_MspInit` / `HAL_xxx_MspInit` | 外部 | HAL 库在别的翻译单元里调用（库内有 `__weak` 默认实现，用户在 `stm32f4xx_hal_msp.c` 覆盖） |
| `HAL_xxx_Callback` 用户回调 | 外部 | 要覆盖 HAL 库里的 `__weak` 默认实现，必须外部链接 |

`main.c` 里的声明也很能说明问题：

```c
void SystemClock_Config(void);          /* 外部 */
static void MX_GPIO_Init(void);         /* 文件私有 */
```

`main.h` 里则是对外导出的接口：

```c
void Error_Handler(void);
```

另外，`main.c` 里你自己写的 `sos_pattern` 是 `static const` 变量——那是「static 变量」的用法：文件作用域、内部链接，其他 `.c` 看不到它。

---

## 4. 判断规则（可以直接背）

写一个新函数时，按顺序问自己：

1. **只在当前 `.c` 文件里被调用吗？** → 加 `static`。（默认选择）
2. **需要给别的 `.c` 用吗？** → 不加 `static`，并在对应的 `.h` 里声明原型。
3. **是 `main` 吗？** → 必须外部（启动文件调用）。
4. **是中断服务函数（ISR）吗？** → 必须外部（启动文件向量表按名字引用）。
5. **是覆盖 HAL 的 `__weak` 函数/回调吗？** → 必须外部（弱符号替换只对全局符号生效）。
6. **是 `assert_failed` 这类被宏/库跨文件引用的钩子吗？** → 必须外部。
7. **函数体要写在头文件里、给多个 `.c` 用吗？** → 用 `static inline`，不要写裸露的定义。

一条经验：**默认 static，需要导出再放开**。这样可以避免「本来只想内部用的小函数，后来被别的模块偷偷依赖」的耦合。

很多编码规范也有同样要求，例如 MISRA C:2012 Rule 8.7：只在一个翻译单元中引用的函数和对象，不应定义为外部链接。

---

## 5. 常见坑

1. **给中断服务函数加 static** → 链接报错 `undefined reference to 'SysTick_Handler'`，因为启动文件引用的是外部符号。
2. **给 HAL 回调加 static** → 要么和头文件里的非 static 原型冲突（`static declaration follows non-static declaration`），要么覆盖不了库里的 `__weak` 实现，回调永远不执行。
3. **头文件里直接写函数定义（没有 `static inline`）** → 每个包含它的 `.c` 都生成一份定义，链接时 `multiple definition of 'foo'`。
4. **原型和定义的 static 不一致** → 编译错误：
   ```c
   static void foo(void);   /* 原型是 static */
   void foo(void) { }       /* 定义却没写 static → 报错 */
   ```
5. **想从别的 `.c` 里 `extern` 引用 static 函数** → 链接错误。static 函数的符号根本不导出，`extern` 声明救不了它。
6. **static 函数写了不用** → `-Wall` 下出现 `-Wunused-function` 警告；要么用起来，要么删掉。
7. **混淆 static 函数和 static 局部变量** → 前者是链接属性，后者是存储期，没有关系。

---

## 6. 动手验证

以下命令在项目根目录执行：

```bash
# 1. 编译
cmake --build --preset Debug

# 2. 看 main.c.obj 的符号（小写 t = static）
NM=~/.local/share/stm32cube/bundles/gnu-tools-for-stm32/14.3.1+st.2/bin/arm-none-eabi-nm
$NM -S build/Debug/CMakeFiles/f46ret6-learn-01.dir/Core/Src/main.c.obj | grep -E ' [Tt] '
```

再做一个实验：

1. 在 `main.c` 的 `USER CODE 0` 区加一个 `static void blink_once(void) { ... }`，在 `main()` 里调用；
2. 到另一个 `.c`（比如 `stm32f4xx_it.c`）里写 `extern void blink_once(void);` 并调用；
3. 编译会得到 `undefined reference to 'blink_once'`——这就是「内部链接」的直接证据；
4. 去掉 `static` 再编译，链接通过。

---

## 7. 小结

- `static` 函数 = **文件私有函数**：internal linkage，只在当前翻译单元可见。
- 主要收益：封装、避免重名、不污染全局符号、给编译器更多优化信息。
- 默认给「只在本文件用」的函数加 `static`；需要跨文件、被启动文件/库/回调引用时才放开。
- `main`、ISR、`__weak` 覆盖、`assert_failed` 这类函数**绝不能** static。
- 用 `nm` 看 `T`/`t` 可以随时确认链接属性。

---

## 参考

- ISO/IEC 9899（C11）§6.2.2 Linkages of identifiers
- MISRA C:2012 Rule 8.7
- GCC 手册：`-Wunused-function`、`static inline` 语义
- 本工程：[Core/Src/main.c](../Core/Src/main.c)、[Core/Inc/main.h](../Core/Inc/main.h)、[startup_stm32f446xx.s](../startup_stm32f446xx.s)
