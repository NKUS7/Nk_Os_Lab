# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab 6: [调度器框架与 Round Robin 调度] |
| **小组成员** | 2410796-艾思奇、2412806-阳雨洁 |
| **完成日期** | 2026-12-17 |

### 小组分工

| 成员 | 负责的练习/模块 |
|------|----------------|
| 2410796-艾思奇 | 功能模块三， Challenge 1 |
| 2412806-阳雨洁 | 功能模块一、功能模块二 |

---

## 一、实验目的

1. 理解 Lab 6 调度器框架：`struct sched_class`、`struct run_queue` 如何把“调度机制”与“调度策略”分离。
2. 掌握进程控制块中调度相关字段的初始化方式，使新进程能够安全进入调度框架。
3. 理解时钟中断如何通过 `sched_class_proc_tick()` 把时钟节拍交给当前调度类，以及 `need_resched` 在延迟调度中的作用。
4. 实现 Round Robin（时间片轮转）调度器，掌握运行队列的链表维护、时间片递减与耗尽后的重调度。
5. 理解 Lab 5 与 Lab 6 在进程唤醒、调度器初始化和运行队列结构上的差异。
6. 了解 RR 与 Stride 调度器的差异，以及调度算法切换和多核扩展的基本思路。

---

## 二、实验环境

| 成员 | AI 编程工具 | 底层模型 | 备注 |
|------|------------|---------|------|
| 2410796-艾思奇 | vscode的codex插件 | [DeepSeek-V4-Flash] | 无 |
| 2412806-阳雨洁 | vscode的claude插件 | [DeepSeek-V4-Flash] | 无 |

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面
- **底层模型**：指该工具使用的大语言模型及版本

---

## 三、实验整体逻辑分析

### 2.1 本章节的逻辑主线

- Lab 2～Lab 5 已经完成物理内存管理、虚拟内存管理、Trap 处理和进程管理。Lab 5 的调度方式是直接在 `schedule()` 中遍历 `proc_list` 实现简单的 Round-Robin，调度策略与调度框架耦合在一起，既难以替换算法，也不便于实现 Stride 这类基于优先级的调度。
- Lab 6 的核心是引入调度类 `struct sched_class`：把“什么时候调度、如何保存上下文”交给通用调度框架（`sched.c`），把“选哪个进程、时间片如何变化”封装到具体调度类（`default_sched.c` / `default_sched_stride.c`）中。
- 为了让进程能够进入新的调度框架，`alloc_proc()` 需要初始化运行队列指针、运行队列链表节点、时间片和 Stride 相关字段；为了让调度策略感知时钟节拍，时钟中断处理需要调用 `sched_class_proc_tick(current)`，而不是在中断处理函数中直接修改调度状态。
- 本章可以归纳为两条主线：**将进程管理/中断处理接入调度器框架**，以及**在调度器框架下实现 RR 调度策略**。

### 2.2 功能的逐步实现

本章实验的推进顺序是：先补齐 Lab 2～Lab 5 的前序代码，再把 PCB 初始化和时钟中断接入调度框架，最后实现 RR 调度类。具体步骤如下：

    0. 前置工作：补齐 Lab 2～Lab 5 代码

        做了什么：将物理内存管理、页表映射、Trap 入口与异常处理、进程创建与调度、系统调用和用户进程等前序实验代码回填到 Lab 6 工程中。

        为什么先做这个：Lab 6 的 `pmm_init()`、`vmm_init()`、`proc_init()`、Trap 返回和时钟中断都依赖前序实验；若前序代码缺失，内核无法完成初始化，更无法进入调度流程。

    1. 接入调度器框架（功能模块一）

        做了什么：在 `alloc_proc()` 中初始化 `rq`、`run_link`、`time_slice`、`lab6_run_pool`、`lab6_stride`、`lab6_priority`；在 `interrupt_handler()` 的 `IRQ_S_TIMER` 分支中保留 `ticks++` 与 `clock_set_next_event()`，并将原来的直接置位 `need_resched` 改为调用 `sched_class_proc_tick(current)`。

        为什么接着实现这个：新建进程必须在进入调度前拥有合法的队列状态和时间片；时钟中断是调度类获知时间流逝的唯一入口，只有把节拍交给调度类，RR/Stride 才能按各自策略更新时间片与 `need_resched`。

    2. 实现 Round Robin 调度器（功能模块二）

        做了什么：在 `default_sched.c` 中实现 `RR_init`、`RR_enqueue`、`RR_dequeue`、`RR_pick_next`、`RR_proc_tick`，并定义 `default_sched_class`，将 RR 操作接入统一调度框架。

        为什么最后实现这个：只有 PCB 字段与时钟节拍链路就绪后，运行队列维护、队首选择和节拍处理才能与框架正确配合，形成完整的时间片轮转调度。

---

## 四、实验内容与实现

### 前置工作：补齐 Lab 2～Lab 5 代码

**负责人：** [2412806-阳雨洁]

Lab 6 的工程骨架中保留了 `//lab2`、`//lab3`、`//lab4`、`//lab5` 标记，需要把前序实验已经完成的内容回填，保证 Lab 6 能在可运行的基础上继续推进。

**主要补回的内容：**

```c
// kern/mm/default_pmm.c
// First-Fit 物理内存分配器，以及 default_pmm_manager

// kern/mm/pmm.c
static void page_init(void);
void page_remove(pde_t *pgdir, uintptr_t la);
int  page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm);
int  copy_range(...);
void print_pgdir(void);

// kern/mm/vmm.c / vmm.h
int do_pgfault(struct mm_struct *mm, uint32_t error_code, uintptr_t addr);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);

// kern/trap/trapentry.S
.macro RESTORE_ALL
__alltraps 中的上下文发布与 jal trap

// kern/trap/trap.c
void exception_handler(struct trapframe *tf);

// kern/syscall/syscall.c
sys_* 系统调用实现及 syscall() 分发

// kern/process/proc.c
alloc_proc / kernel_thread / copy_mm / copy_thread / do_fork /
do_exit / do_execve / load_icode / do_wait / proc_init / proc_run / cpu_idle

// kern/process/switch.S
switch_to
```

**功能说明：**

- `default_pmm.c` 与 `page_init()`：建立 `pages` 描述符数组并注册空闲物理页，使分配器能够管理物理内存。
- `page_insert()` / `page_remove()` / `copy_range()`：维护虚拟地址映射、物理页引用计数与 TLB 一致性，为 fork 和缺页处理提供基础。
- `trapentry.S` / `exception_handler()`：完成 Trap 上下文保存恢复、系统调用与缺页异常处理。
- `proc.c` / `switch.S`：完成进程创建、复制、退出、等待、地址空间加载和上下文切换，为 Lab 6 调度器提供可调度的进程对象。

---

### 功能模块一：调度框架接入（alloc_proc 与时钟中断）

**负责人：** [2412806-阳雨洁]

#### 模块功能描述

本模块包含两个任务：

1. **更新 `alloc_proc()`**：在保留前序实验进程控制块初始化逻辑的基础上，补充 Lab 6 新增调度字段的初始化，使新建进程在进入调度框架前具有确定、合法的初始状态。
2. **更新 `interrupt_handler()` 的 `IRQ_S_TIMER` 分支**：在保留 `ticks++`、`clock_set_next_event()` 和 `print_ticks()` 的基础上，通过 `sched_class_proc_tick(current)` 将时钟节拍交给当前调度类处理。

#### 关键实现

**1. `alloc_proc()` 中补充调度字段初始化**

```c
//lab6 function1-1 2412806 update alloc_proc
proc->rq = NULL;
list_init(&(proc->run_link));
proc->time_slice = 0;
skew_heap_init(&(proc->lab6_run_pool));
proc->lab6_stride = 0;
proc->lab6_priority = 1;
```

各字段依据：

- `rq` 为 `struct run_queue *`，初始化为 `NULL`，表示尚未加入任何运行队列。
- `run_link` 使用 `list_init()` 初始化为自环空闲节点。
- `time_slice = 0`，由调度器入队时根据 `rq->max_time_slice`（`MAX_TIME_SLICE = 5`）重新填充。
- `lab6_run_pool` 使用 `skew_heap_init()` 将 `left/right/parent` 置空，成为合法独立斜堆节点。
- `lab6_stride = 0` 为 Stride 调度的累积量初值。
- `lab6_priority = 1`，与 `lab6_set_priority()` 中“优先级 0 按 1 处理”的约定一致，避免后续除法出现除零。

**2. `interrupt_handler()` 中时钟中断处理**

```c
case IRQ_S_TIMER:
    ticks++;
    clock_set_next_event();
    if (current != NULL)
    {
        sched_class_proc_tick(current);
    }
    if (ticks % TICK_NUM == 0)
    {
        print_ticks();
    }
    break;
```

- `ticks++` 与 `clock_set_next_event()` 保持原有实验三逻辑，确保时钟计数递增且下一次时钟事件持续触发。
- 当 `current` 有效时调用 `sched_class_proc_tick(current)`，由调度框架分派到当前调度类的 `proc_tick`。
- 其他中断分支未改动，中断处理函数中不包含任何 RR/Stride 具体调度算法。

#### 最终提示词

完整提示词见 `report/prompt.md` 的「功能模块一」任务一、任务二，核心约束为：只修改指定标记位置，依据工程真实结构体和接口实现，保留前序实验代码，不得在中断处理中直接实现调度算法。

#### 实现结果

- `kern/process/proc.c` 与 `kern/trap/trap.c` 修改完成，`make` 编译通过。
- `alloc_proc()` 保留前序实验全部字段初始化，并完成六个 Lab 6 调度字段初始化。
- `interrupt_handler()` 保留原有软件中断、未知中断处理分支与函数签名。

#### 任务三

**1. 调度类结构体分析**

`struct sched_class` 定义了一组调度操作接口：

| 成员 | 作用 | 调用时机 |
|------|------|----------|
| `name` | 调度类名称 | `sched_init()` 打印当前调度类名 |
| `init` | 初始化运行队列 | `sched_init()` 选择调度类后调用 `sched_class->init(rq)` |
| `enqueue` | 将可运行进程放入运行队列 | `wakeup_proc()` 唤醒进程、`schedule()` 重新入队当前进程时经 `sched_class_enqueue()` 调用 |
| `dequeue` | 将选中进程从运行队列移除 | `schedule()` 通过 `pick_next` 选中进程后经 `sched_class_dequeue()` 调用 |
| `pick_next` | 选择下一个运行进程 | `schedule()` 选择下一个进程时调用 |
| `proc_tick` | 处理一个时钟节拍 | 时钟中断中 `sched_class_proc_tick()` 对非 idle 进程调用 |

使用函数指针而不是固定调度函数的原因：把“调度机制”（进程状态、上下文切换、队列管理、中断处理）与“调度策略”（RR/Stride/优先级等）解耦。增加新调度算法时只需实现同一组接口并替换调度类对象，无需修改 `schedule()`、`wakeup_proc()` 或 Trap 代码，符合开闭原则，也便于统一测试不同算法。

**2. 运行队列结构体分析**

- Lab 5 中并没有独立的 `struct run_queue`，调度直接通过全局 `proc_list` 遍历所有进程实现简单轮转，没有单独的运行队列状态。
- Lab 6 新增 `struct run_queue`：

```c
struct run_queue
{
    list_entry_t run_list;        // RR 使用：FIFO 运行队列链表
    unsigned int proc_num;        // 队列中可运行进程数量
    int max_time_slice;           // 最大时间片
    skew_heap_entry_t *lab6_run_pool; // Stride 使用：按键值组织的斜堆
};
```

Lab 6 需要同时支持链表和斜堆，是因为不同调度算法对运行队列的数据结构需求不同：RR 只需要维护先进先出顺序，双向链表可 O(1) 入队/出队；Stride 需要频繁取出 stride 最小的进程，使用斜堆维护最小堆性质可将 `pick_next` 的代价控制在摊还对数级。两者共用同一个 `run_queue` 结构，调度类按需使用对应字段，使同一调度框架可以承载不同策略，同时避免为每种算法重构运行队列类型。

**3. 调度器框架函数分析**

- `sched_init()`：Lab 6 中在原有初始化基础上设置 `sched_class = &default_sched_class`、`rq = &__rq`、`rq->max_time_slice = MAX_TIME_SLICE`，并调用 `sched_class->init(rq)` 初始化具体运行队列；Lab 5 没有调度类初始化步骤。
- `wakeup_proc()`：Lab 5 只把进程置为 `PROC_RUNNABLE`；Lab 6 在状态变更后，若 `proc != current` 则调用 `sched_class_enqueue(proc)`，把进程交给当前调度类入队，调度器不再依赖 `proc_list` 自动包含所有进程。
- `schedule()`：Lab 5 直接遍历 `proc_list` 查找下一个可运行进程；Lab 6 通过 `sched_class_enqueue()`、`sched_class_pick_next()`、`sched_class_dequeue()` 操作具体调度类的运行队列，选择不到时回退到 `idleproc`，再调用 `proc_run()` 完成上下文切换。

通过这些封装，通用框架只依赖 `struct sched_class` 的抽象接口，不关心内部是链表还是斜堆、时间片如何计算，从而实现调度框架与具体算法的解耦。

**4. 调度类初始化流程**

内核启动流程为：

```text
kern_init()
  → cons_init()
  → dtb_init()
  → pmm_init()
  → pic_init()
  → idt_init()
  → vmm_init()
  → sched_init()
  → proc_init()
  → clock_init()
  → intr_enable()
  → cpu_idle()
```

`sched_init()` 中的调度器初始化流程：

1. `list_init(&timer_list)` 初始化定时器链表。
2. `sched_class = &default_sched_class`，通过 `default_sched.h` 中的 `extern struct sched_class default_sched_class` 建立引用。
3. `rq = &__rq` 指向全局运行队列，并设置 `rq->max_time_slice = MAX_TIME_SLICE`。
4. `sched_class->init(rq)` 通过函数指针调用 `RR_init(rq)`：初始化 `run_list`、`proc_num = 0`、`max_time_slice = MAX_TIME_SLICE`。
5. `cprintf("sched class: %s\n", sched_class->name)` 输出调度类名称。

`default_sched_class` 在 `default_sched.c` 中定义为具体对象，内部绑定 `RR_init` 等五个函数指针；`sched.c` 并不直接调用这些函数，而是通过 `sched_class` 指针间接调用，因而与 RR 实现保持解耦。

**5. 进程调度流程**

```text
时钟中断发生
      │
      ▼
trap() → trap_dispatch() → interrupt_handler()
      │
      ▼
IRQ_S_TIMER 分支
  ticks++；clock_set_next_event()
      │
      ├─ current == NULL ? ── 是 ──▶ 不调用 proc_tick
      │
      ▼ 否
sched_class_proc_tick(current)
      │
      ├─ current == idleproc ──▶ current->need_resched = 1
      │
      ▼ 否则
sched_class->proc_tick(rq, current)
  └─ RR_proc_tick():
       time_slice > 0 时递减；
       time_slice <= 0 时 need_resched = 1
      │
      ▼
Trap 返回路径 / cpu_idle()
      │
      ▼
检查 need_resched == 1 ?
      │
      ▼
schedule()
  1. current->need_resched = 0
  2. 若 current 仍为 PROC_RUNNABLE，经 sched_class_enqueue() 入队
  3. sched_class_pick_next() 选择下一个进程
  4. 选中进程经 sched_class_dequeue() 出队
  5. 无可用进程则选择 idleproc
  6. next != current 时 proc_run(next) → switch_to()
      │
      ▼
新进程运行；时间片耗尽后重复上述流程
```

`need_resched` 是一个“延迟调度请求”标志：时钟中断只设置该标志，不在中断上下文直接切换进程；Trap 返回用户态前或 `cpu_idle()` 循环中检测到它后才调用 `schedule()`，避免在中断处理过程中立即切换上下文带来的状态不一致问题，同时把“请求调度”和“执行调度”解耦。

**6. 调度算法切换机制**

添加新调度算法（如 Stride）时需要：

1. 在新的调度器文件（如 `default_sched_stride.c`）中实现 `init/enqueue/dequeue/pick_next/proc_tick` 五个接口，并定义对应的 `struct sched_class` 对象（如 `stride_sched_class`），使用 `default_sched.h` 中声明的外部符号。
2. 在 `sched.c` 的 `sched_init()` 中将 `sched_class` 指向新的调度类（或修改 `default_sched_class` 指向的实现）。
3. 若算法需要额外进程字段，需确保 `alloc_proc()` 已完成初始化（本工程已在 Lab 6 预留 `lab6_run_pool/lab6_stride/lab6_priority` 等字段）。
4. 无需修改 `schedule()`、`wakeup_proc()`、Trap 入口和时钟中断处理逻辑，因为它们统一通过 `sched_class` 接口调用。

当前框架便于切换的原因：调度类接口统一、运行队列结构共享、进程字段预留完整，替换算法只需替换“策略对象”，符合策略模式，降低修改范围与出错风险。

---

### 功能模块二：Round Robin 调度器

**负责人：** [2412806-阳雨洁]

#### 模块功能描述

在 `kern/schedule/default_sched.c` 中实现 RR 调度器的五个操作函数，并定义 `default_sched_class` 接入统一调度框架：

```c
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

核心逻辑：

- `RR_init`：`list_init(&rq->run_list)`，`proc_num = 0`，`max_time_slice = MAX_TIME_SLICE`。
- `RR_enqueue`：检查进程未重复入队后，用 `list_add_before(&rq->run_list, &proc->run_link)` 插入队尾，设置时间片、`proc->rq` 并递增 `proc_num`。
- `RR_dequeue`：断言归属关系，用 `list_del_init()` 移除并复位节点，清空 `proc->rq`、递减 `proc_num`。
- `RR_pick_next`：队列为空返回 `NULL`，否则通过 `list_next()` 取队首并用 `le2proc()` 转换成进程。
- `RR_proc_tick`：时间片大于 0 时递减，降为 0（或已无效）时设置 `need_resched = 1`；对 `idleproc` 直接请求重新调度。
- `default_sched_class`：`name = "RR_scheduler"`，绑定上述五个函数指针。

#### 最终提示词

完整提示词见 `report/prompt.md` 的「功能模块二」，核心要求包括：严格依据 `struct sched_class`、`struct run_queue`、`struct proc_struct` 的真实定义实现五个接口；使用项目提供的链表接口与断言；处理空队列、重复入队、非法出队、空闲进程、无效时间片等边界情况；不得修改其他文件和调度框架结构。

#### 实现结果

- `kern/schedule/default_sched.c` 编译通过并定义了 `default_sched_class`，调度框架能够正确解析 RR 调度类符号。
- 在容器环境中使用 QEMU 4.1.1，并将 `sched_init()` 中的 `sched_class` 切换为 `default_sched_class` 后，执行 `make grade` 的结果为：

```text
lab6 injection complete
priority:                (3.4s)
  -check result:                               -RR Scheduler:                             OK
  -Stride Scheduler:                         OK
OK
  -check output:                             OK
Total Score: 60/60
```

- 在 QEMU 中运行 `priority` 测试程序（`make build-priority && make qemu`）观察到以下现象：
  - 启动输出 `sched class: RR_scheduler`，说明当前使用的是 RR 调度类；
  - 5 个子进程（pid 3～7）在约 2 秒的运行时间内交替获得 CPU，各子进程累计执行次数相近：

```text
child pid 3, acc 784000, time 2010
child pid 4, acc 780000, time 2010
child pid 5, acc 768000, time 2010
child pid 6, acc 756000, time 2010
child pid 7, acc 772000, time 2010
```

  - 最终输出 `sched result: 1 1 1 1 1`，说明 RR 调度不依据 `lab6_priority` 区分优先级，而是通过时钟中断和固定时间片让各可运行进程公平轮转；
  - 运行过程中出现周期性的 `100 ticks` 输出，说明时钟中断持续触发，`RR_proc_tick()` 能够不断更新时间片并在耗尽时触发重新调度；
  - 测试结束输出 `all user-mode processes have quit.`、`init check memory pass.`，进程回收链路正常。

#### 模块二问题回答

**1. 比较 Lab 5 和 Lab 6 中均存在但实现不同的函数**

选择 `wakeup_proc()`：

- Lab 5 实现：仅将进程状态改为 `PROC_RUNNABLE` 并清空 `wait_state`，调度器通过遍历 `proc_list` 自动找到所有可运行进程。
- Lab 6 实现：在状态变更后，如果 `proc != current`，额外调用 `sched_class_enqueue(proc)`，把进程加入当前调度类的运行队列。

原因：Lab 6 的调度器改为基于运行队列的调度类框架，`pick_next()` 只看运行队列而不遍历 `proc_list`。若 `wakeup_proc()` 仍然只改状态而不入队，新唤醒的进程（例如 fork 新创建的子进程、被子进程唤醒的父进程、被 kill 唤醒的睡眠进程）将永远不会被调度器选中，可能导致进程饥饿、`do_wait` 永久阻塞或 `make grade` 中进程无法退出等问题。

也可以选择 `interrupt_handler()` 的时钟分支：Lab 5 直接执行 `current->need_resched = 1`，Lab 6 改为 `sched_class_proc_tick(current)`；若不改，调度类的 `proc_tick` 永远不会被调用，时间片不会递减，RR/Stride 的时间片和重调度策略失效。

**2. RR 调度模块的实现与关键操作**

提示词要求 AI 按以下要点生成实现：

- **状态维护**：每个函数都断言 `rq` 有效，入队检查 `list_empty(&proc->run_link)` 和 `proc->rq == NULL` 防止重复入队或跨队列入队；出队检查 `proc->rq == rq`、节点非空、`proc_num > 0`。
- **关键链表操作**：`list_add_before(&rq->run_list, &proc->run_link)` 将新进程插到队尾（因为 `run_list` 是循环链表头，头结点的前驱就是队尾）；`list_next(&rq->run_list)` 取队首；`list_del_init()` 删除节点并恢复自环状态，避免留下悬空指针。
- **时间片处理**：入队时若 `time_slice <= 0` 或超过 `rq->max_time_slice`，重置为 `max_time_slice`；`proc_tick` 中先判断 `time_slice > 0` 再递减，防止无符号/负数下溢；降为 0 时只置 `need_resched = 1`，不直接切换进程。
- **边界情况**：空队列 `pick_next` 返回 `NULL`；`proc == NULL` 的 tick 直接返回；`proc == idleproc` 时设置 `need_resched = 1`；重复入队、未入队出队、队列归属不一致均通过 `assert` 拦截。


**4. Round Robin 调度算法优缺点与时间片大小影响**

优点：

- 实现简单，队列操作 O(1)，调度开销低。
- 公平性好，每个可运行进程按时间片轮流执行，不会饥饿。
- 响应时间相对稳定，适合分时交互系统和通用进程调度。

缺点：

- 不考虑进程优先级和实际行为（CPU 密集/IO 密集），重要进程与普通进程获得相同时间片。
- 就绪队列较长时，单次响应等待时间为“队列长度 × 时间片”，交互体验可能较差。
- 时间片选择敏感：过小导致频繁上下文切换、TLB 失效和调度开销上升；过大则退化为先来先服务，响应变差、交互进程长时间等待。

时间片大小的影响：时间片越小，进程切换越频繁，响应和公平性越好，但上下文切换开销占 CPU 的比例上升，吞吐量下降；时间片越大，上下文切换减少、吞吐量上升，但交互响应变慢，短作业等待时间变长。通常需要在响应延迟与切换开销之间折中，并保证时间片远大于上下文切换开销。

**5. 拓展思考**

- **支持优先级的 RR 提示词修改**：在提示词中明确优先级字段来源（如 `lab6_priority`），要求 `enqueue` 按优先级维护队列（高优先级插队）或按优先级分配不同时间片；`pick_next` 优先选择高优先级进程，同优先级保持 FIFO 轮转；说明优先级的边界值（0、超大值）和防饥饿策略（如老化、优先级衰减）；同时要求补充对应单元测试（高优先级先执行、同优先级轮转、优先级动态修改等）。
- **当前实现是否支持多核**：不支持。当前框架使用单一全局 `sched_class`、单一全局 `__rq`、单一全局 `current`，没有每 CPU 运行队列、锁保护、核间中断和负载均衡。
- **多核提示词还需增加的要求**：定义 per-CPU 的 `run_queue`/`current` 数据结构；为运行队列、进程状态和调度类切换增加自旋锁及中断保护；实现 SMP 启动和每核定时器；`pick_next` 只操作本地队列；增加负载均衡与进程迁移策略、CPU 亲和性；使用 IPI 触发远程核重新调度；保证并发下的进程状态、`run_queue` 计数和 `switch_to` 一致性，并补充多核压力测试要求。

### 功能模块三：Stride Scheduling 调度算法

**负责人：** [2410796-艾思奇]

#### 模块功能描述

本模块在 `kern/schedule/default_sched_stride.c` 中实现 Stride Scheduling 调度类，并通过 `sched_init()` 将它与通用调度框架连接。Stride 调度为每个可运行进程维护一个累计虚拟时间 `lab6_stride`，每次调度时选择当前 stride 最小的进程，并在选中后按照其优先级增加步长：

```text
pass = BIG_STRIDE / priority
stride += pass
```

优先级越高，步长越小，因此进程的 stride 增长越慢，在后续调度中会被更频繁地选中。实现使用 `struct run_queue` 中的 `lab6_run_pool` 斜堆维护可运行进程，避免每次 `pick_next()` 都线性扫描整个队列。

#### 关键实现

**1. 常量与比较函数**

```c
#define BIG_STRIDE ((uint32_t)0x7fffffff)

static int
proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *p = le2proc(a, lab6_run_pool);
    struct proc_struct *q = le2proc(b, lab6_run_pool);
    uint32_t diff = p->lab6_stride - q->lab6_stride;

    if (diff == 0)
    {
        return 0;
    }
    return (diff & 0x80000000U) ? -1 : 1;
}
```

`proc_stride_comp_f()` 接收斜堆节点指针，使用 `le2proc(a, lab6_run_pool)` 还原出 `struct proc_struct`。比较时没有直接比较两个无符号 stride 的数值大小，而是先计算 32 位模意义下的差值，再根据最高位判断其有符号含义：

- `diff == 0`：两个 stride 相等，返回 `0`。
- 最高位为 1：按有符号 32 位解释时 `p` 的 stride 小于 `q`，返回 `-1`。
- 最高位为 0：`p` 的 stride 大于 `q`，返回 `1`。

这样可以在 stride 越过 `0xffffffff` 回绕时仍然保持正确的循环顺序。`BIG_STRIDE` 取 `0x7fffffff`（即 `2^31 - 1`），保证正常调度过程中任意两个进程的 stride 差不会超过有符号 32 位的最大表示范围。

**2. 运行队列初始化**

`stride_init()` 负责初始化 Stride 使用的运行队列：

```c
list_init(&(rq->run_list));
rq->lab6_run_pool = NULL;
rq->proc_num = 0;
rq->max_time_slice = MAX_TIME_SLICE;
```

虽然 Stride 主要使用斜堆，但 `run_queue` 是多个调度类共享的结构，因此仍将 `run_list` 初始化为空链表，保持结构状态完整。

**3. 入队和出队**

`stride_enqueue()` 在进程尚未加入运行队列时执行：

- 校验 `rq`、`proc` 以及 `proc->rq == NULL`；
- 若时间片无效或超过 `rq->max_time_slice`，重置为最大时间片；
- 若优先级为 0，按优先级 1 处理，避免除零；
- 使用 `skew_heap_insert()` 将 `proc->lab6_run_pool` 插入 `rq->lab6_run_pool`；
- 设置 `proc->rq = rq` 并递增 `rq->proc_num`。

`stride_dequeue()` 使用 `skew_heap_remove()` 删除节点，然后调用 `skew_heap_init()` 清理该进程的堆节点，将 `proc->rq` 置为 `NULL` 并递减 `rq->proc_num`。这样进程重新入队时不会留下旧的父子指针，也不会出现重复入队或队列归属不一致。

**4. 选择下一进程与时钟节拍**

```c
struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
uint32_t priority = proc->lab6_priority;

if (priority == 0)
{
    priority = 1;
}

proc->lab6_stride += BIG_STRIDE / priority;
return proc;
```

`stride_pick_next()` 直接取斜堆根节点对应的进程，因为斜堆根节点就是当前 stride 最小的进程。选中后按 `BIG_STRIDE / priority` 增加该进程的 stride。空斜堆返回 `NULL`，由通用调度框架回退到 `idleproc`。

`stride_proc_tick()` 在每个时钟节拍递减时间片，只有时间片减到 0（或原本已经无效）时才设置 `proc->need_resched = 1`。它不在中断处理函数中直接切换进程，而是把“需要调度”的决定交给 Trap 返回路径和 `schedule()`，保持中断处理与上下文切换分离。

**5. 接入调度框架**

在 `default_sched_stride.c` 末尾定义 `stride_sched_class`：

```c
struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
```

在 `kern/schedule/sched.c` 的 `sched_init()` 中设置：

```c
sched_class = &stride_sched_class;
```

之后 `schedule()`、`wakeup_proc()` 和时钟中断都只通过 `sched_class` 的函数指针调用 Stride 接口，无需在调度框架中写死 Stride 逻辑。需要观察 RR 或 FIFO 时，只需将这一行切换到相应的调度类对象；测试代码本身不需要修改。

#### 最终提示词

````text
[PROMPT]
**任务**：修改文件 `kern/schedule/default_sched_stride.c`，在
`//lab6 function3 YOUR CODE` 标记处实现完整的 Stride Scheduling
调度模块，并定义 `stride_sched_class` 将其接入现有调度框架。
实现完成后，在 `kern/schedule/sched.c` 的 `sched_init()` 中将
当前调度类切换为 `stride_sched_class`，以便运行和验证 Stride 调度。

**操作要求**：你必须在项目中直接修改实际文件，而不是只输出代码
片段。保留文件中已有的 `#include` 和其余代码，不要修改
`struct proc_struct`、`struct run_queue`、`struct sched_class` 的
定义，也不要改动 RR 或时钟中断的实现。需要的辅助函数应设为
`static`，只能使用工程已有的类型、宏和函数，不能臆造接口。

**输出要求**：直接写入文件，完成全部 Stride 函数和调度类对象；
代码应能通过 `make` 编译，并能通过 Stride 调度模块的测试。不要引入
与 Stride 调度无关的功能。

[RELY]
运行队列和进程控制块中的相关字段：

struct run_queue {
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;
    skew_heap_entry_t *lab6_run_pool;
};

struct proc_struct 中与 Stride 相关的字段：
    struct run_queue *rq;
    list_entry_t run_link;
    int time_slice;
    skew_heap_entry_t lab6_run_pool;
    uint32_t lab6_stride;
    uint32_t lab6_priority;
    volatile bool need_resched;

可用宏和接口：
    MAX_TIME_SLICE = 5
    BIG_STRIDE 使用 ((uint32_t)0x7fffffff)
    skew_heap_init(skew_heap_entry_t *a)
    skew_heap_insert(skew_heap_entry_t *a, skew_heap_entry_t *b,
                     compare_f comp)
    skew_heap_remove(skew_heap_entry_t *a, skew_heap_entry_t *b,
                     compare_f comp)
    le2proc(ptr, lab6_run_pool)
    list_init()、assert()

调度框架接口为 `struct sched_class`，其中 `name`、`init`、`enqueue`、
`dequeue`、`pick_next` 和 `proc_tick` 分别用于命名、初始化运行队列、
入队、出队、选择下一进程和处理时钟节拍。

[GUARANTEE]
必须实现或定义以下接口：

```c
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);

struct sched_class stride_sched_class;
```

允许在文件内部增加 `static` 辅助函数、常量和内部变量，但不得改变上述
函数签名和 `stride_sched_class` 的外部符号。

[SPECIFICATION]

## proc_stride_comp_f

**Pre-Condition**：
- `a` 和 `b` 都指向某个 `proc_struct` 内部的 `lab6_run_pool` 节点。
- 两进程的 `lab6_stride` 使用 32 位无符号整数保存。

**Post-Condition**：
- 按 Stride 的循环大小关系比较两个 stride：若 `a` 的虚拟时间更小
  返回 -1，相等返回 0，更大返回 1。
- 必须通过有符号的 32 位差值或等价的符号位判断处理无符号整数回绕，
  不能直接比较两个 `uint32_t` 的数值。

## stride_init

**Pre-Condition**：
- `rq` 非空，是通用调度框架传入的运行队列。

**Post-Condition**：
- `rq->run_list` 初始化为空链表，`rq->lab6_run_pool` 置为 `NULL`。
- `rq->proc_num` 为 0，`rq->max_time_slice` 为 `MAX_TIME_SLICE`。

## stride_enqueue

**Pre-Condition**：
- `rq` 和 `proc` 非空，`proc` 当前不属于任何运行队列。

**Post-Condition**：
- 进程的 `lab6_run_pool` 已被插入 `rq->lab6_run_pool` 所表示的斜堆，
  `proc->rq == rq`，`rq->proc_num` 增加 1。
- 若 `time_slice <= 0` 或 `time_slice > rq->max_time_slice`，将其设置
  为 `rq->max_time_slice`。
- 优先级为 0 时按最小有效优先级 1 处理；不得发生除零。

**Case 1**：空运行队列。
- 直接插入节点，斜堆根为该节点，`proc_num` 从 0 变为 1。

**Case 2**：运行队列已有节点。
- 插入后斜堆仍满足“根节点 stride 最小”的性质，进程状态同步。

## stride_dequeue

**Pre-Condition**：
- `rq` 和 `proc` 非空，`proc->rq == rq`，且进程确实在运行队列中。

**Post-Condition**：
- 从 `rq->lab6_run_pool` 中删除该进程的斜堆节点，堆结构保持合法。
- 清理进程的 `lab6_run_pool` 指针，`proc->rq = NULL`，
  `rq->proc_num` 减少 1。
- 重复入队、非法出队或队列归属不一致应通过 `assert` 拦截。

## stride_pick_next

**Pre-Condition**：
- `rq` 非空。

**Post-Condition**：
- 运行队列为空时返回 `NULL`。
- 队列非空时返回斜堆根节点对应的最小 stride 进程。
- 若进程优先级为 0，按 1 计算有效优先级；选中后将
  `lab6_stride` 增加 `BIG_STRIDE / priority`。
- 本函数只更新被选中进程的 stride，不负责链表出队；调用者在之后通过
  `stride_dequeue()` 将其移出运行队列。

## stride_proc_tick

**Pre-Condition**：
- `rq` 非空，`proc` 是当前运行进程或为 `NULL`。

**Post-Condition**：
- `proc == NULL` 时直接返回。
- `proc->time_slice > 0` 时递减 1；当时间片小于等于 0 时设置
  `proc->need_resched = 1`。
- 不直接调用 `schedule()`，不在中断处理路径中执行上下文切换。

**Requirements**：
- 使用斜堆维护运行队列时，入队、出队和选择操作的摊还复杂度应满足
  优先队列要求；不能退化为每次 `pick_next()` 都线性扫描所有进程。
- 必须保持 `lab6_run_pool`、`proc->rq`、`rq->proc_num` 和进程所属
  队列的状态一致，不能因为节点残留导致重复入队或非法出队。
````

#### 实现结果与验证

- `kern/schedule/default_sched_stride.c` 编译通过，定义了
  `stride_sched_class`，其中五个函数指针分别绑定 Stride 的初始化、
  入队、出队、选择和节拍处理函数。
- `make grade` 的注入测试输出：

```text
[Test RR Scheduler] PASS
[Test Stride Scheduler] PASS
```

- 在 `sched_init()` 选择 `stride_sched_class` 后，`make qemu` 可以输出
  `sched class: stride_scheduler`，`priority` 程序正常结束，说明调度
  类切换、斜堆维护和时钟节拍链路能够协同工作。
- `priority` 的测试输出中，优先级较高的子进程累计执行次数更大，说明
  Stride 调度确实改变了不同优先级进程获得的 CPU 时间。

#### 提示词要求与 AI 生成结果分析

**1. Stride 调度规则**

提示词明确给出了 `pass = BIG_STRIDE / priority` 以及
`stride += pass` 的核心规则，并要求每次选择 stride 最小的进程。AI
生成结果在 `stride_pick_next()` 中使用 `rq->lab6_run_pool` 根节点获取
最小 stride 进程，再按有效优先级累加步长，满足调度规则。对于优先级
为 0 的特殊情况，提示词要求在计算前归一化为 1，生成代码也做了对应
保护，避免除以 0。

**2. 运行队列数据结构**

提示词没有把运行队列描述成普通的 `run_list` 扫描，而是明确指出
`run_queue` 中的 `lab6_run_pool` 是斜堆根指针，进程中的
`lab6_run_pool` 是斜堆节点，并要求使用 `skew_heap_insert()` 和
`skew_heap_remove()`。生成结果按此实现：

- 初始化为空堆；
- 入队使用 `skew_heap_insert()`；
- 出队使用 `skew_heap_remove()`，随后用 `skew_heap_init()` 清理节点；
- 以 `rq->proc_num` 和 `proc->rq` 同步维护队列状态。

因此 `pick_next()` 可以直接取堆根，而不需要扫描链表，满足提示词对
数据结构的要求。

**3. `stride` 溢出处理**

提示词明确要求比较器不能直接比较两个 `uint32_t` 的数值，而要按有符号
差值处理溢出，并指定 `BIG_STRIDE = 0x7fffffff`。AI 生成的比较器先求
`uint32_t diff = p->lab6_stride - q->lab6_stride`，再根据最高位判断
正负号，等价于把差值解释成 32 位有符号数。这样在 stride 越过
`UINT32_MAX` 后，`0xffffffff` 与较小数值之间的循环顺序仍能被正确
判断。该实现满足提示词的溢出处理约束。

**4. 调度框架接口和边界处理**

提示词要求实现六个静态函数及 `stride_sched_class`，并使用
`assert`、`le2proc`、时间片和 `need_resched` 等工程已有机制。AI
生成结果完整实现了：

- `stride_init()` 初始化链表、斜堆、进程数和最大时间片；
- `stride_enqueue()`/`stride_dequeue()` 维护斜堆和进程所属队列；
- `stride_pick_next()` 处理空队列并更新 stride；
- `stride_proc_tick()` 只递减时间片并设置 `need_resched`；
- `stride_sched_class` 将五个接口正确绑定到调度框架。

总体来看，生成结果不仅满足提示词规定的核心行为，还补充了空队列、
空进程、非法出队、优先级 0 和节点清理等边界保护，满足任务要求。

#### Stride 时间片与优先级成正比的原因

设进程 `i` 的优先级为 `p_i`，步长为：

```text
d_i = BIG_STRIDE / p_i ≈ C / p_i
```

其中 `C` 是常数。每次进程 `i` 被调度时，其虚拟时间增加 `d_i`。Stride
调度器每次都选择当前 `stride` 最小的可运行进程，因此任意时刻所有可
运行进程的 `stride` 都被限制在一个很小的范围内：某个进程被选中后会
立刻增加自己的步长，不会无限领先于其他进程。

假设经过足够长的时间，进程 `i` 共被选中 `n_i` 次。要让进程 `i` 和
进程 `j` 的累计虚拟时间保持在同一数量级，应有：

```text
n_i * d_i ≈ n_j * d_j ≈ L
```

这里 `L` 是所有进程共同推进的累计虚拟时间。因此：

```text
n_i / n_j ≈ d_j / d_i = (C / p_j) / (C / p_i) = p_i / p_j
```

如果每个时间片长度相同，那么进程 `i` 获得的 CPU 时间片数就是 `n_i`，
所以各进程获得的时间片数之比近似为：

```text
n_i : n_j ≈ p_i : p_j
```

也就是说，每个进程获得的总 CPU 时间比例近似为：

```text
p_i / (p_1 + p_2 + ... + p_n)
```

严格来说，整数除法 `BIG_STRIDE / p_i` 会引入有限舍入误差，短时间内的
调度还会受到时间片、进程阻塞和时钟中断边界的影响，因此实际观察值只能
“大致”成比例；但当调度次数足够多时，有限误差相对于累计 stride 的
影响会越来越小，比例关系会收敛到上述结果。

此外，取 `BIG_STRIDE = 2^31 - 1` 还有溢出方面的意义：优先级至少按 1
计算时，最大步长不超过 `BIG_STRIDE`，可运行进程之间的 stride 差不会
超过 `2^31 - 1`，所以用有符号 32 位差值比较时不会产生真正的歧义。
这两点共同保证了 Stride 调度在有限整数上实现时仍能维持正确的相对
比例。

### 扩展练习 Challenge 1：实现其他基本调度算法

**负责人：** [2410796-艾思奇]

#### 1. FIFO 调度算法实现

在 `kern/schedule/default_sched_fifo.c` 中实现非抢占式 FIFO（FCFS，
First-Come First-Served）调度类：

```c
static void FIFO_init(struct run_queue *rq);
static void FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *FIFO_pick_next(struct run_queue *rq);
static void FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

各接口的行为如下：

- `FIFO_init()`：初始化 `rq->run_list`、`rq->proc_num` 和
  `rq->max_time_slice`，并将不使用的 `lab6_run_pool` 置空。
- `FIFO_enqueue()`：使用 `list_add_before(&(rq->run_list),
  &(proc->run_link))` 将新到达进程追加到循环链表尾部，更新
  `proc->rq` 和 `rq->proc_num`。
- `FIFO_dequeue()`：使用 `list_del_init()` 删除队首或指定进程的节点，
  清空 `proc->rq` 并递减 `rq->proc_num`。
- `FIFO_pick_next()`：返回链表头结点的第一个后继；队列为空时返回
  `NULL`。
- `FIFO_proc_tick()`：非抢占式 FIFO 不因时钟节拍主动剥夺当前进程的
  CPU，因此不设置 `need_resched`。

FIFO 的切换点来自进程主动 `yield()`、阻塞、等待或退出时，由通用
`schedule()` 重新选择队首进程。将 `sched.c` 中 `sched_init()` 的一行
代码改为：

```c
sched_class = &fifo_sched_class;
```

即可切换到 FIFO；切换回 Stride 时只修改这一行，不需要改动 Makefile
或调度框架代码。

#### 2. 定量测试用例设计

新增 `user/sched_bench.c`，使用 4 个优先级分别为 `1、2、3、4` 的子进程
构造两阶段工作负载。这样设计的原因是：单独测量完成时间很容易把“响应
速度”“吞吐量”和“CPU 份额”混在一起，两阶段测试可以分别观察调度器
在不同目标下的行为。

**阶段一：批处理响应阶段**

- 4 个子进程同时由父进程创建，具有相同的固定工作量
  `BATCH_UNITS = 450000`，且不主动 `yield()`。
- FIFO 下第一个子进程会一直运行到自身工作完成，其余进程按到达顺序
  等待；Stride 下每个进程按时间片被抢占，并根据优先级获得不同的调度
  次数。
- 该阶段记录每个进程的首次响应时间、周转时间、CPU 时间、等待时间和
  调度次数。

**阶段二：共享公平性阶段**

- 4 个子进程在共同的 `SHARE_WINDOW_MS = 3000ms` 时间窗内竞争 CPU。
- 每个工作块为 `SHARE_CHUNK = 90000`，块完成后调用 `yield()`，从而
  保证非抢占式 FIFO 也能继续轮转到其他进程；Stride 则在时间片和
  `yield()` 两种调度点都会重新比较 stride。
- 比较优先级 4 与优先级 1 进程完成的工作块数量及其实际 CPU 时间。

测试程序输出的指标定义如下：

| 指标 | 定义 | 用途 |
|------|------|------|
| `response_ms` | 首次获得 CPU 的时刻减去统一释放时刻 | 衡量调度响应速度 |
| `turnaround_ms` | 完成时刻减去释放时刻 | 衡量从到达到完成的总延迟 |
| `waiting_ms` | `turnaround_ms - cpu_ms` | 衡量等待 CPU 的时间 |
| `cpu_ms` | 当前进程运行期间的时钟 tick 数乘 10 | 衡量实际 CPU 服务量 |
| `runs` | `proc->runs`，即进程被调度进入 CPU 的次数 | 衡量抢占和切换频率 |
| `makespan_ms` | 最后完成时刻减去释放时刻 | 衡量批次总完成时间 |
| `throughput` | 完成进程数除以 makespan | 衡量单位时间完成量 |
| `high_low_chunks_x100` | 优先级 4 与优先级 1 的工作块比值乘 100 | 衡量优先级份额 |
| `high_low_cpu_x100` | 优先级 4 与优先级 1 的 CPU 时间比值乘 100 | 衡量实际 CPU 分配 |

为了得到准确的 CPU 服务量，在 `struct proc_struct` 中增加
`cpu_ticks`，由时钟中断为当前进程累计运行 tick，并增加只读系统调用
`SYS_getprocinfo`，用户态可通过 `get_cpu_time_msec()` 和
`get_schedule_count()` 获取当前进程的 CPU 时间和调度次数。`cpu_ms`
与 `time` 的区别是：`time` 是全局墙钟时间，`cpu_ms` 只统计该进程真实
占用 CPU 的时间，因此能够从周转时间中分离出等待时间。

#### 3. 对照测试结果

在同一 QEMU 环境、相同的 `sched_bench` 工作负载下，分别选择 FIFO 和
Stride 调度类，得到一次典型运行结果如下。单次运行的绝对时间会受宿主
机负载影响，但指标之间的关系应当保持稳定。

| 指标 | FIFO | Stride | 观察 |
|------|------|--------|------|
| 首次响应 `[p1,p2,p3,p4]`（ms） | `0,260,500,750` | `150,100,50,0` | Stride 让所有进程较快获得首次响应 |
| 周转时间 `[p1,p2,p3,p4]`（ms） | `260,500,750,1000` | `1010,910,860,700` | FIFO 先完成先来进程，Stride 优先照顾高优先级 |
| 平均响应（ms） | 378 | 75 | Stride 的交互响应明显更好 |
| 平均周转（ms） | 628 | 870 | 等长 CPU 作业下 FIFO 的平均周转更低 |
| 总调度次数 | 4 | 19 | FIFO 几乎无抢占，Stride 需要时间片切换 |
| makespan（ms） | 1000 | 1010 | 两者总工作量相同，Stride 切换开销略大 |
| 吞吐量（jobs/s） | 4.00 | 3.96 | FIFO 在本工作量下吞吐量略高 |
| 共享阶段工作块 `[p1,p2,p3,p4]` | `15,15,15,15` | `6,12,18,23` | FIFO 忽略优先级，Stride 近似按优先级分配 |
| 共享阶段 CPU 时间 `[p1,p2,p3,p4]`（ms） | `750,750,740,760` | `300,630,910,1170` | 两类算法在 CPU 分配上的差异一致 |
| 高/低优先级工作块比 | 1.00 | 3.83 | Stride 接近优先级 4:1 的目标比例 |
| 高/低优先级 CPU 比 | 1.01 | 3.90 | Stride 实际 CPU 份额也接近 4:1 |

从结果可以看出：

1. **FIFO 的效率优势**：在等长 CPU 作业、无抢占的场景下，FIFO 的调度
   次数最少，平均周转时间最短，makespan 和吞吐量略优。这是因为 FIFO
   将上下文切换和优先队列维护的开销降到了最低。
2. **FIFO 的响应缺陷**：由于非抢占，队尾进程必须等待前面进程完成，
   首次响应时间随队列位置近似线性增长；它完全不考虑优先级，共享阶段
   4 个进程获得几乎相同的工作份额。
3. **Stride 的优先级和响应优势**：所有进程很快获得首次响应；共享阶段
   高优先级与低优先级的工作块比约为 `3.83:1`，CPU 时间比约为
   `3.90:1`，与目标 `4:1` 基本一致。
4. **Stride 的代价**：时间片抢占使调度次数从 4 次增加到 19 次，堆操作
   和上下文切换产生额外开销；在等长作业且所有进程同时到达时，平均
   周转时间反而可能高于 FIFO。这说明调度算法不存在单一的“绝对最优”，
   必须结合工作负载目标选择。

#### 4. 各调度算法的适用范围比较

| 算法 | 核心策略 | 优点 | 局限 | 适用场景 |
|------|----------|------|------|----------|
| FIFO | 非抢占、按到达顺序服务 | 实现简单、队列操作 O(1)、切换开销最低、完成顺序可预测 | 存在队首阻塞风险，后到进程响应差，不区分优先级 | 批处理、作业顺序重要、各任务一次运行到结束的场景 |
| RR | 按固定时间片轮转 | 响应时间有上界，简单且饥饿风险低 | 不考虑优先级，时间片过小增加切换开销、过大退化为 FIFO | 普通分时交互、多任务公平共享 CPU |
| Stride | 按优先级设置步长、选择最小 stride | 支持按优先级比例分配 CPU，响应较好 | 需要斜堆维护和更多抢占，切换次数较多；短作业平均周转可能变差 | 有明确权重目标的交互、服务器和混合负载 |

FIFO 适合把任务看成独立批处理作业的系统；RR 适合希望所有进程公平、
不需要区分优先级的通用分时系统；Stride 适合需要按权重控制 CPU 份额、
同时关注交互响应时间的系统。若负载中存在大量短作业且重视平均周转
时间，还应进一步考虑 SJF 等依赖作业长度的算法。

#### 5. Challenge 1 最终提示词

````text
[PROMPT]
**任务**：在 ucore 调度器框架中新增非抢占式 FIFO 调度算法，并设计
一个可在 FIFO 和 Stride 之间复用的定量测试程序，用于比较响应时间、
周转时间、等待时间、调度次数、吞吐量和 CPU 份额等指标。

**操作要求**：你必须在项目中直接修改实际文件。实现文件
`kern/schedule/default_sched_fifo.c` 中的 FIFO 调度类；在
`kern/schedule/default_sched.h` 中声明 `fifo_sched_class`；调度类
切换仍通过 `kern/schedule/sched.c` 的 `sched_init()` 中修改一行
`sched_class` 完成，不要修改 Makefile。测试程序放在
`user/sched_bench.c`，不要删除或改写已有测试程序。为准确测量 CPU
时间，可以增加最小的运行统计字段和只读系统调用。

**输出要求**：直接写入文件并使工程可编译。FIFO 实现必须符合
`struct sched_class` 的五个接口；测试程序必须在 FIFO 和 Stride 下
都能运行，自动打印可解析的定量指标，并保证结束时所有子进程被回收。
不要引入与 FIFO 调度和定量测试无关的功能。

[RELY]
调度框架与运行队列：
    struct sched_class 中的 init/enqueue/dequeue/pick_next/proc_tick
    struct run_queue 中的 run_list、proc_num、max_time_slice
    struct proc_struct 中的 rq、run_link、time_slice、runs、
    need_resched、lab6_priority

已有接口：
    list_init()、list_add_before()、list_del_init()、list_next()
    le2proc()、assert()
    fork()、waitpid()、yield()、exit()、gettime_msec()
    schedule()、proc_run()、sched_class_enqueue()、
    sched_class_pick_next()、sched_class_dequeue()

时钟和系统调用：
    ticks 为全局时钟 tick；gettime_msec() 返回 ticks * 10
    可在 proc_struct 中保存每进程 cpu_ticks，并在时钟中断中累加

[GUARANTEE]
必须实现的 FIFO 接口：

```c
static void FIFO_init(struct run_queue *rq);
static void FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *FIFO_pick_next(struct run_queue *rq);
static void FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc);
struct sched_class fifo_sched_class;
```

测试程序 `user/sched_bench.c` 必须包含：
- 4 个优先级分别为 1、2、3、4 的子进程；
- 固定工作量的批处理响应阶段；
- 固定时间窗内通过 `yield()` 竞争 CPU 的共享阶段；
- 每个工作进程的响应、周转、等待、CPU 时间和调度次数输出；
- 整个批次的 makespan、吞吐量以及高/低优先级份额输出。

[SPECIFICATION]

## FIFO_init

**Pre-Condition**：
- `rq` 非空；运行队列尚未使用。

**Post-Condition**：
- `rq->run_list` 为空链表，`rq->proc_num == 0`，
  `rq->max_time_slice == MAX_TIME_SLICE`，未使用的
  `rq->lab6_run_pool` 为 `NULL`。

## FIFO_enqueue

**Pre-Condition**：
- `rq`、`proc` 非空，进程尚未加入运行队列。

**Post-Condition**：
- 进程节点被追加到 `rq->run_list` 尾部，`proc->rq = rq`，
  `rq->proc_num` 增加 1。
- 重复入队或节点状态异常必须由断言发现。

## FIFO_dequeue

**Pre-Condition**：
- `proc` 属于 `rq`，节点位于运行队列链表中。

**Post-Condition**：
- 使用 `list_del_init()` 移除节点，`proc->rq = NULL`，
  `rq->proc_num` 减少 1。

## FIFO_pick_next

**Pre-Condition**：
- `rq` 非空。

**Post-Condition**：
- 队列为空返回 `NULL`；否则返回 `run_list` 中第一个节点对应的进程。
- 选择过程不修改队列顺序。

## FIFO_proc_tick

**Pre-Condition**：
- `rq` 非空，`proc` 是当前进程或为 `NULL`。

**Post-Condition**：
- 非抢占式 FIFO 不因普通时钟 tick 设置 `need_resched`；进程仍通过
  退出、阻塞或主动 `yield()` 触发重新调度。

## sched_bench

**Pre-Condition**：
- 内核已经完成进程、时钟和调度器初始化。

**Post-Condition**：
- 批处理阶段：4 个相同工作量子进程完成后，输出各进程的
  `response_ms`、`turnaround_ms`、`cpu_ms`、`waiting_ms`、`runs`
  以及批次 makespan、平均响应、平均周转和吞吐量。
- 共享阶段：4 个子进程在固定时间窗内运行并主动 `yield()`，输出每个
  进程的 `chunks`、`cpu_ms`、`runs` 以及高/低优先级比例。
- 测试程序结束时所有子进程已被父进程回收，不留下僵尸进程。

**Requirements**：
- FIFO 的队列操作应为 O(1)，不得使用斜堆或引入不必要的调度策略。
- 测试指标必须是可由程序自动计算的数值，不能只输出主观描述。
- 调度类切换不要通过修改 Makefile 实现，保持通过 `sched_init()` 中
  的一行 `sched_class` 赋值切换。
````

#### 6. Challenge 1 验证结果

- `default_sched_fifo.c` 编译通过，FIFO 的链表入队、出队、队首选择和
  非抢占节拍处理均可正常工作。
- `sched_bench` 在 FIFO 下运行时，批处理阶段每个子进程只被调度一次，
  响应时间呈明显的到达顺序递增；共享阶段四个进程获得的工作块和 CPU
  时间基本相等。
- 将 `sched_init()` 中的调度类改为 `stride_sched_class` 后，使用同一个
  `sched_bench` 程序，观察到平均首次响应时间下降、调度次数增加，并且
  高/低优先级 CPU 份额接近 4:1。
- 新增的统计接口返回的是当前进程的真实运行统计，测试程序能够以统一的
  指标比较两种调度器，而不是依赖随机输出的 `acc` 数进行主观判断。

---

## 五、测试与验证

### 1. make qemu 运行截图

![alt text](image/image-14.png)

### 2. make grade 测试结果

![alt text](image/image-15.png)

---

## 六、实验总结与收获

### 对操作系统的理解

通过本次实验，我进一步理解了进程调度中“调度机制”和“调度策略”的分离。时钟中断只负责产生节拍并更新调度状态，真正切换进程由 `schedule()` 和 `proc_run()` 完成；调度类则通过统一接口决定入队、出队以及选择哪个进程运行。这种分层使 RR、FIFO 和 Stride 能够共享同一套调度框架，只需替换 `struct sched_class` 对象即可切换策略。

同时，我认识到调度器状态的一致性非常重要：`proc->rq`、`run_link`、斜堆节点和 `proc_num` 必须同步维护，`need_resched` 只能作为延迟调度请求，不能随意在中断中直接切换上下文。FIFO 实现简单、切换开销低，但存在队首阻塞；RR 能保证基本公平；Stride 则能按优先级比例分配 CPU，但需要更多调度和数据结构维护。不同算法没有绝对优劣，应根据吞吐量、响应时间、公平性和优先级需求选择。

### AI 协作开发的经验

本次实验让我体会到，AI 生成代码的质量很大程度上取决于提示词是否准确。使用包含任务说明、依赖信息、接口清单和行为规格的结构化提示词，可以减少 AI 臆造字段和接口的情况。编写提示词前必须先核对工程中的真实数据结构和已有函数，并明确边界条件、状态约束以及禁止修改的文件。

另一方面，不能直接把 AI 输出当作正确结果。生成代码后仍需通过编译、`make grade` 和 QEMU 实验验证，尤其要检查队列状态、异常路径、计数指标和测试样例是否被不当修改。通过“描述需求—生成实现—运行验证—定位差异—修正代码”的循环，可以提高开发效率，也能加深自己对操作系统机制的理解。
