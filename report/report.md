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
| 2410796-艾思奇 |  |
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

- `kern/schedule/default_sched.c` 编译通过，定义 `default_sched_class` 后调度框架能够解析默认调度类符号。
- 当前工程 `make` 可编译生成内核镜像；注入测试需等到 Stride 调度类也定义后才能完整链接。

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

**3. `make grade` 输出结果与 QEMU 调度现象**

[待完成stride调度器后补充]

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

### 功能模块三

---

## 五、测试与验证

### 1. make qemu 运行截图


### 2. make grade 测试结果



---

## 六、实验总结与收获

### 对操作系统的理解



### AI 协作开发的经验


