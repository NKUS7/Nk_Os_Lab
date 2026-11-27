## 功能模块一：异常入口与系统调用分发

```text
[PROMPT]
**任务**：修改 `kern/trap/trap.c` 中的 `void exception_handler(struct trapframe *tf)`，以及 `kern/syscall/syscall.c` 中的 `void syscall(void)`、`static int sys_exit(uint64_t arg[])`、`static int sys_fork(uint64_t arg[])`、`static int sys_wait(uint64_t arg[])`、`static int sys_exec(uint64_t arg[])`、`static int sys_yield(uint64_t arg[])`、`static int sys_kill(uint64_t arg[])`、`static int sys_getpid(uint64_t arg[])`、`static int sys_putc(uint64_t arg[])`、`static int sys_pgdir(uint64_t arg[])`。实现用户态通过 `ecall` 发起系统调用后，经异常入口识别、系统调用分发、内核语义落地，最终把返回值写回用户态 trapframe 的完整闭环。

**操作要求**：必须先阅读工程实际代码，严格依据 `struct trapframe`、`current->tf`、`libs/unistd.h`、`user/libs/syscall.c` 中真实系统调用号、参数寄存器约定和返回寄存器约定进行实现。保留文件中现有逻辑，只补全或完善上述函数及必要内部辅助逻辑；不要删除既有逻辑，不要修改无关文件。`exception_handler` 只重点处理 `CAUSE_USER_ECALL` 这一类情况，识别到用户态系统调用后必须按实际字段将 `epc/sepc` 前移，避免返回后重复执行同一条 `ecall`。`syscall()` 从当前进程 trapframe 取出系统调用号和参数并分发，系统调用号通常由 `a0` 保存、参数由 `a1` 到 `a5` 保存，但必须以工程真实封装为准。分发表必须保证边界正确，未实现或非法编号不得当作有效请求处理。涉及用户指针的参数不得直接信任，必须结合 `user_mem_check` 和当前进程地址空间做合法性判断。所有返回值必须写回用户可见的返回寄存器，具体字段以实际 trapframe 定义为准，不得硬编码臆造。

**输出要求**：直接进行文件操作，以工程真实代码为准修改上述实际文件；不要引入无关功能；不要修改 `struct trapframe`、用户态系统调用封装和既有函数签名。

[RELY]
- `kern/trap/trap.c` 中已有 `exception_handler` 骨架、异常原因宏、`print_trapframe` 等可用接口。
- `kern/syscall/syscall.c` 中已有 `syscall()` 和各 `sys_*` 骨架。
- `current` 和 `current->tf` 提供当前进程及其 trapframe。
- `trapframe`、`pushregs`、`sstatus`、`sepc`、`scause` 等结构和寄存器状态用于异常处理。
- `do_exit`、`do_fork`、`do_wait`、`do_execve`、`do_yield`、`do_kill` 是系统调用落到进程管理层的入口。
- `cputchar` 负责字符输出；`user_mem_check` 用于检查用户参数；`libs/unistd.h` 和 `user/libs/syscall.c` 决定调用链入口形式。
- 系统调用编号和参数位置必须与用户态封装保持一致。

[GUARANTEE]
必须实现或完善：
```c
void exception_handler(struct trapframe *tf);
void syscall(void);
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
```
可以添加内部辅助函数、局部变量、注释和与现有系统调用号一致的 `case` 分支；不得修改上述函数签名，不得修改 `struct trapframe`，不得破坏 trap 返回路径，不得引入与系统调用链路无关的功能。

[SPECIFICATION]
## exception_handler
**Pre-Condition**：trapframe 已由汇编入口建立；`tf` 指向当前 Trap frame；`scause` 等字段可读。
**Post-Condition**：当原因为 `CAUSE_USER_ECALL` 时，正确前移 `epc/sepc`，调用 `syscall()` 完成系统调用；非目标异常按工程既有方式处理或保留既有逻辑。
**Case 1**：用户态 `ecall`：识别原因、前移 epc、进入系统调用分发。
**Case 2**：非用户态系统调用：不得误当系统调用处理，不得破坏既有异常处理逻辑。

## syscall
**Pre-Condition**：`current->tf` 有效；用户态已按约定把系统调用号和参数放入 trapframe。
**Post-Condition**：从真实 trapframe 字段取号与参数，按边界正确分发到对应 `sys_*`；将返回值写入用户可见返回寄存器；非法编号有明确处理。
**Case 1**：合法编号：调用对应 `sys_*` 并写回结果。
**Case 2**：非法或未实现编号：不得越界分发，不得返回未定义语义。

## sys_*
**Pre-Condition**：`arg[]` 中参数由 `syscall()` 按真实约定准备；涉及用户指针时需可检查。
**Post-Condition**：`sys_exit` 转入 `do_exit`；`sys_fork` 转入 `do_fork` 并返回子进程 PID 语义；`sys_wait` 转入 `do_wait` 并正确处理用户状态码指针；`sys_exec` 校验用户参数后转入 `do_execve`；`sys_yield` 转入 `do_yield`；`sys_kill` 转入 `do_kill`；`sys_getpid` 返回当前 PID；`sys_putc` 经 `cputchar` 输出；`sys_pgdir` 按工程既有方式输出页表信息。所有返回值均按统一路径回到用户态。
```

## 功能模块二：创建加载第一个用户进程

```text
[PROMPT]
**任务**：修改 `kern/process/proc.c` 中的 `static int init_main(void *arg)`、`static struct proc_struct *alloc_proc(void)`、`int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)`、`int do_wait(int pid, int *code_store)`、`static int user_main(void *arg)`、`static int kernel_execve(const char *name, unsigned char *binary, size_t size)`、`int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)`、`static int load_icode(unsigned char *binary, size_t size)`。实现从内核线程启动过渡到第一个用户程序真正执行，并保证用户程序退出后父进程可等待回收的完整启动链。

**操作要求**：必须先阅读工程实际代码，严格依据已有 `proc_struct`、`mm_struct`、`vma_struct`、`trapframe`、ELF 结构、`KERNEL_EXECVE`/`KERNEL_EXECVE2` 宏、`KSTACKSIZE`、`USTACKTOP`、`USTACKSIZE`、`SSTATUS_SPP`、`SSTATUS_SPIE`、`PTE_U` 等真实定义实现。保留现有代码，只补全或完善上述函数及必要内部逻辑；不要删除既有逻辑，不要修改无关文件，不要修改既有函数签名和 `struct trapframe` 布局。`kernel_execve` 不能只调用 `do_execve`，必须搭出从内核态回到用户态所需的执行上下文并进入 trap 返回路径。`load_icode` 必须正确解析 ELF、建立虚拟内存布局、装入代码段和数据段、创建用户栈，并把用户入口、用户栈指针和 `sstatus` 特权级信息设置到实际 trapframe 字段中。`do_execve` 替换当前进程映像时必须先处理旧 `mm` 回收，再装载新程序。`do_wait` 必须保证父子关系、僵尸态回收和睡眠唤醒逻辑一致。

**输出要求**：直接进行文件操作，以工程真实代码为准修改实际文件；不要引入无关功能；不得修改 `do_execve`、`kernel_thread`、`do_wait` 等既有函数签名，不得臆造 trapframe 字段偏移。

[RELY]
- `proc_init` 建立 `idleproc`，由它创建 `init_main` 所在内核线程。
- `init_main` 创建 `user_main` 并通过 `do_wait` 等待后续用户进程退出。
- `user_main` 通过嵌入镜像中的用户程序二进制符号调用 `kernel_execve`。
- `kernel_execve` 负责搭出回用户态所需执行上下文；`do_execve` 负责回收旧地址空间并触发新程序加载；`load_icode` 负责 ELF 解析、地址空间建立、用户栈和 trapframe 设置。
- 可借助：`proc_struct`、`mm_struct`、`vma_struct`、`trapframe`、`elfhdr`、`proghdr`、`mm_map`、`dup_mmap`、`exit_mmap`、`page_insert`、`pgdir_alloc_page`、`lcr3/lsatp`、`user_mem_check`、`set_proc_name`、`wakeup_proc`、`schedule` 等。
- `KSTACKSIZE`、`USTACKTOP`、`USTACKSIZE`、`SSTATUS_SPP`、`SSTATUS_SPIE`、`PTE_U`、`PTE_R/W/X/V` 等常量决定用户栈、权限位和 trapframe 最终形态。

[GUARANTEE]
必须实现或完善：
```c
static int init_main(void *arg);
static struct proc_struct *alloc_proc(void);
int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags);
int do_wait(int pid, int *code_store);
static int user_main(void *arg);
static int kernel_execve(const char *name, unsigned char *binary, size_t size);
int do_execve(const char *name, size_t len, unsigned char *binary, size_t size);
static int load_icode(unsigned char *binary, size_t size);
```
可以添加内部辅助标签、局部变量和注释；不得修改上述函数签名，不得修改 `struct trapframe` 和既有启动链无关接口，不得引入与“内核线程到第一个用户进程”无关的功能。

[SPECIFICATION]
## alloc_proc / kernel_thread
**Pre-Condition**：进程管理全局结构已初始化或可初始化；内核栈和进程控制块可分配。
**Post-Condition**：`alloc_proc` 正确初始化 `proc_struct` 必要字段；`kernel_thread` 创建内核线程并准备好可调度上下文。
**Case 1**：普通内核线程创建：返回有效进程/线程语义。
**Case 2**：资源分配失败：按工程既有方式处理，不得留下半初始化进程。

## init_main / user_main
**Pre-Condition**：`init_main` 作为启动控制线程运行；`user_main` 可被创建。
**Post-Condition**：`init_main` 创建 `user_main` 并通过 `do_wait` 收束启动流程；`user_main` 选择嵌入用户二进制并调用 `kernel_execve`，完成从内核线程到用户进程的过渡。
**Case 1**：用户程序成功装载：进入用户态执行。
**Case 2**：等待或创建失败：不得破坏启动控制点，按既有逻辑处理。

## kernel_execve / do_execve / load_icode
**Pre-Condition**：`kernel_execve` 收到程序名和二进制；`do_execve` 可替换当前进程映像；`load_icode` 可解析 ELF。
**Post-Condition**：`kernel_execve` 完成 `do_execve` 后进入 trap 返回路径，使 CPU 从用户入口执行；`do_execve` 先回收旧 `mm` 再加载新程序；`load_icode` 正确建立新虚拟内存布局、装入段、创建用户栈，并在真实 trapframe 字段中设置用户入口、用户栈指针和 `sstatus` 特权级信息。
**Case 1**：合法 ELF：完成装载并可 `sret` 到用户态。
**Case 2**：ELF 或映射失败：按工程既有错误路径处理，不得留下不可调度或半替换状态。

## do_wait
**Pre-Condition**：当前进程可作为父进程等待子进程；`pid` 和 `code_store` 按工程约定传入。
**Post-Condition**：正确等待目标子进程，处理僵尸态回收、父子关系和睡眠唤醒；用户状态码指针按需校验并写回。
**Case 1**：有可回收子进程：完成回收并返回正确语义。
**Case 2**：无目标子进程或需睡眠：与调度和唤醒逻辑一致，不得造成永久睡眠或僵尸无人回收。
```

## 功能模块三：复制用户进程

```text
[PROMPT]
**任务**：修改 `kern/process/proc.c` 中的 `int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)`、`static int copy_mm(uint32_t clone_flags, struct proc_struct *proc)`，修改 `kern/mm/vmm.c` 中的 `int dup_mmap(struct mm_struct *to, struct mm_struct *from)`，修改 `kern/mm/pmm.c` 中的 `int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share)`。实现父进程执行环境复制成子进程的完整链路：创建子进程控制块、内核栈、trapframe 和用户地址空间映像，使子进程可被调度并具有标准 `fork` 语义。

**操作要求**：必须先阅读工程实际代码，严格依据已有 `proc_struct`、`mm_struct`、`vma_struct`、`trapframe`、页表操作和锁接口实现。保留现有代码，只补全或完善上述函数及必要内部逻辑；不要删除既有逻辑，不要修改无关文件，不要修改上述函数签名。`do_fork` 不能只做页表复制，还必须保证 trapframe、内核栈、进程关系、PID、哈希表和可调度状态正确建立。`copy_mm` 要区分普通 `fork` 复制地址空间与内核线程/共享地址空间特殊路径，兼顾 `mm_struct` 引用计数。`dup_mmap` 按 vma 粒度复制父进程合法虚拟内存区域，保持区间顺序和权限一致。`copy_range` 按页粒度复制页面内容并建立新的页表映射，确保源页内容完整、目标页映射有效、权限位语义一致，并正确处理页表更新和引用计数。涉及进程树、哈希表、状态位和内存映射的修改应在合适临界区内完成。

**输出要求**：直接进行文件操作，以工程真实代码为准修改实际文件；允许且需要修改 `kern/mm/pmm.c` 中的 `copy_range`，但不得引入与进程复制无关功能；不得修改既有函数签名，不得臆造页表或 trapframe 布局。

[RELY]
- `do_fork` 是进程复制总入口，负责组织子进程创建、进程树接入和后续调度上下文。
- `copy_mm` 决定新进程共享还是复制地址空间；普通 `fork` 路径主要体现为复制用户地址空间。
- `dup_mmap` 按 vma 粒度复制父进程合法虚拟内存区域。
- `copy_range` 按页粒度复制页面内容并建立新页表映射。
- 可借助：`alloc_proc`、`setup_kstack`、`copy_thread`、`get_pid`、`set_links`、`hash_proc`、`wakeup_proc`、`mm_create`、`setup_pgdir`、`lock_mm/unlock_mm`、`find_vma`、`get_pte`、`page_insert`、`page2kva`、`pte2page`、`alloc_page`、`current`、`proc_list`、`hash_list`、`proc_struct`、`mm_struct`、`vma_struct`、`trapframe` 等。
- 用户可见语义：父进程得到子进程 PID，子进程从 0 返回。

[GUARANTEE]
必须实现或完善：
```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);
```
可以添加内部辅助逻辑、局部变量和注释；不得修改上述函数签名，不得修改无关接口，不得引入与进程复制、地址空间复制和页复制无关的功能。

[SPECIFICATION]
## do_fork
**Pre-Condition**：当前进程有效；`clone_flags`、`stack`、`tf` 按工程约定传入。
**Post-Condition**：分配并初始化子进程控制块、内核栈、trapframe 和 PID；按 `clone_flags` 调用 `copy_mm`；设置进程关系、哈希表、状态和调度上下文；子进程可被调度；返回父进程可见的子进程 PID 语义。
**Case 1**：普通用户进程 fork：复制地址空间，子进程从 0 返回。
**Case 2**：内核线程等特殊路径：按 `clone_flags` 不复制用户地址空间，复用同一框架。
**Case 3**：资源失败：按既有错误路径清理，不得留下半接入进程树的状态。

## copy_mm
**Pre-Condition**：目标 `proc` 已分配；当前进程 `mm` 状态可读；锁接口可用。
**Post-Condition**：普通 fork 路径为子进程建立独立 `mm` 并复制 vma/页映射；特殊路径按标志决定共享或跳过；引用计数和锁正确。
**Case 1**：需要复制：创建新 `mm`，调用 `dup_mmap` 完成复制。
**Case 2**：无需复制：按工程既有语义处理，不得误复制或破坏父进程地址空间。

## dup_mmap
**Pre-Condition**：`to`、`from` 有效；`from` 的 vma 链表可遍历。
**Post-Condition**：按 vma 粒度在 `to` 中建立对应区域，保持区间顺序、范围和权限一致；通过 `copy_range` 复制实际页映射。
**Case 1**：正常 vma：完成区域复制和页复制。
**Case 2**：复制失败：按既有错误路径回滚或清理，不得留下重叠或非法区域。

## copy_range
**Pre-Condition**：源页表 `from`、目标页表 `to` 有效；`[start,end)` 为待复制范围；`share` 按工程语义使用。
**Post-Condition**：逐页复制源页内容到新页，建立目标页表映射，权限位与源页面语义一致；页表更新和引用计数正确。
**Case 1**：源页存在：复制内容并建立有效映射。
**Case 2**：源页不存在或分配失败：按既有逻辑跳过或报错，不得建立无效映射。
```

## 功能模块四：其余系统调用功能

```text
[PROMPT]
**任务**：修改 `kern/process/proc.c` 中的 `int do_exit(int error_code)`、`int do_yield(void)`、`int do_kill(int pid)`。实现用户态系统调用中进程退出、主动让出 CPU 和终止指定进程三类进程控制动作，并与 `do_wait`、调度器和资源回收逻辑形成进程生命周期闭环。

**操作要求**：必须先阅读工程实际代码，严格依据已有 `proc_struct`、`mm_struct`、`wait_state`、`PF_EXITING`、`PROC_ZOMBIE`、`WT_CHILD`、`WT_INTERRUPTED`、`schedule`、`wakeup_proc`、`exit_mmap`、`put_pgdir`、`mm_destroy`、`unhash_proc`、`remove_links`、`local_intr_save/local_intr_restore` 等真实定义实现。保留现有代码，只补全或完善上述函数及必要内部逻辑；不要删除既有逻辑，不要修改无关文件，不要修改上述函数签名。`do_exit` 不能让 `idleproc` 和 `initproc` 退出，必须保证在变成僵尸前完成必要资源处理，正确释放用户地址空间、标记僵尸态并通知父进程回收。`do_yield` 必须与 `need_resched`、当前进程状态和中断时机保持一致，使调度器尽快重新调度。`do_kill` 修改目标进程状态标志时需考虑目标是否正在等待以及是否需要立即唤醒。涉及进程状态转换时不得在临界区外留下半更新状态，并必须与 `do_wait` 的父子关系、等待状态和僵尸回收逻辑完全匹配。

**输出要求**：直接进行文件操作，以工程真实代码为准修改实际文件；不要引入无关功能；不得修改 `do_exit`、`do_yield`、`do_kill` 既有函数签名，不得破坏调度器和等待/唤醒机制。

[RELY]
- `current` 提供当前进程；`schedule` 负责调度切换；`wakeup_proc` 负责唤醒。
- `do_wait` 与 `do_exit` 共同构成父子等待和僵尸回收闭环。
- 可借助：`user_mem_check`、`exit_mmap`、`put_pgdir`、`mm_destroy`、`unhash_proc`、`remove_links`、`local_intr_save/local_intr_restore`、`proc_struct`、`mm_struct`、`wait_state`、`PF_EXITING`、`PROC_ZOMBIE`、`WT_CHILD`、`WT_INTERRUPTED` 等。
- 用户侧看到 `exit`、`yield`、`kill` 等简单进程控制接口；内核侧看到 `do_exit`、`do_yield`、`do_kill` 与调度、回收紧密结合的处理入口。

[GUARANTEE]
必须实现或完善：
```c
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```
可以添加内部辅助逻辑、局部变量和注释；不得修改上述函数签名，不得修改无关接口，不得引入与进程退出、让出和终止无关的功能。

[SPECIFICATION]
## do_exit
**Pre-Condition**：当前进程有效；`error_code` 按工程约定传入；当前进程不是 `idleproc` 或 `initproc`。
**Post-Condition**：完成当前进程必要资源处理，释放用户地址空间并清理相关 mm 资源；将进程标记为僵尸态；按工程逻辑唤醒父进程或通知等待者；最终进入调度器，不再返回用户态。
**Case 1**：普通进程退出：资源清理、僵尸化、父进程可回收。
**Case 2**：`idleproc`/`initproc`：不得按普通进程退出路径销毁，按工程既有保护逻辑处理。
**Case 3**：存在等待父进程：与 `do_wait` 的 `WT_CHILD` 等逻辑匹配，避免僵尸无人回收或父进程永久睡眠。

## do_yield
**Pre-Condition**：当前进程可运行；调度标志和中断状态可读。
**Post-Condition**：当前进程按工程语义让出 CPU，设置或配合 `need_resched` 和进程状态，使调度器尽快重新调度；不得破坏进程状态机。
**Case 1**：正常让出：进入调度路径并保留后续可运行机会。
**Case 2**：临界状态：与中断/调度时机保持一致，不得留下半更新状态。

## do_kill
**Pre-Condition**：目标 `pid` 按工程约定传入；目标进程查找接口可用。
**Post-Condition**：向目标进程发送退出意图，按工程语义设置退出/终止标志；若目标正在等待，按需要唤醒或使其进入退出路径；不得破坏无关进程状态。
**Case 1**：目标存在且可终止：标记退出意图并配合调度/唤醒。
**Case 2**：目标不存在或不可终止：按既有错误语义返回，不得误改其他进程状态。
```