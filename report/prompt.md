### 功能模块一
## 任务一

# [PROMPT]

**任务**：修改文件 `kern/process/proc.c`，实现或完善 `alloc_proc()` 函数中 Lab 6 对进程控制块调度相关字段的初始化。

`alloc_proc()` 负责分配并初始化一个新的进程控制块。Lab 6 在原有 `struct proc_struct` 的基础上增加了运行队列、时间片以及 Stride 调度相关字段，因此需要在保留前序实验初始化逻辑的基础上，补充这些调度字段的初始化，使新建进程在进入调度框架之前具有确定且合法的初始状态。

**操作要求**：你必须在项目中修改实际文件 `kern/process/proc.c`，保留文件中的现有代码，只在标有 `//lab6 function1-1 YOUR CODE update alloc_proc` 的位置完成 Lab 6 更新。不要删除或改写前序实验已经完成的其他进程控制块字段初始化，不要修改无关文件，不要修改其他函数。

必须先阅读并严格依据项目中实际的 `struct proc_struct` 定义、`alloc_proc()` 现有实现、运行队列及链表和斜堆节点的初始化接口，以及 Lab 6 调度器相关代码进行实现。不得自行假设字段类型、数据结构布局、初始化函数名称或调度参数的初始值。

实现方式不限定为某一种固定代码形式，但必须保证新增调度字段初始化完整、正确，并与项目现有的调度框架保持一致。

[RELY]

```c
// 1. 需要修改的函数

static struct proc_struct *alloc_proc(void);
// 所在文件：kern/process/proc.c

// 2. 修改位置

//lab6 function1-1 YOUR CODE update alloc_proc

// 3. 需要初始化的 Lab 6 调度字段

rq              // 运行队列相关字段
run_link        // 进程运行队列链表节点
time_slice      // 进程剩余时间片
lab6_run_pool   // Stride 调度使用的斜堆节点
lab6_stride     // Stride 调度相关参数
lab6_priority   // Stride 调度优先级
```

[GUARANTEE]

必须完成以下 Lab 6 调度字段的初始化：

1. `rq`：按照 `struct proc_struct` 中该字段的实际类型和项目现有约定，将其设置为正确的初始状态。若该字段为运行队列指针，应按照项目约定初始化为空指针。
2. `run_link`：使用项目提供的链表初始化接口，将运行队列链表节点初始化为空闲状态。
3. `time_slice`：按照 Lab 6 调度器的实际设计和项目现有默认时间片配置，设置合理的初始时间片。
4. `lab6_run_pool`：使用项目提供的斜堆节点初始化接口，将 Stride 调度使用的节点初始化为合法的独立节点状态。
5. `lab6_stride`：根据项目中 Stride 调度器的实际实现和初始化约定，设置正确的初始值。
6. `lab6_priority`：根据项目中 Stride 调度器的优先级定义和默认配置，设置合适的初始优先级。

允许添加：
- 必要的初始化语句。
- 必要的局部注释。
- 与现有数据结构相匹配的初始化代码。

但不得：
- 删除或改写前序实验对其他进程控制块字段的初始化。
- 修改 `struct proc_struct` 的定义。
- 修改 `alloc_proc()` 的函数签名。
- 修改运行队列或调度器的实现。
- 引入与进程控制块初始化无关的功能。
- 在 `alloc_proc()` 中提前将新进程加入运行队列。
- 自行臆造链表、斜堆节点的初始化接口或调度参数。
- 修改 `pmm.c` 或其他无关文件。

[SPECIFICATION]

## alloc_proc()

**Pre-Condition**：

- 前序实验的 `alloc_proc()` 函数及其已有初始化代码已经存在。
- `struct proc_struct` 已经包含 Lab 6 新增的调度相关字段。
- 项目中已经提供或实现了运行队列、链表和斜堆相关的数据结构及初始化接口。
- Lab 6 调度器已经定义了时间片、Stride 和优先级相关的使用约定。
- 当前需要在指定标记位置补充 Lab 6 初始化代码。

**Post-Condition**：

- `alloc_proc()` 保留前序实验已有的全部初始化逻辑。
- 新增的六个调度字段均得到正确初始化。
- 所有链表节点和斜堆节点均处于合法的初始状态。
- 运行队列相关指针处于符合项目约定的初始状态。
- 时间片、Stride 和优先级具有确定的初始值。
- 新创建的进程尚未被加入任何运行队列。
- 初始化后的进程控制块可以安全地交由后续进程创建和调度流程使用。

**Case 1：正常进程控制块初始化**

- 触发条件：调用 `alloc_proc()` 创建新的进程控制块。
- 执行行为：在完成原有初始化逻辑的基础上，初始化全部 Lab 6 调度相关字段。
- 预期结果：新进程控制块的所有相关字段均具有合法且确定的初始状态。

**Case 2：运行队列字段初始化**

- 触发条件：初始化 `rq` 和 `run_link`。
- 执行行为：根据实际字段类型和运行队列实现，正确初始化运行队列相关指针和链表节点。
- 预期结果：不会出现未初始化指针、非法链表节点或错误的队列归属关系。

**Case 3：Stride 调度字段初始化**

- 触发条件：初始化 `lab6_run_pool`、`lab6_stride` 和 `lab6_priority`。
- 执行行为：根据实际 Stride 调度器实现和斜堆节点定义，使用正确的初始化方式及初始参数。
- 预期结果：新进程能够安全地参与后续 Stride 调度相关操作。

**Case 4：时间片初始化**

- 触发条件：初始化 `time_slice`。
- 执行行为：依据项目中调度器的默认时间片配置和初始化约定设置初始值。
- 预期结果：时间片不会处于未定义状态，并且符合 RR 或 Stride 调度框架的实际使用要求。

**最终检查要求**：

1. 检查六个 Lab 6 调度字段是否全部初始化。
2. 检查链表节点和斜堆节点是否使用正确的初始化接口。
3. 检查时间片、Stride 和优先级是否符合项目实际约定。
4. 检查原有进程控制块初始化代码是否完整保留。
5. 检查是否存在提前将进程加入运行队列的操作。
6. 在不修改无关文件的前提下，尽可能进行编译或相关检查。

**输出要求**：直接修改项目中的 `kern/process/proc.c` 实际文件，不要仅提供代码片段或修改建议。完成后简要说明修改的位置、六个字段的初始化方式及其依据，并列出实际执行的检查结果。不得声称执行了未实际执行的编译或测试。

## 任务二

# [PROMPT]

**任务**：修改文件 `kern/trap/trap.c`，实现或完善 `interrupt_handler()` 函数中 Lab 6 对时钟中断处理逻辑的更新。

`interrupt_handler()` 负责处理系统运行过程中产生的各种中断。Lab 6 引入了 RR 和 Stride 等调度算法，调度器需要依赖时钟中断持续获得时钟节拍，以更新当前进程的剩余时间片，并在必要时设置重新调度标志。

因此，需要在保留实验三已有中断处理逻辑的基础上，完善 `IRQ_S_TIMER` 分支，使其在重新设置下一次时钟事件、更新系统时钟计数后，通过 `sched_class_proc_tick(current)` 将时钟节拍交给当前调度类处理，从而使 RR 或 Stride 调度器能够按照各自的策略更新进程时间片和 `need_resched` 状态。

**操作要求**：你必须在项目中修改实际文件 `kern/trap/trap.c`，保留文件中的现有代码，只在标有 `//lab6 function1-2 YOUR CODE update interrupt_handler` 的位置完成 Lab 6 更新。不要删除或改写实验三已有的其他中断处理逻辑，不要修改无关文件，不要修改 `interrupt_handler()` 的函数签名。

必须先阅读并严格依据项目中实际的 `interrupt_handler()` 实现、`struct trapframe` 定义、`IRQ_S_TIMER` 中断处理方式、时钟事件设置接口、时钟计数变量以及调度框架提供的 `sched_class_proc_tick()` 函数声明和实现进行修改。

不得自行假设时钟事件设置函数、时钟计数变量、当前进程指针或调度接口的名称和调用方式。不得在中断处理函数中直接实现 RR 或 Stride 的具体调度算法。

实现方式不限定为某一种固定代码形式，但必须保证时钟中断持续触发，并将时钟节拍正确传递给当前调度类处理。

[RELY]

```c
// 1. 需要修改的函数

void interrupt_handler(struct trapframe *tf);
// 所在文件：kern/trap/trap.c

// 2. 修改位置

//lab6 function1-2 YOUR CODE update interrupt_handler

// 3. 需要完善的中断分支

IRQ_S_TIMER
// 系统时钟中断

// 4. 需要使用的调度接口

sched_class_proc_tick(current);
```

[GUARANTEE]

必须完成以下时钟中断处理逻辑：

1. **重新设置下一次时钟事件**：在处理当前时钟中断时，按照项目已有的时钟事件设置接口和时间间隔，安排下一次时钟事件，确保时钟中断能够持续触发。
2. **更新时钟计数**：按照实验三已有的时钟计数更新方式，正确递增系统时钟计数，不得改变原有计数逻辑的含义。
3. **调用调度器节拍接口**：在 `current` 有效时，调用 `sched_class_proc_tick(current)`，将当前时钟节拍交给调度框架处理。
4. **保持调度算法独立**：由当前调度类负责更新进程剩余时间片和 `need_resched` 状态，不得在 `interrupt_handler()` 中直接编写 RR 或 Stride 的具体调度逻辑。
5. **保留其他中断处理逻辑**：不能删除、绕过或破坏实验三中已有的其他中断原因处理分支。

允许添加：
- 必要的时钟中断处理语句。
- 必要的条件判断。
- 必要的局部注释。

但不得：
- 修改 `interrupt_handler()` 的函数签名。
- 修改 `struct trapframe` 的定义。
- 修改 `sched_class_proc_tick()` 的函数签名或实现。
- 删除或改写其他中断原因的处理逻辑。
- 在中断处理函数中直接实现 RR 或 Stride 调度算法。
- 自行臆造时钟事件设置接口、时钟计数变量或时间间隔。
- 在 `current` 无效时调用 `sched_class_proc_tick(current)`。
- 修改 `pmm.c` 或其他无关文件。
- 引入与时钟中断及调度节拍传递无关的功能。

[SPECIFICATION]

## interrupt_handler()

**Pre-Condition**：

- 实验三已有的 `interrupt_handler()` 函数及中断处理逻辑已经存在。
- 当前系统已经具备时钟中断处理机制。
- 项目中已经定义 `IRQ_S_TIMER` 中断原因。
- Lab 6 调度框架已经提供 `sched_class_proc_tick()` 接口。
- 当前运行进程通过项目已有的 `current` 指针获取。
- 当前需要在指定标记位置补充 Lab 6 的时钟中断处理逻辑。

**Post-Condition**：

- 原有实验三中断处理逻辑完整保留。
- `IRQ_S_TIMER` 分支能够重新设置下一次时钟事件。
- 系统时钟计数按照原有方式正确更新。
- 当 `current` 有效时，将时钟节拍传递给 `sched_class_proc_tick(current)`。
- 当前调度类能够根据自身策略处理时间片消耗。
- RR 或 Stride 调度器能够通过统一的节拍接口更新相关调度状态。
- 当进程需要重新调度时，能够按照调度框架已有机制设置 `need_resched`。
- 时钟中断能够持续触发，不会因为本次处理而停止。

**Case 1：正常时钟中断处理**

- 触发条件：系统收到 `IRQ_S_TIMER` 时钟中断。
- 执行行为：按照原有逻辑设置下一次时钟事件，更新时钟计数，并检查当前运行进程是否有效。
- 预期结果：时钟事件持续产生，系统时钟计数正常更新。

**Case 2：当前进程有效**

- 触发条件：时钟中断发生时，`current` 指向有效的当前运行进程。
- 执行行为：调用 `sched_class_proc_tick(current)`，将当前时钟节拍交给调度框架。
- 预期结果：当前调度类能够根据自身算法更新进程的时间片和重新调度状态。

**Case 3：当前进程无效**

- 触发条件：时钟中断发生时，`current` 不存在或处于项目定义的无效状态。
- 执行行为：不对无效的进程指针调用 `sched_class_proc_tick()`，但仍然保证下一次时钟事件正常设置，时钟计数正常更新。
- 预期结果：不会因为无效的当前进程指针产生非法访问，同时系统时钟中断机制保持正常运行。

**Case 4：RR 调度器时钟节拍处理**

- 触发条件：当前调度类为 RR 调度类，且时钟中断发生时存在有效的当前运行进程。
- 执行行为：通过 `sched_class_proc_tick(current)` 将时钟节拍交给 RR 调度器。
- 预期结果：由 RR 调度器根据自身实现更新剩余时间片，并在需要时设置 `need_resched`，而不是由 `interrupt_handler()` 直接修改 RR 调度状态。

**Case 5：Stride 调度器时钟节拍处理**

- 触发条件：当前调度类为 Stride 调度类，且时钟中断发生时存在有效的当前运行进程。
- 执行行为：通过统一的 `sched_class_proc_tick(current)` 接口传递时钟节拍。
- 预期结果：由 Stride 调度器按照自身实现处理时间片和重新调度状态，保证调度算法与中断处理逻辑相互独立。

**最终检查要求**：

1. 检查 `IRQ_S_TIMER` 分支是否重新设置下一次时钟事件。
2. 检查系统时钟计数是否按照原有方式正确更新。
3. 检查是否在 `current` 有效时调用 `sched_class_proc_tick(current)`。
4. 检查是否保留了实验三已有的其他中断处理逻辑。
5. 检查是否错误地在中断处理函数中直接实现 RR 或 Stride 调度算法。
6. 检查时钟中断是否能够持续触发。
7. 在不修改无关文件的前提下，尽可能进行编译或相关检查。

**输出要求**：直接修改项目中的 `kern/trap/trap.c` 实际文件，不要仅提供代码片段或修改建议。完成后简要说明修改的位置、时钟中断处理流程、调度接口调用方式及其依据，并列出实际执行的检查结果。不得声称执行了未实际执行的编译或测试。

### 功能模块二

# [PROMPT]

**任务**：修改文件 `kern/schedule/default_sched.c`，实现完整的 RR（Round Robin，时间片轮转）调度模块。

RR 调度器通过维护一个先进先出的运行队列，实现多个可运行进程之间的时间片轮转调度。每个进程在获得 CPU 后拥有一定的时间片，当时间片耗尽时，调度器通过设置 `need_resched` 标记请求重新调度，使其他可运行进程有机会获得 CPU。

本任务需要在 `kern/schedule/default_sched.c` 中标有 `//lab6 function2 YOUR CODE` 的位置，实现以下五个函数，并定义 `default_sched_class`，将 RR 调度算法接入统一调度框架：

```c
static void RR_init(struct run_queue *rq);

static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);

static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);

static struct proc_struct *RR_pick_next(struct run_queue *rq);

static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**操作要求**：你必须在项目中修改实际文件 `kern/schedule/default_sched.c`，保留文件中的现有代码，只在标有 `//lab6 function2 YOUR CODE` 的位置完成 RR 调度模块的实现和必要补充。

不要删除或改写前序实验及调度框架已经存在的代码，不要修改无关文件，不要修改 `sched.h`、`proc.h` 中已有的数据结构定义，也不要修改其他调度算法的实现。

必须先阅读并严格依据项目中实际的 `struct sched_class`、`struct run_queue`、`struct proc_struct` 定义，以及通用调度框架、进程状态转换宏、链表操作接口和已有调度器实现进行编码。

不得自行假设结构体字段、函数接口、宏定义、时间片默认值或进程状态。必须保证五个 RR 调度函数与 `default_sched_class` 的接口和行为符合项目实际调度框架的要求。

实现方式不限定为某一种固定代码形式，但必须保证运行队列维护、进程入队出队、下一进程选择和时钟节拍处理完整，并与 Lab 6 通用调度框架正确配合。

[RELY]

// 1. 需要修改的文件

kern/schedule/default_sched.c

// 2. 修改位置

//lab6 function2 YOUR CODE

// 3. 需要实现的函数

static void RR_init(struct run_queue *rq);

static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);

static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);

static struct proc_struct *RR_pick_next(struct run_queue *rq);

static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);

// 4. 需要定义的调度类接口

struct sched_class default_sched_class;

[GUARANTEE]

必须实现以下五项 RR 调度操作，并将其正确接入统一调度框架。

1. **RR_init(struct run_queue *rq)**

负责初始化 RR 运行队列。

要求：
- 使用项目已有的链表初始化接口初始化 `run_list`。
- 正确初始化运行队列中的进程数量 `proc_num`。
- 根据项目已有的时间片配置，初始化 `max_time_slice`。
- 不得在初始化过程中加入任何进程。
- 不得破坏运行队列中其他已有字段或初始化约定。

2. **RR_enqueue(struct run_queue *rq, struct proc_struct *proc)**

负责将可运行进程加入 RR 运行队列。

要求：
- 根据实际数据结构，将进程的 `run_link` 插入运行队列。
- 使用 `list_add_before()` 等项目已有接口维护先进先出的队列顺序。
- 正确维护进程的 `rq` 字段，使其反映当前所属运行队列。
- 正确维护 `proc_num`。
- 按照项目已有约定，为新入队进程设置合适的时间片。
- 防止同一个进程重复入队。
- 使用 `assert()` 等机制检查必要的前置条件。
- 不得破坏已有队列中其他进程的顺序。

3. **RR_dequeue(struct run_queue *rq, struct proc_struct *proc)**

负责将指定进程从 RR 运行队列中移除。

要求：
- 根据实际队列关系找到并移除进程的 `run_link`。
- 使用 `list_del_init()` 等项目已有接口完成节点删除及重新初始化。
- 正确更新进程的 `rq` 字段。
- 正确递减 `proc_num`。
- 防止对未入队进程或不属于当前运行队列的进程执行非法删除。
- 保证出队后链表结构完整，不留下悬空或未初始化节点。
- 使用必要的断言检查运行队列和进程之间的归属关系。

4. **RR_pick_next(struct run_queue *rq)**

负责从 RR 运行队列中选择下一个可运行进程。

要求：
- 使用 `list_empty()` 判断运行队列是否为空。
- 当队列为空时返回 `NULL`。
- 当队列非空时，通过 `list_next()` 获取队首节点。
- 使用 `le2proc()` 将链表节点转换为对应的 `struct proc_struct *`。
- 返回队首的可运行进程。
- 不得在该函数中擅自破坏运行队列链表结构。
- 不得错误地修改 `proc_num` 或进程所属队列。

5. **RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)**

负责处理当前进程获得的一个时钟节拍。

要求：
- 按照项目中 RR 调度器的时间片约定，正确处理当前进程的剩余时间片。
- 在时间片有效时，正确递减 `time_slice`。
- 当时间片耗尽时，正确设置 `need_resched`，通知调度框架重新调度。
- 不得在该函数中直接执行进程切换。
- 不得在该函数中直接调用其他调度算法的实现。
- 正确处理空指针、无效时间片和空闲进程等边界情况，具体处理方式必须符合项目现有约定。

6. **default_sched_class**

负责将 RR 调度器接入统一调度框架。

要求：
- 按照 `sched.h` 中 `struct sched_class` 的真实定义初始化调度类对象。
- 正确关联 RR 调度器的五个操作函数。
- 保持结构体成员顺序、成员类型和接口签名完全一致。
- 确保通用调度框架能够通过 `default_sched_class` 调用 RR 调度器的各项操作。
- 不得臆造额外的调度类成员或修改统一调度接口。

允许添加：
- 五个 RR 调度函数的完整实现。
- `default_sched_class` 的定义。
- 必要的局部辅助代码和注释。
- 与现有代码风格一致的断言和边界检查。

但不得：
- 修改 `struct sched_class` 的定义。
- 修改 `struct run_queue` 的定义。
- 修改 `struct proc_struct` 的定义。
- 修改其他调度算法的实现。
- 删除前序实验已有代码。
- 修改进程创建、销毁或上下文切换等无关逻辑。
- 在 RR 调度器中实现 Stride 调度算法。
- 引入与 RR 调度无关的功能。

[SPECIFICATION]

## RR_init()

**Pre-Condition**：

- `rq` 指向一个有效的运行队列结构体。
- 项目中已经定义 `struct run_queue`。
- 项目中已经提供链表初始化接口。
- Lab 6 调度框架已经定义运行队列最大时间片的配置约定。

**Post-Condition**：

- `run_list` 被初始化为空链表。
- `proc_num` 被初始化为 0。
- `max_time_slice` 被设置为符合项目约定的最大时间片。
- 不向运行队列中添加任何进程。
- 运行队列处于可以正常接受进程入队操作的状态。

**Case 1：正常初始化**

- 触发条件：调用 `RR_init(rq)`。
- 执行行为：初始化运行队列链表、进程数量和最大时间片。
- 预期结果：运行队列为空，相关字段具有合法初始值。

**Case 2：初始化参数无效**

- 触发条件：传入的运行队列指针不符合项目约定。
- 执行行为：按照项目已有断言和错误处理约定处理，不得继续访问非法结构体。
- 预期结果：避免产生非法内存访问。

## RR_enqueue()

**Pre-Condition**：

- `rq` 指向有效的 RR 运行队列。
- `proc` 指向有效的进程控制块。
- 进程满足项目规定的可入队条件。
- 进程当前未处于其他运行队列中。

**Post-Condition**：

- 进程的 `run_link` 被正确插入 `run_list`。
- 进程的 `rq` 字段指向当前运行队列。
- `proc_num` 正确递增。
- 进程的 `time_slice` 按照 RR 调度规则获得合适的初始值。
- 运行队列保持先进先出的顺序。
- 不存在重复入队的情况。

**Case 1：正常进程入队**

- 触发条件：一个有效的可运行进程需要加入运行队列。
- 执行行为：将进程插入队列末尾，更新 `rq`、`proc_num` 和时间片。
- 预期结果：进程成为运行队列中的有效成员。

**Case 2：重复入队**

- 触发条件：待入队进程已经存在于运行队列中。
- 执行行为：使用断言或项目已有机制阻止重复入队。
- 预期结果：不会重复插入同一个链表节点，也不会错误增加 `proc_num`。

**Case 3：进程已经属于其他运行队列**

- 触发条件：待入队进程的 `rq` 表明其已经属于其他运行队列。
- 执行行为：按照项目已有队列归属约定处理，不得直接破坏原运行队列。
- 预期结果：不会造成进程同时属于多个运行队列。

## RR_dequeue()

**Pre-Condition**：

- `rq` 指向有效的运行队列。
- `proc` 指向有效的进程控制块。
- 进程已经处于当前运行队列中。

**Post-Condition**：

- 进程的 `run_link` 被正确删除并重新初始化。
- 进程的 `rq` 字段按照项目约定恢复为空闲队列归属状态。
- `proc_num` 正确递减。
- 其他进程的运行队列顺序保持不变。

**Case 1：正常出队**

- 触发条件：指定进程已经在当前运行队列中。
- 执行行为：删除对应链表节点，更新进程所属队列和进程数量。
- 预期结果：指定进程不再属于该运行队列。

**Case 2：队列为空**

- 触发条件：当前运行队列没有任何进程。
- 执行行为：按照项目断言约定处理非法出队操作。
- 预期结果：不发生非法链表访问，队列状态不被破坏。

**Case 3：进程不属于当前队列**

- 触发条件：进程的 `rq` 与传入的 `rq` 不一致，或者进程尚未入队。
- 执行行为：使用断言等机制检查队列归属关系，避免错误删除。
- 预期结果：不会破坏其他运行队列或错误修改 `proc_num`。

## RR_pick_next()

**Pre-Condition**：

- `rq` 指向有效的运行队列。
- 运行队列中的链表结构合法。

**Post-Condition**：

- 当运行队列非空时，返回队首进程。
- 当运行队列为空时，返回 `NULL`。
- 不修改运行队列中的链表结构。
- 不改变 `proc_num` 和进程所属队列信息。

**Case 1：运行队列非空**

- 触发条件：`run_list` 中至少存在一个进程。
- 执行行为：获取队首链表节点，并通过 `le2proc()` 转换为进程控制块指针。
- 预期结果：返回队首可运行进程。

**Case 2：运行队列为空**

- 触发条件：`run_list` 为空。
- 执行行为：通过 `list_empty()` 判断队列状态。
- 预期结果：返回 `NULL`，不执行非法链表转换。

## RR_proc_tick()

**Pre-Condition**：

- `rq` 指向有效的运行队列。
- `proc` 指向当前需要处理时钟节拍的进程。
- 时钟中断处理函数能够通过调度框架调用该函数。

**Post-Condition**：

- 当前进程的剩余时间片按照 RR 规则正确更新。
- 时间片耗尽时设置 `need_resched`。
- 时间片未耗尽时不提前触发重新调度。
- 不直接执行进程切换。
- 不破坏运行队列及进程控制块的其他字段。

**Case 1：时间片正常消耗**

- 触发条件：当前进程具有有效的剩余时间片。
- 执行行为：按照项目约定递减 `time_slice`。
- 预期结果：剩余时间片正确减少，未耗尽时不设置新的重新调度请求。

**Case 2：时间片耗尽**

- 触发条件：当前进程的时间片已经耗尽，或者本次节拍使时间片达到耗尽状态。
- 执行行为：按照项目时间片边界约定设置 `need_resched`。
- 预期结果：通知通用调度框架重新选择下一个进程。

**Case 3：空闲进程**

- 触发条件：当前处理的进程为项目定义的空闲进程。
- 执行行为：参考项目现有空闲进程判断方式，避免对空闲进程执行不符合 RR 约定的时间片处理。
- 预期结果：空闲进程不会破坏正常 RR 调度流程。

**Case 4：无效时间片**

- 触发条件：进程剩余时间片已经为 0 或处于项目定义的无效状态。
- 执行行为：根据 RR 调度规则和现有调度框架约定正确设置重新调度状态。
- 预期结果：不会出现时间片无效时继续错误递减或产生整数下溢的情况。

## default_sched_class

**Pre-Condition**：

- `struct sched_class` 已经在 `sched.h` 中定义。
- RR 五个调度函数已经实现。
- 通用调度框架需要通过调度类对象调用具体调度算法。

**Post-Condition**：

- `default_sched_class` 被正确定义。
- 其五个成员分别关联：
  - `RR_init`
  - `RR_enqueue`
  - `RR_dequeue`
  - `RR_pick_next`
  - `RR_proc_tick`
- 调度框架能够通过统一接口调用 RR 调度算法。
- 不改变通用调度框架的原有接口。

**Case 1：调度类初始化**

- 触发条件：系统初始化并选择默认调度类。
- 执行行为：通过 `default_sched_class` 获取 RR 调度操作函数。
- 预期结果：五个调度接口均能够正确调用。

**Case 2：调度框架调用 RR 接口**

- 触发条件：通用调度框架执行运行队列初始化、入队、出队、进程选择或时钟节拍处理。
- 执行行为：分别调用对应的 RR 调度函数。
- 预期结果：RR 调度器能够完整参与进程调度流程。

**Case 3：接口不匹配**

- 触发条件：`struct sched_class` 的实际成员与预期存在差异。
- 执行行为：重新检查 `sched.h` 中的成员声明、函数指针类型和顺序。
- 预期结果：确保 `default_sched_class` 的定义与工程真实接口完全一致。

## 综合调度流程要求

RR 调度器必须保证以下流程能够正常工作：

1. 系统初始化时，通过 `RR_init()` 初始化运行队列。
2. 可运行进程通过 `RR_enqueue()` 加入运行队列。
3. 调度框架通过 `RR_pick_next()` 选择队首进程。
4. 进程不再处于运行队列时，通过 `RR_dequeue()` 正确移除。
5. 时钟中断发生时，通过 `RR_proc_tick()` 更新当前进程的剩余时间片。
6. 当时间片耗尽时，设置 `need_resched`，由通用调度框架完成后续重新调度。

整个过程中必须保证以下状态的一致性：

- `run_link`：正确反映进程是否处于运行队列中。
- `rq`：正确记录进程所属的运行队列。
- `proc_num`：准确记录运行队列中的进程数量。
- `time_slice`：正确反映进程剩余时间片。
- `need_resched`：正确反映当前进程是否需要重新调度。

## 最终检查要求

1. 检查五个 RR 函数是否全部实现。
2. 检查 `default_sched_class` 是否正确定义并关联五个 RR 函数。
3. 检查运行队列初始化是否正确。
4. 检查进程入队和出队是否正确维护 `run_link`、`rq` 和 `proc_num`。
5. 检查是否能够正确选择队首进程。
6. 检查时间片是否按照 RR 规则递减。
7. 检查时间片耗尽时是否正确设置 `need_resched`。
8. 检查空队列、重复入队、非法出队、空闲进程和无效时间片等边界情况。
9. 检查是否使用了项目已有的链表接口、进程转换宏和断言机制。
10. 检查是否保留了原有代码，没有修改无关文件。
11. 执行项目支持的编译和测试，优先执行 `make grade`，确认 RR 调度模块能够通过测试。

**输出要求**：直接修改项目中的 `kern/schedule/default_sched.c` 实际文件，不要仅提供代码片段或修改建议。

### 功能模块三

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

### challeng1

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