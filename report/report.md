# 操作系统实验报告

## 实验基本信息

| 项目 | 内容 |
|------|------|
| **实验名称** | Lab 5: [用户进程管理] |
| **小组成员** | 2410796-艾思奇、2412806-阳雨洁 |
| **完成日期** | 2026-11-27 |

### 小组分工

| 成员 | 负责的练习/模块 |
|------|----------------|
| 2410796-艾思奇 | 功能模块四、分支任务 |
| 2412806-阳雨洁 | 功能模块一、功能模块二、功能模块三 |

---

## 一、实验目的

1. [理解 RISC-V 的 M/S/U 特权级划分，以及用户态与内核态之间通过异常/返回指令完成切换的机制]
2. [掌握系统调用从用户态 `ecall`、Trap 入口、系统调用分发到 `sret` 返回用户态的完整闭环]
3. [理解第一个用户进程的启动方式：内核线程通过 `kernel_execve → do_execve → load_icode` 建立用户地址空间，并借助 Trap 返回路径第一次进入用户态]
4. [理解 `fork` 的进程复制链路：PCB、内核栈、trapframe、vma 与页表映射的按页复制]
5. [理解进程退出、等待与回收的协作关系：`do_exit` 僵尸化、`do_wait` 收尾回收、`initproc` 托孤]
6. [理解 Lab2/Lab3/Lab4 的前置代码如何支撑 Lab5 的系统调用、用户进程与地址空间管理]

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

- 在 Lab1 中已经介绍过 RISC-V 的特权级：M 态运行固件 OpenSBI，负责早期引导并向 S 态提供服务接口；S 态是内核态，操作系统内核运行在此级别；U 态是用户态，运行权限受限的普通用户程序。Lab2～Lab4 完成的是物理内存管理、页表机制、Trap 闭环、内核线程与调度，这些工作全部发生在内核态。本章要把执行流真正推进到用户态，并让用户程序在内核的管理下运行。

- 用户程序要运行起来，首先需要编译器把源代码编译为可在 CPU 上执行的目标文件。这个 ELF 目标文件里既有可执行代码，也有描述内存布局的段信息（`p_va / p_offset / p_filesz / p_memsz` 等）。内核要做的是：为程序分配物理页、按 ELF 段建立虚拟地址映射、创建用户栈和进程控制块，最后通过调度让这个用户进程开始执行。

- 用户程序与内核程序有本质区别：用户程序运行在受限制的 U 态，不能直接分配内存、访问硬件或执行特权指令。因此“用户态如何获得内核服务”成为第一个核心问题。系统调用是连接用户态与内核态的桥梁：当用户程序调用 `cprintf` 时，用户库把输出请求转换为 `SYS_putc`，通过 `ecall` 指令触发异常，CPU 从 U 态提升到 S 态并跳转到 `stvec` 指向的 `__alltraps`，随后 `trap()` 按 `scause` 分派到 `exception_handler`，再由 `syscall()` 完成具体的内核语义，最后通过 `sret` 返回用户态。

- 后续的用户进程可以从用户态陷入内核再返回用户态，但系统启动时一直处于内核态，如何第一次进入用户态？ucore 的做法是：内核线程 `user_main` 调用 `kernel_execve`，由 `do_execve/load_icode` 把用户程序的入口、用户栈指针和 `sstatus` 特权级信息写入当前内核线程的 trapframe，然后直接跳转到 `__trapret`，复用 Trap 返回路径执行 `sret`，从而第一次进入用户进程。

- 进程退出：用户态 `exit` 只是把退出意图送进内核，真正的工作由 `do_exit` 完成：先回收用户地址空间和相关页表，再把当前进程标记为僵尸态并记录退出码；随后检查父进程是否在等待，若父进程处于 `WT_CHILD` 等待状态则唤醒它；如果当前进程还有子进程，则把这些子进程重新挂到 `initproc` 名下，避免留下无人管理的进程树分支；最后必须让出 CPU，由调度器选择下一个可运行进程。父进程会在 `do_wait` 中完成真正的收尾回收，包括清除进程树关系、释放内核栈和进程控制块。只要这条链路任意一环不一致，就可能出现僵尸进程、孤儿进程或父进程永远睡眠的问题。

- 因此，本章可以归纳为四条主线：**用户态如何获得内核服务**、**第一个用户进程如何被启动**、**用户进程如何被复制**、**进程如何退出**。这四个问题分别对应本实验的四个功能模块。

| 比较项 | 内核线程 | 用户进程 |
|--------|----------|----------|
| 运行模式 | 仅在内核态运行 | 在用户态和内核态之间切换 |
| 地址空间 | 共享内核地址空间，`current->mm == NULL` | 拥有独立的用户虚拟地址空间和页表 |
| 首次运行 | `forkret → kernel_thread_entry → fn(arg)` | `kernel_execve → __trapret → sret` 进入用户入口 |
| 退出回收 | 仍由父进程 `do_wait` 回收 | 释放 mm 后僵尸化，由父进程 `do_wait` 回收 |

### 2.2 功能的逐步实现

本章实验的推进顺序是：先补齐前序实验代码，再实现异常入口与系统调用，随后打通第一个用户进程的启动链路，接着实现 `fork` 的进程复制，最后完成退出/等待/终止的进程生命周期闭环。具体步骤如下：

    0. 前置工作：补齐 Lab2 / Lab3 / Lab4 的代码

        做了什么：把 Lab2 的 First-Fit 物理内存分配器与 page_init()，Lab3 的 Trap 入口、上下文恢复和中断/异常处理，Lab4 的页表映射、调度与上下文切换、内核线程创建等代码补充到 Lab5 工程中。

        为什么先做这个：Lab5 的 pmm_init()、页表建立、用户进程调度和 Trap 返回都建立在前序实验之上；如果前置代码缺失，内核无法完成初始化，也无法建立用户地址空间或进入调度流程。

    1. 实现异常入口与系统调用分发（功能模块一）

        做了什么：在 exception_handler 中识别 CAUSE_USER_ECALL，前移 sepc 并调用 syscall()；在 syscall() 中按工程真实的寄存器约定（系统调用号在 a0，参数在 a1～a5）分发到各 sys_* 函数，并把返回值写回 a0；各 sys_* 调用 do_exit/do_fork/do_wait/do_execve/do_yield/do_kill 等进程管理入口。

        为什么接着实现这个：这是“用户态如何获得内核服务”的入口。没有系统调用链路，用户程序无法输出、fork、等待或退出，后续所有用户态测试都无法进行。

    2. 创建并加载第一个用户进程（功能模块二）

        做了什么：实现 alloc_proc 与 kernel_thread 创建内核线程；init_main 创建 user_main 并通过 do_wait 收束启动流程；user_main 通过 KERNEL_EXECVE/KERNEL_EXECVE2 调用 kernel_execve；do_execve 回收旧 mm 后调用 load_icode；load_icode 解析 ELF、建立 vma、装载各段、创建用户栈并设置用户态 trapframe；kernel_execve 切换页表后跳转 __trapret，第一次 sret 进入用户态。

        为什么然后实现这个：系统启动后必须先有“第一个用户进程”，后续的 fork、wait、kill 才有对象。

    3. 复制用户进程（功能模块三）

        做了什么：实现 do_fork 的完整创建流程（PCB、内核栈、trapframe、PID、哈希表、进程关系、可调度状态）；copy_mm 区分内核线程、CLONE_VM 共享与普通 fork 复制；dup_mmap 按 vma 复制区域；copy_range 按页分配新物理页、拷贝内容并以源权限建立目标映射。

        为什么接着实现这个：用户程序的并发与父子进程关系依赖 fork；只有复制出可调度的子进程，等待、退出与进程树回收才有实际意义。

    4. 实现退出、让出与终止（功能模块四）

        做了什么：do_exit 释放 mm、僵尸化、唤醒父进程、托孤子进程并让出 CPU；do_yield 设置 need_resched 触发重新调度；do_kill 标记 PF_EXITING 并在目标睡眠时唤醒；三者与 do_wait 的 WT_CHILD 等待/唤醒逻辑配合，形成进程生命周期闭环。

        为什么最后实现这个：只有前面能创建、运行、复制进程，退出与回收才有完整的对象和关系；它也是进程生命周期中最后补齐的一环。

    5. 运行与评测

        做了什么：编译内核与用户程序，在 QEMU 中运行 hello、yield、exit、forktest、spin 等用户程序，并通过 make grade 检验系统调用、进程创建、复制与回收相关测试。

---

## 四、实验内容与实现

<!-- 
说明：本部分按照 exercises 文档中的练习顺序组织
每个功能模块或者练习中可能包含多项任务，请根据实际情况调整
-->

### 前置工作：补齐 Lab2 / Lab3 / Lab4 代码

**负责人：** [2412806-阳雨洁]

#### 模块功能描述

Lab5 的工程骨架中保留了 `//lab2`、`//lab3`、`//lab4` 标记，需要把前序实验已经完成的内容回填，保证 Lab5 能在可运行的基础上继续推进。

**需要补回的内容：**

```c
// kern/mm/default_pmm.c
// First-Fit 分配器的 init / init_memmap / alloc_pages / free_pages / nr_free_pages
// 以及 default_pmm_manager 注册

// kern/mm/pmm.c
static void page_init(void);
void page_remove(pde_t *pgdir, uintptr_t la);
int  page_insert(pde_t *pgdir, struct Page *page, uintptr_t la, uint32_t perm);

// kern/trap/trap.c
void interrupt_handler(struct trapframe *tf);
void exception_handler(struct trapframe *tf);

// kern/trap/trapentry.S
.macro RESTORE_ALL
__alltraps

// kern/schedule/sched.c
void schedule(void);

// kern/process/switch.S
void switch_to(struct context *from, struct context *to);

// kern/process/proc.c
alloc_proc / copy_thread / do_fork / proc_init / proc_run / cpu_idle
```

**功能说明：**

- `page_init()`：从 DTB 读取物理内存范围，在内核镜像之后建立 `pages` 描述符数组，把内核镜像、OpenSBI 和描述符数组自身标记为 Reserved，再把剩余空闲页通过 `init_memmap()` 注册给 PMM。
- First-Fit 分配器：空闲块按物理地址有序组织；分配时从头扫描，选择第一个满足 `property >= n` 的块；释放时按地址插入并合并前后相邻空闲块。
- `page_insert()` / `page_remove()`：在 `get_pte()` 定位页表项的基础上建立/更新或幂等撤销映射，维护物理页引用计数、PTE 权限位和 TLB 一致性。
- `schedule()` / `switch_to()`：Round-Robin 选择下一个可运行线程（普通轮转跳过 idleproc），并按 `struct context` 的 `ra/sp/s0~s11` 顺序完成上下文保存与恢复。
- `interrupt_handler()`：处理时钟中断（更新 ticks、设置下一次事件并触发调度）、软件中断，未知中断打印 trapframe。
- `exception_handler()`：处理断点、非法指令等异常，并在 Lab5 中扩展用户态 `ecall` 与缺页异常。

#### 关于 RESTORE_ALL 的扩充

原 Lab3 的 `RESTORE_ALL` 只适用于“纯内核、无用户态”的系统：它按 trapframe 恢复通用寄存器和 `sstatus/sepc`，但默认下一次陷入时仍然使用同一个内核栈。Lab5 引入用户态后，`SAVE_ALL` 采用如下方式区分来源：

```asm
csrrw sp, sscratch, sp
bnez sp, _save_context
_restore_kernel_sp:
    csrr sp, sscratch
_save_context:
    ...
```

即：从用户态陷入时，`sscratch` 中保存的是内核栈顶，交换后 `sp` 指向内核栈；从内核态陷入时 `sscratch` 为 0，沿用当前栈。因此，**返回用户态之前必须把 `sscratch` 重新设置为本次陷入所用内核栈的栈顶**，否则下一次用户态陷入会把 trapframe 建到错误的栈上。

扩充后的 `RESTORE_ALL` 逻辑为：

```asm
# 1. 恢复 sstatus、sepc（sret 依赖）
LOAD s0, 32 * REGBYTES(sp)
csrw sstatus, s0
LOAD s0, 33 * REGBYTES(sp)
csrw sepc, s0

# 2. 根据 SPP 决定 sscratch
LOAD s0, 32 * REGBYTES(sp)
andi s0, s0, SSTATUS_SPP
bnez s0, 2f                 # 返回内核态：sscratch = 0
addi s0, sp, 36 * REGBYTES  # 返回用户态：sscratch = trapframe 基址 + 288
csrw sscratch, s0
j 3f
2:
csrw sscratch, x0
3:

# 3. 恢复 x1、x3~x31，最后恢复 x2(sp)
...
LOAD x2, 2 * REGBYTES(sp)
```

这样同时支持用户态与内核态两个方向的异常返回，并且与 `forkrets`、`kernel_execve` 中“把 `sp` 设为 `current->tf` 再跳 `__trapret`”的路径兼容。

#### 实现结果

- `default_pmm.c`、`pmm.c`、`trap.c`、`trapentry.S`、`sched.c`、`switch.S`、`proc.c` 均通过 Makefile 编译/汇编。
- 该部分完成后，Lab5 具备了物理内存管理、页表映射、Trap 处理、内核线程与调度基础，可以继续实现用户进程与系统调用。
- 编译兼容性补充：GCC 15 将 `int-conversion` 默认视为错误，骨架 `kmalloc.c` 中 `kva2page(kva)` 的 `uintptr_t → void *` 传参需要显式写为 `kva2page((void *)kva)`；该修改只影响编译，不改变语义。

---

### 功能模块一：[异常入口与系统调用分发]

**负责人：** [2412806-阳雨洁]

#### 模块功能描述

**需要实现/修改的函数：**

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

**功能说明：**

本模块负责把用户态的一次 `ecall` 变成一次真正的内核服务调用，并把结果送回用户态。它是“用户态如何获得内核服务”的入口。

    该模块在整个系统中的作用：

        异常入口识别：SAVE_ALL 建立 trapframe 后，trap() 按 scause 分派；exception_handler 判断是否为 CAUSE_USER_ECALL，只有用户态 ecall 才进入系统调用，避免把内核态 ecall 或其他异常误当系统调用。

        sepc 前移：RISC-V 的 sepc 指向触发异常的 ecall 指令本身，而 x86 的 int 指令硬件会保存下一条指令地址。因此必须在识别到用户态 ecall 后执行 tf->epc += 4，否则 sret 返回后会重复执行同一条 ecall。

        取号与取参：本工程用户库 user/libs/syscall.c 把系统调用号放在 a0，把参数 a[0]..a[4] 放在 a1..a5。syscall() 必须按这个真实约定从 current->tf 取号，并以 &tf->gpr.a1 作为参数数组起点。

        分发表边界：syscalls[] 使用指定初始化，未实现的编号为 NULL；分发前检查 num < NUM_SYSCALLS && syscalls[num] != NULL，非法编号返回 -E_INVAL，不越界访问。

        返回值：统一写入 tf->gpr.a0，sret 后用户库从 a0 读取返回值。

    需要特别处理的场景：

        用户指针校验：sys_wait 的状态码指针、sys_exec 的程序名指针属于用户地址，必须结合当前进程 mm 和 user_mem_check 做可写/可读校验，不能直接信任。

        exec 的特殊性：本工程没有面向用户的 SYS_exec 封装，用户程序由内核线程通过 kernel_execve 装载；sys_exec 仍然保留完整的参数校验与 do_execve 转发。

        fork 的 trapframe 复制：由于 sepc 在 exception_handler 中、do_fork 之前就已经前移，子进程复制到的 trapframe 不会再次执行 ecall。

    与其他模块的交互关系：

        上游：SAVE_ALL/__alltraps 建立 trapframe；trap() 按 scause 分派。

        下游：do_exit、do_fork、do_wait、do_execve、do_yield、do_kill 提供进程管理语义；cputchar 完成字符输出；print_pgdir 输出页表信息。

#### 最终提示词

完整提示词见 `report/prompt.md` 的「功能模块一」，核心任务如下：

````markdown
[PROMPT]
**任务**：修改 `kern/trap/trap.c` 中的 `void exception_handler(struct trapframe *tf)`，以及 `kern/syscall/syscall.c` 中的 `void syscall(void)`、`static int sys_exit(uint64_t arg[])`、`static int sys_fork(uint64_t arg[])`、`static int sys_wait(uint64_t arg[])`、`static int sys_exec(uint64_t arg[])`、`static int sys_yield(uint64_t arg[])`、`static int sys_kill(uint64_t arg[])`、`static int sys_getpid(uint64_t arg[])`、`static int sys_putc(uint64_t arg[])`、`static int sys_pgdir(uint64_t arg[])`。实现用户态通过 `ecall` 发起系统调用后，经异常入口识别、系统调用分发、内核语义落地，最终把返回值写回用户态 trapframe 的完整闭环。

**操作要求**：必须先阅读工程实际代码，严格依据 `struct trapframe`、`current->tf`、`libs/unistd.h`、`user/libs/syscall.c` 中真实系统调用号、参数寄存器约定和返回寄存器约定进行实现。保留文件中现有逻辑，只补全或完善上述函数及必要内部辅助逻辑；不要删除既有逻辑，不要修改无关文件。`exception_handler` 只重点处理 `CAUSE_USER_ECALL` 这一类情况，识别到用户态系统调用后必须按实际字段将 `epc/sepc` 前移，避免返回后重复执行同一条 `ecall`。`syscall()` 从当前进程 trapframe 取出系统调用号和参数并分发，系统调用号通常由 `a0` 保存、参数由 `a1` 到 `a5` 保存，但必须以工程真实封装为准。分发表必须保证边界正确，未实现或非法编号不得当作有效请求处理。涉及用户指针的参数不得直接信任，必须结合 `user_mem_check` 和当前进程地址空间做合法性判断。所有返回值必须写回用户可见的返回寄存器，具体字段以实际 trapframe 定义为准，不得硬编码臆造。

**输出要求**：直接进行文件操作，以工程真实代码为准修改上述实际文件；不要引入无关功能；不要修改 `struct trapframe`、用户态系统调用封装和既有函数签名。
````

**最终结果：**

- `kern/trap/trap.c` 与 `kern/syscall/syscall.c` 编译通过，完整工程链接通过。
- 静态核对注入的 `test_lab5_syscall()`：设置 `cause = CAUSE_USER_ECALL, epc = 0x1000, a0 = SYS_getpid` 后，`exception_handler` 使 `epc == 0x1004` 且 `a0 == current->pid`；再次以非法编号 0 调用返回 `-E_INVAL`。

---

### 功能模块二：[创建加载第一个用户进程]

**负责人：** [2412806-阳雨洁]

#### 模块功能描述

**需要实现/修改的函数：**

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

**功能说明：**

本模块负责把系统从“内核线程已经可以调度”推进到“第一个用户程序真正在 U 态执行”，并保证用户程序退出后父进程能够等待回收。

    该模块在整个系统中的作用：

        alloc_proc：分配并初始化 PCB，包括 state/pid/runs/kstack/need_resched/parent/mm/context/tf/pgdir/flags/name/exit_code/wait_state/进程树指针，为后续 fork 与 exec 提供干净对象。

        kernel_thread：把内核函数入口 fn、参数 arg 写入 trapframe 的 s0/s1，把 epc 设为 kernel_thread_entry，构造 S 态返回现场，然后交给 do_fork。

        init_main：作为启动控制线程，创建 user_main 内核线程，并通过 while (do_wait(0, NULL) == 0) schedule() 收束所有用户进程；最后打印退出信息。

        user_main：选择嵌入在内核镜像中的用户程序二进制（测试时使用 KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE)，默认使用 KERNEL_EXECVE(hello)），调用 kernel_execve。

        kernel_execve：先 do_execve 完成映像替换；成功后把 sp 设为 current->tf 并跳转 __trapret，复用 Trap 返回路径完成 sret，第一次进入用户态。

        do_execve：校验程序名；若当前进程已有旧 mm，先切回内核页表，递减引用计数并按需 exit_mmap/put_pgdir/mm_destroy；然后调用 load_icode 装载新程序，最后更新进程名。

        load_icode：创建 mm 与页目录；解析 ELF 头和程序头；对每个 PT_LOAD 段建立 vma、按页分配物理页并拷贝文件内容（BSS 部分清零）；建立用户栈 vma 并预映射栈顶 4 页；设置当前 mm/pgdir、切换 satp，并把用户入口、用户栈指针和 sstatus 特权级写入 trapframe。

    需要特别处理的场景：

        ELF 段地址不一定页对齐：本工程用户程序入口在 0x800020，p_va 带 0x20 偏移，因此拷贝时必须按 PGOFF(to) 写入 page2kva 对应偏移，不能简单从页首拷贝。

        拷贝目标不能依赖当前页表：执行 load_icode 时 satp 可能仍指向 boot_pgdir 或旧 mm，用户虚拟地址尚不可用，因此必须通过 page2kva(page) 直接访问新分配的物理页。

        返回用户态的中断窗口：trapframe 的 status 必须设置 SPP=0、SPIE=1、SIE=0；SIE 若为 1，RESTORE_ALL 先写 sstatus 后恢复寄存器的过程中可能被中断打断。

        do_wait 的用户指针：code_store 非空时先 user_mem_check；无子进程时返回 -E_BAD_PROC，有子进程但未退出时进入 WT_CHILD 睡眠，被唤醒后重新扫描。

    与其他模块的交互关系：

        上游：proc_init 创建 idleproc/initproc；kernel_thread 来自 Lab4；调度器负责在 init_main 与 user_main 之间切换。

        下游：do_wait 与 do_exit 共同完成僵尸回收；load_icode 依赖 mm_create/setup_pgdir/mm_map/pgdir_alloc_page/page_insert 等地址空间接口。

#### 最终提示词

````markdown
[PROMPT]
**任务**：修改 `kern/process/proc.c` 中的 `static int init_main(void *arg)`、`static struct proc_struct *alloc_proc(void)`、`int kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)`、`int do_wait(int pid, int *code_store)`、`static int user_main(void *arg)`、`static int kernel_execve(const char *name, unsigned char *binary, size_t size)`、`int do_execve(const char *name, size_t len, unsigned char *binary, size_t size)`、`static int load_icode(unsigned char *binary, size_t size)`。实现从内核线程启动过渡到第一个用户程序真正执行，并保证用户程序退出后父进程可等待回收的完整启动链。

**操作要求**：必须先阅读工程实际代码，严格依据已有 `proc_struct`、`mm_struct`、`vma_struct`、`trapframe`、ELF 结构、`KERNEL_EXECVE`/`KERNEL_EXECVE2` 宏、`KSTACKSIZE`、`USTACKTOP`、`USTACKSIZE`、`SSTATUS_SPP`、`SSTATUS_SPIE`、`SSTATUS_SIE`、`PTE_U` 等真实定义实现。保留现有代码，只补全或完善上述函数及必要内部逻辑；不要删除既有逻辑，不要修改无关文件，不要修改既有函数签名和 `struct trapframe` 布局。

`kernel_execve` 不能只调用 `do_execve`：成功后必须把 `sp` 设为 `current->tf` 并跳转 `__trapret`，借助 Trap 返回路径完成 `sret`，第一次进入用户态。`load_icode` 必须正确解析 ELF、建立虚拟内存布局、装入代码段和数据段（BSS 清零）、创建用户栈，并把用户入口、用户栈指针和 `sstatus` 特权级信息设置到实际 trapframe 字段中；由于装载时 satp 仍指向 boot/旧页表，写入目标必须通过 `page2kva(page)` 直接访问物理页，并按 `PGOFF(p_va)` 处理非页对齐的段。`do_execve` 替换当前进程映像时必须先切回内核页表并回收旧 `mm`，再装载新程序。`do_wait` 必须保证父子关系、僵尸态回收和 `WT_CHILD` 睡眠唤醒逻辑一致，用户状态码指针非空时先用 `user_mem_check` 校验。

**输出要求**：直接进行文件操作，以工程真实代码为准修改实际文件；不要引入无关功能；不得修改 `do_execve`、`kernel_thread`、`do_wait` 等既有函数签名，不得臆造 trapframe 字段偏移。
````

#### 实现迭代过程

本模块的实现经历了 1 次编码迭代，过程如下：

---

##### 第一次迭代

实现前先阅读了 `kern/process/proc.c`、`kern/process/proc.h`、`kern/process/entry.S`、`kern/trap/trapentry.S`、`kern/mm/vmm.c`、`kern/mm/pmm.c`、`kern/mm/memlayout.h`、`libs/elf.h`、`kern/process/switch.S`，确认了以下事实：

- `KERNEL_EXECVE`/`KERNEL_EXECVE2` 宏已经定义在 `proc.c` 中，测试构建通过 `-DTEST=xxx -DTESTSTART=... -DTESTSIZE=...` 选择嵌入二进制。
- `kernel_execve` 在骨架中未声明；它是 `static` 函数，且必须在 `user_main` 使用宏之前定义或声明。
- `forkrets` 位于 `trapentry.S`：`move sp, a0; j __trapret`；`__trapret` 执行 `RESTORE_ALL` 后 `sret`。
- 用户 ELF 的 `p_va` 为 `0x800020`，`p_offset` 为 `0x1020`，即段起始不页对齐；`testbss` 的 BSS 段 `p_filesz = 0`、`p_memsz = 0x400000`。
- `SATP_MODE_SV39 = 8`，`RISCV_PGSHIFT = 12`；satp 的低位是页表根 PPN。
- `read_csr(sstatus)` 在 `kernel_execve` 路径中可能已经置位 SIE，因此构造用户 trapframe 时必须显式清 SIE。

据此实现：

- `alloc_proc()`：`kmalloc` + `memset` 清零，逐字段设置 `PROC_UNINIT/pid=-1/kstack=0/need_resched=0/parent=NULL/mm=NULL/tf=NULL/pgdir=boot_pgdir_pa/flags=0/exit_code=0/wait_state=0`，并初始化 `list_link/hash_link`。
- `kernel_thread()`：构造 trapframe，`epc = kernel_thread_entry`、`s0 = fn`、`s1 = arg`，`status` 置 `SPP|SPIE` 并清 `SIE`，调用 `do_fork(clone_flags, 0, &tf)`。
- `user_main()`：`#ifdef TEST` 使用 `KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE)`，否则使用 `KERNEL_EXECVE(hello)`；失败则 panic。
- `init_main()`：打印 initproc 信息，`kernel_thread(user_main, NULL, 0)`；`while (do_wait(0, NULL) == 0) schedule();`；打印 `all user-mode processes have quit.` 与 `init check memory pass.`。
- `do_execve()`：`user_mem_check` 校验名字；截断到 `PROC_NAME_LEN`；旧 mm 存在时先写 satp 切回 `boot_pgdir_pa` 并 `flush_tlb()`，再 `mm_count_dec` 与清理；调用 `load_icode`；`set_proc_name`。
- `load_icode()`：创建 mm/pgdir；校验 ELF；对每个 `PT_LOAD` 建立 vma、按页 `pgdir_alloc_page`、`memset` 清零、按 `PGOFF(to)` 从内核二进制拷贝 `p_filesz` 范围内的内容；建立用户栈 vma 并预映射 4 页；设置 `current->mm/pgdir`、切换 satp；把 `tf->gpr.sp=USTACKTOP`、`tf->epc=e_entry`、`tf->status=(sstatus & ~(SPP|SIE)) | SPIE`。
- `kernel_execve()`：`static int`；`do_execve(name, strlen(name), binary, size)` 成功后执行内联汇编 `mv sp, current->tf; j __trapret`。
- `do_wait()`：校验 `code_store`；按 pid 或 `cptr` 链查找僵尸子进程；有子进程但未退出时置 `PROC_SLEEPING/WT_CHILD` 并 `schedule()`，被唤醒后重试；回收时 `unhash_proc/remove_links` 放在关中断临界区，随后 `put_kstack/kfree`。

**遇到的问题：**

- 问题一：`load_icode` 若通过用户虚拟地址 `memcpy((void *)to, ...)` 拷贝段内容，会因 satp 尚未切换到新 mm 而访问失败或写错地址。
- 原因分析：装载阶段 CPU 仍在 boot/旧页表上，新 mm 的用户地址尚未生效；必须通过 `page2kva()` 走内核直接映射。
- 问题二：`load_icode` 构造的 `tf->status` 若直接继承 `sstatus.SIE=1`，`RESTORE_ALL` 先写 sstatus 再恢复寄存器期间可能被中断打断。
- 原因分析：此时 `sscratch` 还未设置到用户返回所需的内核栈顶；必须清 SIE，使 `sret` 之后再通过 SPIE 打开中断。
- 问题三：提示词未强调 `do_wait` 的 `code_store` 是用户指针。

**问题解决策略：**

- 针对问题一：拷贝目标统一使用 `page2kva(page) + PGOFF(to)`，既避开当前 satp，也正确处理 `0x800020` 这类非页对齐段。
- 针对问题二：`tf->status = (read_csr(sstatus) & ~(SSTATUS_SPP | SSTATUS_SIE)) | SSTATUS_SPIE`，并同步修正提示词。
- 针对问题三：在 `do_wait` 内对非空 `code_store` 执行 `user_mem_check(mm, (uintptr_t)code_store, sizeof(int), 1)`。
- 针对 `kernel_execve`：以 `static int` 定义，在 `do_execve` 成功后复用 `__trapret`，不自行构造一份重复的返回汇编。

**最终结果：**

- `kern/process/proc.c` 编译通过，完整工程链接通过；`kernel_execve` 的 `static` 声明与 `user_main` 的宏调用顺序正确。
- 静态核对注入的 `test_lab5_process_create()`：idleproc 的 `pid/state/mm/tf` 与 initproc 的 `parent/state/context.ra/context.sp` 均满足断言。
- 静态核对 `load_icode`：用户入口 0x800020、用户栈顶 0x80000000、`status` 的 SPP=0/SPIE=1/SIE=0 均按要求写入 trapframe。

**关键改进点总结：**

1. [`load_icode` 通过 `page2kva()` 直接访问物理页，正确处理非页对齐段和 BSS。]
2. [用户 trapframe 显式清 SIE、置 SPIE，避免 RESTORE_ALL 恢复现场期间被中断。]
3. [第一次进入用户态复用 `__trapret`，与 fork 的首次运行链路保持一致。]
4. [旧 mm 回收前先切回内核页表，避免在已释放页表上继续运行。]
5. [`do_wait` 对用户状态码指针做合法性校验，保证 badarg 等用例的错误语义。]

---

### 功能模块三：[复制用户进程]

**负责人：** [2412806-阳雨洁]

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share);
```

**功能说明：**

本模块负责把父进程的执行环境复制成子进程：创建子进程控制块、内核栈、trapframe 和用户地址空间映像，使子进程可被调度并具有标准 `fork` 语义（父进程返回子进程 PID，子进程返回 0）。

    该模块在整个系统中的作用：

        do_fork：进程复制总入口。依次完成 MAX_PROCESS 检查、alloc_proc、设置 parent、setup_kstack、copy_mm、copy_thread；在关中断临界区内分配 PID、挂入哈希表和进程树（set_links）；最后 wakeup_proc 让子进程可调度，并返回 PID。

        copy_mm：决定地址空间策略。内核线程（current->mm == NULL）直接置 proc->mm = NULL；CLONE_VM 时共享父进程 mm 并递增引用计数；普通 fork 时新建 mm/pgdir，在 lock_mm 保护下调用 dup_mmap，成功后再递增引用计数。

        dup_mmap：按 vma 粒度遍历父进程的 mmap_list，为每个 vma 创建相同区间和权限的新 vma 并插入目标 mm，保持区间有序；随后对该区间调用 copy_range 复制实际页映射。

        copy_range：按页粒度复制。对源页表中有效的 PTE，确保目标页表存在，分配新物理页，用 page2kva 取得源/目标页的内核地址并 memcpy 整页，再以源 PTE 的权限位 page_insert 到目标页表。源页不存在时跳过；分配失败返回 -E_NO_MEM。

    需要特别处理的场景：

        内核线程与共享地址空间：copy_mm 必须区分 oldmm == NULL 与 CLONE_VM，不能把内核线程误当作普通用户进程复制。

        引用计数：普通 fork 的新 mm 在 dup_mmap 成功后才 mm_count_inc；CLONE_VM 共享 oldmm 时才递增 oldmm 的计数；失败路径必须 exit_mmap/put_pgdir/mm_destroy。

        trapframe 与首次运行：copy_thread 把 tf 复制到子进程内核栈顶，a0 置 0，用户 fork 保留用户 sp，context.ra=forkret、context.sp=proc->tf，保证首次调度从 forkret 进入 __trapret。

        并发保护：PID 分配、hash_proc、set_links 放在 local_intr_save/restore 临界区；mm 的复制由 mm_lock 保护。

    与其他模块的交互关系：

        上游：alloc_proc/setup_kstack/copy_thread 来自 Lab4 的进程创建框架；get_pid/set_links/hash_proc 维护进程树与 PID。

        下游：copy_range 依赖 get_pte/page_insert/page2kva/pte2page/alloc_page；do_wait/do_exit 依赖 do_fork 建立的父子关系。

#### 最终提示词

````markdown
[PROMPT]
**任务**：实现 `kern/process/proc.c` 中的 `int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)`、`static int copy_mm(uint32_t clone_flags, struct proc_struct *proc)`，新增 `kern/mm/vmm.c` 中的 `int dup_mmap(struct mm_struct *to, struct mm_struct *from)`，新增 `kern/mm/pmm.c` 中的 `int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share)`。实现父进程执行环境复制成子进程的完整链路：创建子进程控制块、内核栈、trapframe 和用户地址空间映像，使子进程可被调度并具有标准 `fork` 语义。

**操作要求**：必须先阅读工程实际代码，严格依据已有 `proc_struct`、`mm_struct`、`vma_struct`、`trapframe`、页表操作和锁接口实现。保留现有代码，只补全或完善上述函数及必要内部逻辑；不要删除既有逻辑，不要修改无关文件，不要修改上述函数签名。注意：`dup_mmap` 与 `copy_range` 在骨架中只有声明、没有实现，本模块需要新增其定义。

`do_fork` 不能只做页表复制，还必须保证 trapframe、内核栈、进程关系、PID、哈希表和可调度状态正确建立；PID 分配、`hash_proc`、`set_links` 应在关中断临界区内完成。`copy_mm` 要区分内核线程（`current->mm == NULL`）、`CLONE_VM` 共享地址空间和普通 fork 复制地址空间三条路径，并正确维护 `mm_struct` 引用计数；普通 fork 的 `dup_mmap` 应在 `lock_mm/unlock_mm` 保护下进行。`dup_mmap` 按 vma 粒度复制父进程合法虚拟内存区域，保持区间顺序和权限一致。`copy_range` 按页粒度复制页面内容并建立新的页表映射：源页不存在时跳过；目标页表或物理页分配失败返回 `-E_NO_MEM`；源页存在时用 `page2kva` 拷贝整页，并以源 PTE 的权限建立目标映射。本实验没有写时复制，`share` 暂不改变复制策略。

**输出要求**：直接进行文件操作，以工程真实代码为准修改实际文件；允许且需要新增 `kern/mm/pmm.c` 中的 `copy_range`，但不得引入与进程复制无关功能；不得修改既有函数签名，不得臆造页表或 trapframe 布局。
````

#### 实现迭代过程

本模块的实现经历了 1 次编码迭代，过程如下：

---

##### 第一次迭代

实现前先阅读了 `kern/process/proc.c`、`kern/process/proc.h`、`kern/mm/vmm.c`、`kern/mm/vmm.h`、`kern/mm/pmm.c`、`kern/mm/pmm.h`、`kern/mm/mmu.h`、`kern/mm/memlayout.h`、`kern/sync/sync.h`、`kern/process/switch.S`，确认了以下事实：

- `dup_mmap` 在 `vmm.h` 中有声明，但 `vmm.c` 中没有定义；`copy_range` 在 `pmm.h` 中有声明，但 `pmm.c` 中没有定义，二者都需要新增。
- `copy_range` 的 `share` 参数在本实验没有实际语义；源码中需要显式 `(void)share` 或注释说明。
- `get_pte(from, start, 0)` 不分配页表，返回 `NULL` 表示该地址所在二级页表不存在，可以整段跳过；`get_pte(to, start, 1)` 会为目标分配页表。
- `pte2page(*ptep)` 要求 PTE 有效；`page_insert` 内部会递增引用计数、撤销旧映射并失效 TLB。
- `mm_count` 在 `mm_create` 后为 0；`exit_mmap` 断言 `mm_count == 0`，因此错误清理必须在 `mm_count_inc` 之前。
- `struct context` 为 `ra/sp/s0~s11`；`copy_thread` 已提供，首次运行链路为 `forkret → forkrets → __trapret → sret`。

据此实现：

- `do_fork()`：检查 MAX_PROCESS；`alloc_proc`；设置 `parent = current`；`setup_kstack`；`copy_mm`；`copy_thread`；关中断临界区内 `get_pid/hash_proc/set_links`；`wakeup_proc`；返回 `proc->pid`。失败路径按 `put_kstack → kfree` 逆序清理。
- `copy_mm()`：`oldmm == NULL` 时置 `proc->mm = NULL` 返回 0；`CLONE_VM` 时共享 oldmm；否则 `mm_create → setup_pgdir → lock_mm(oldmm) + dup_mmap + unlock_mm`；成功后 `mm_count_inc`、设置 `proc->mm` 与 `proc->pgdir = PADDR(mm->pgdir)`；失败路径 `exit_mmap → put_pgdir → mm_destroy`。
- `dup_mmap()`：遍历 `from->mmap_list`，对每个 vma 用 `vma_create(vm_start, vm_end, vm_flags)` 创建新 vma，`insert_vma_struct` 插入目标 mm，再调用 `copy_range(to->pgdir, from->pgdir, start, end, 0)`。
- `copy_range()`：断言页对齐与 USER_ACCESS；循环中 `get_pte(from, start, 0)` 为空则跳过 `PTSIZE`；有效 PTE 时 `get_pte(to, start, 1)` 确保目标页表，取 `perm = *ptep & PTE_USER`，`alloc_page` 新页，`memcpy(page2kva(npage), page2kva(page), PGSIZE)`，`page_insert(to, npage, start, perm)`；分配或插入失败返回 `-E_NO_MEM`，插入失败时释放新页。

**遇到的问题：**

- 问题一：骨架中 `dup_mmap`/`copy_range` 只有声明没有实现，按提示词的“修改”理解会找不到函数体。
- 原因分析：这两个函数在 Lab4 阶段未引入，Lab5 需要新增定义；`vmm.h`/`pmm.h` 的声明只是接口占位。
- 问题二：`copy_range` 的 `share` 参数在本实验没有写时复制语义，若按“共享”实现会破坏 fork 的地址空间独立性。
- 原因分析：Lab5 尚无 swap/COW，只能始终复制物理页；`share` 保留为未来扩展接口。
- 问题三：`dup_mmap` 或 `copy_range` 中途失败时，已经插入的 vma 与已分配的页需要清理，否则会留下重叠区域或泄漏页。
- 原因分析：错误路径必须回到 `copy_mm` 的 `bad_dup_cleanup_mmap`，由 `exit_mmap/put_pgdir/mm_destroy` 统一清理。

**问题解决策略：**

- 针对问题一：在 `vmm.c` 新增 `dup_mmap` 定义，在 `pmm.c` 新增 `copy_range` 定义，保持与头文件声明一致。
- 针对问题二：`copy_range` 首行 `(void)share;` 并注释说明本实验不使用写时复制，始终分配新页并整页复制。
- 针对问题三：`dup_mmap` 返回 `-E_NO_MEM`，`copy_mm` 统一走 `bad_dup_cleanup_mmap`；`copy_range` 在 `page_insert` 失败时先 `free_page(npage)` 再返回。
- 针对目标页表：先用 `get_pte(to, start, 1)` 确保目标页表存在，再 `page_insert`，与 `page_insert` 内部逻辑一致。

**最终结果：**

- `kern/process/proc.c`、`kern/mm/vmm.c`、`kern/mm/pmm.c` 编译通过，完整工程链接通过。
- `do_fork` 的失败路径、`copy_mm` 的三条分支和 `dup_mmap` 的 vma 复制均与 `do_wait`/`do_exit` 的父子关系、引用计数语义一致。
- `copy_range` 能处理源页不存在、目标页表分配失败、物理页分配失败三种情况，不建立无效映射。

**关键改进点总结：**

1. [明确 `dup_mmap` 与 `copy_range` 是新增实现，而不是修改已有函数。]
2. [`copy_mm` 区分内核线程、CLONE_VM 共享与普通 fork 三条路径，引用计数与错误清理一致。]
3. [mm 复制在 `lock_mm` 保护下进行，PID/哈希表/进程树在关中断临界区完成。]
4. [`copy_range` 通过 `page2kva` 拷贝整页，权限取源 PTE 的 `PTE_USER` 位，保证语义一致。]
5. [`share` 在本实验不启用 COW，始终复制，避免误共享。]
6. [分配/插入失败返回 `-E_NO_MEM` 并释放新页，不留下半完成映射。]

---

### 功能模块四：[其余系统调用功能]

**负责人：** [2410796-艾思奇]

#### 模块功能描述

**需要实现/修改的函数：**

```c
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```

**功能说明：**

本模块负责进程生命周期中的退出、主动让出 CPU 和终止指定进程三类动作，并与 `do_wait`、调度器和资源回收逻辑形成闭环。

    该模块在整个系统中的作用：

        do_exit：用户态 exit 的最终落点。先保护 idleproc/initproc 不被普通退出路径销毁；若当前进程有 mm，先切回内核页表，递减引用计数，按需 exit_mmap/put_pgdir/mm_destroy；然后把进程置为 PROC_ZOMBIE 并记录 exit_code；在关中断临界区内唤醒处于 WT_CHILD 的父进程，并把当前进程的子进程托付给 initproc（必要时唤醒 initproc）；最后 schedule() 让出 CPU，永不返回用户态。

        do_yield：把 current->need_resched 置 1，让系统调用返回路径上的 trap() 触发 schedule()，实现主动让出 CPU；不直接改变进程状态，保证进程仍然可运行。

        do_kill：查找目标进程；目标不存在或为 idleproc/initproc 时返回 -E_INVAL；否则置 PF_EXITING，若目标处于 PROC_SLEEPING 则 wakeup_proc，使其尽快进入退出路径。

    需要特别处理的场景：

        资源释放顺序：do_exit 必须在僵尸化之前完成 mm 清理；清理前先切回 boot 页表，避免释放页表后仍在旧页表上运行。

        父进程唤醒：父进程在 do_wait 中可能处于 WT_CHILD 睡眠，do_exit 必须按 wait_state 精确唤醒，避免父进程永久睡眠。

        托孤：当前进程若有子进程，必须挂到 initproc 的 cptr 链上，否则父进程退出后子进程无人回收。

        idleproc/initproc 保护：idleproc 退出会使系统失去空闲线程；initproc 退出会破坏托孤与回收链，必须 panic 保护。

    与其他模块的交互关系：

        上游：sys_exit/sys_yield/sys_kill 从系统调用分发进入；current 提供当前进程。

        下游：exit_mmap/put_pgdir/mm_destroy 回收地址空间；wakeup_proc/schedule 完成唤醒与调度；do_wait 完成僵尸回收。

#### 最终提示词

完整提示词见 `report/prompt.md` 的「功能模块四」，核心任务如下：

````markdown
[PROMPT]
**任务**：修改 `kern/process/proc.c` 中的 `int do_exit(int error_code)`、`int do_yield(void)`、`int do_kill(int pid)`。实现用户态系统调用中进程退出、主动让出 CPU 和终止指定进程三类进程控制动作，并与 `do_wait`、调度器和资源回收逻辑形成进程生命周期闭环。

**操作要求**：必须先阅读工程实际代码，严格依据已有 `proc_struct`、`mm_struct`、`wait_state`、`PF_EXITING`、`PROC_ZOMBIE`、`WT_CHILD`、`WT_INTERRUPTED`、`schedule`、`wakeup_proc`、`exit_mmap`、`put_pgdir`、`mm_destroy`、`unhash_proc`、`remove_links`、`local_intr_save/local_intr_restore` 等真实定义实现。保留现有代码，只补全或完善上述函数及必要内部逻辑；不要删除既有逻辑，不要修改无关文件，不要修改上述函数签名。`do_exit` 不能让 `idleproc` 和 `initproc` 退出，必须保证在变成僵尸前完成必要资源处理，正确释放用户地址空间、标记僵尸态并通知父进程回收。`do_yield` 必须与 `need_resched`、当前进程状态和中断时机保持一致，使调度器尽快重新调度。`do_kill` 修改目标进程状态标志时需考虑目标是否正在等待以及是否需要立即唤醒。涉及进程状态转换时不得在临界区外留下半更新状态，并必须与 `do_wait` 的父子关系、等待状态和僵尸回收逻辑完全匹配。

**输出要求**：直接进行文件操作，以工程真实代码为准修改上述实际文件；不要引入无关功能；不得修改 `do_exit`、`do_yield`、`do_kill` 既有函数签名，不得破坏调度器和等待/唤醒机制。
````

#### 实现迭代过程

本模块的实现经历了 1 次编码迭代，过程如下：

---

##### 第一次迭代

实现前先阅读了 `kern/process/proc.c`、`kern/process/proc.h`、`kern/schedule/sched.c`、`kern/mm/vmm.c`、`kern/mm/pmm.c`、`kern/sync/sync.h`、`libs/riscv.h`，确认了以下事实：

- `struct proc_struct` 包含 `state/exit_code/wait_state/cptr/optr/yptr/parent/mm/pgdir/flags` 等字段；`PF_EXITING = 0x1`，`WT_CHILD = WT_INTERRUPTED | 0x1`，`PROC_ZOMBIE` 表示等待父进程回收。
- `exit_mmap(mm)` 断言 `mm_count(mm) == 0`；`put_pgdir` 释放顶层页目录；`mm_destroy` 释放 vma 与 mm 本身。
- `remove_links` 维护 `parent->cptr/optr/yptr` 与 `nr_process`；`unhash_proc` 从 PID 哈希表摘除。
- `schedule()` 负责选择下一个可运行进程并切换 satp/context；do_exit 必须在其后不再返回。
- 本工程 `satp` 切换需要 `write_csr(satp, ...)` + `flush_tlb()`，没有 x86 的 `lcr3`。

据此实现：

- `do_exit()`：`current == idleproc` 或 `current == initproc` 时 panic 保护；`mm != NULL` 时先切回 boot 页表，`mm_count_dec` 为 0 则 `exit_mmap/put_pgdir/mm_destroy`，并清空 `current->mm/pgdir`；设置 `PROC_ZOMBIE` 与 `exit_code`；关中断临界区内唤醒 `WT_CHILD` 父进程、把子进程托付给 initproc，并唤醒 initproc（若有僵尸子进程）；最后 `schedule()`，返回则 panic。
- `do_yield()`：`current->need_resched = 1; return 0;`。
- `do_kill()`：`find_proc(pid)`；`NULL/idleproc/initproc` 返回 `-E_INVAL`；否则 `flags |= PF_EXITING`，`state == PROC_SLEEPING` 时 `wakeup_proc`，返回 0。

**遇到的问题：**

- 问题一：do_exit 若直接释放 mm 而不先切回内核页表，后续内核代码可能仍在即将被释放的页表上运行。
- 原因分析：`put_pgdir` 会释放当前 satp 指向的顶层页目录；必须在释放前切到 `boot_pgdir_pa`。
- 问题二：init_main 返回后 `kernel_thread_entry` 会调用 do_exit；若不对 initproc 做保护，会破坏 initproc 的托孤与回收职责。
- 原因分析：initproc 是进程树的回收者，不能按普通进程销毁；应使用 panic 保护（工程既有保护逻辑）。
- 问题三：do_kill 只设置 `PF_EXITING` 时，睡眠中的目标不会自行检查标志，可能永远睡眠。
- 原因分析：需要根据目标状态决定是否 `wakeup_proc`。

**问题解决策略：**

- 针对问题一：`mm != NULL` 时先写 `satp` 指向 `boot_pgdir_pa` 并 `flush_tlb()`，再 `mm_count_dec` 与清理，最后把 `current->pgdir` 复位为 `boot_pgdir_pa`。
- 针对问题二：在 do_exit 开头对 idleproc/initproc 做 panic 保护，与提示词要求一致。
- 针对问题三：目标 `PROC_SLEEPING` 时调用 `wakeup_proc`，使其从 `schedule()` 返回后检查 `PF_EXITING` 并进入 `do_exit(-E_KILLED)`。
- 针对临界区：父进程唤醒、托孤循环都放在 `local_intr_save/local_intr_restore` 内，避免半更新状态。

**最终结果：**

- `kern/process/proc.c` 编译通过，完整工程链接通过。
- `do_exit` 与 `do_wait` 的 `WT_CHILD` 等待/唤醒、僵尸回收、`remove_links` 关系维护保持一致。
- `do_kill` 对非法目标返回 `-E_INVAL`，对睡眠目标能立即唤醒，对运行中的目标通过 `PF_EXITING` 在下次 Trap 返回时退出。
- 实际运行与评分结果见第五节。

**关键改进点总结：**

1. [释放 mm 前先切回 boot 页表，避免在已释放页表上继续执行。]
2. [idleproc/initproc 使用 panic 保护，不进入普通僵尸销毁路径。]
3. [托孤把自己所有子进程挂到 initproc，并在必要时唤醒 initproc。]
4. [父进程按 `WT_CHILD` 精确唤醒，与 do_wait 的睡眠逻辑闭环。]
5. [do_yield 只设置 need_resched，由 Trap 返回路径统一调度。]
6. [do_kill 对睡眠目标立即唤醒，并保护不可终止进程。]

---

### 扩展练习 Challenge

#### 2，说明该用户程序是何时被预先加载到内存中的？与我们常用操作系统的加载有何区别，原因是什么？

本实验中的“预先加载”可以分为两个层次理解：用户程序的 ELF 文件首先作为内核镜像的一部分在系统启动时进入物理内存；而该程序真正成为可执行的用户进程，则是在第一个用户进程执行 `exec` 时完成的。

**（1）ELF 二进制随内核镜像预先装入内存**

构建内核时，Makefile 使用 `--format=binary` 将 `obj/__user_hello.out` 等用户程序直接链接进内核镜像，并生成 `_binary_obj___user_hello_out_start`、`_binary_obj___user_hello_out_size` 等符号。因此，`hello` 的 ELF 内容在编译、链接阶段就已经成为 `bin/kernel`/`bin/ucore.img` 的一部分，并不是从磁盘文件中动态读取的。

QEMU 启动时通过：

```text
-device loader,file=bin/ucore.img,addr=0x80200000
```

把包含用户 ELF 二进制数据的内核镜像装入客户机物理内存。因此，从“文件内容是否存在”的角度看，用户程序的二进制在内核启动时就已随内核镜像一起位于物理内存中。但此时它只是内核镜像中的一段数据，尚未建立用户页表映射，也还不是地址 `0x800020` 处可直接执行的用户程序。

**（2）第一个用户进程执行 exec 时建立用户地址空间**

系统启动后，`idleproc` 创建 `initproc`，`init_main()` 再创建内核线程 `user_main`。`user_main` 通过 `KERNEL_EXECVE(hello)` 调用：

```text
kernel_execve()
  → do_execve()
  → load_icode()
```

`load_icode()` 解析嵌入的 ELF，创建新的 `mm` 和页目录，遍历 `PT_LOAD` 段，为代码段和数据段分配物理页，将 ELF 中的内容复制到这些物理页并清零 BSS；随后建立用户虚拟地址 `0x800020` 等映射，创建用户栈，并把用户入口、用户栈指针和 U 态返回所需的 `sstatus` 写入 trapframe。最后 `kernel_execve()` 跳转到 `__trapret`，通过 `sret` 第一次进入用户态，从 `_start` 开始执行。

所以，最终用户程序的“装载”准确地说是在第一个用户进程由内核线程执行 `exec` 时发生的：此时内核为它建立独立的用户地址空间，并把已经嵌入内核镜像的 ELF 内容复制到用户物理页中。

**（3）与常用操作系统的区别**

| 比较项 | 本实验 ucore | 常用操作系统 |
|---|---|---|
| 程序来源 | 编译时嵌入内核镜像 | 通常来自文件系统中的可执行文件 |
| 启动用户程序的入口 | 内核中的 `user_main` 使用固定宏选择嵌入程序 | shell 根据路径查找文件并调用 `execve` |
| 文件系统依赖 | 本实验不需要文件系统 | 需要文件系统、路径解析、权限检查和文件读取 |
| 加载方式 | `load_icode()` 直接解析嵌入的 ELF 并复制段内容 | 内核读取 ELF 后映射文件页，常结合按需分页和动态链接器 |
| 可运行程序范围 | 只能运行构建时选择并链接进内核的程序 | 运行时可执行任意符合要求的已安装程序 |
| 共享库支持 | 本实验链接为静态用户程序，不使用动态库 | 通常由动态链接器装载共享库 |

常用操作系统在启动 `exec` 时通常先从文件系统打开可执行文件，读取并检查 ELF 头和各程序头，再建立新的虚拟地址空间。代码和数据页可以由内核从文件映射，并通过缺页异常按需从磁盘读入；如果程序依赖共享库，还需要动态链接器进一步加载库并完成重定位。ucore 本次实验没有使用文件系统查找程序，`load_icode()` 直接把内核镜像中已经存在的二进制内容复制到新分配的用户物理页，并一次性建立所有 `PT_LOAD` 段映射。

**（4）采用这种加载方式的原因**

主要原因是为了降低 Lab5 的实现复杂度，使实验重点集中在“第一个用户进程创建、系统调用、`fork/exec/exit/wait` 和地址空间管理”上。此时 ucore 尚未建立完整的文件系统和设备文件读取通路，如果从磁盘加载程序，还需要额外实现文件路径解析、文件打开与读取、权限检查、页缓存以及文件到内存的映射等机制。

将用户程序链接进内核可以带来以下好处：

1. 不需要文件系统即可稳定启动第一个用户程序；
2. 构建、测试和评分时可以确定地选择一个程序，例如 `hello`、`exit` 或 `forktest`；
3. 内核可以直接通过链接符号取得 ELF 的起始地址和大小，简化 `kernel_execve()` 的参数传递；
4. 避免把 Lab5 的进程管理问题与磁盘 I/O、文件系统和动态链接问题混合在一起。

因此，本实验中的用户程序是“构建时嵌入、随内核镜像启动进入内存、在第一次 `exec` 时装入用户地址空间”；常用操作系统则通常在运行时从文件系统读取程序，并使用按需分页或共享库机制完成装载。这种差异是实验环境为突出进程管理核心机制而做的有意简化。



### 分支任务：gdb 调试系统调用以及返回

#### 先把准备调试的三个窗口开好

这里打开三个窗口，把防止出BUG的命令全都输入，然后准备打断点调试，成功后如图所示：

![alt text](image/image-2.png)

#### 开始调试

随后我们为qemu源码打上断点，这里让ai帮忙找出了在系统中断过程中重要的几个函数
 `break /mnt/e/Grade3/os/qemu-4.1.1/target/riscv/insn_trans/trans_privileged.inc.c:24
break riscv_raise_exception if exception == 8
break riscv_cpu_do_interrupt if cs->exception_index == 8`

还有一些重要的条件，因为在最开始内核加载时，opensbi也会调用一些系统调用，而这里我们着重分析的则是我们自己用户程序的系统调用，不加条件的话在执行到我们要分析那条用户态‘ecall’之前还会触发无数次s态的系统中断，所以再加上几个重要条件

`condition 1 ctx->base.pc_next == 0x8000a2
condition 2 exception == 8 && (int)env->priv == 0
condition 3 cs->exception_index == 8 && (int)((RISCVCPU *)cs)->env.priv == 0`

这里8000a2是让ai帮我找出来的hello程序ecall指令的位置，因为ld文件的关系，每次hello都会被装载到同一位置，所以咱们直接在这个绝对位置打断点即可。把这些断点处理好，咱们让ucore继续执行，成功执行到了ecall之前。如图：

![alt text](image/image-3.png)

这里我们可以看看现在系统调用寄存器的值，可以看到a0寄存器是0x1e，a1寄存器是0x48,根据代码，0号寄存器存的调用号，1号寄存器存的参数，1e是30，跟据代码，我们可以看到30恰好是putc的系统调用，而0x48恰好是H的ascii编码，证明我们确实是执行到了程序中要打印Hello world的系统调用。：

![alt text](image/image-4.png)

![alt text](image/image-5.png)

之后我们单步调试进入ecall,观察qemu是如何处理系统中断的，调试后，发现果然在窗口2触发了之前打上的断点，这里qemu采用了tb翻译机制，会把正在执行的语句翻译成目标语句，并储存在翻译块tb中，如果触发了系统调用，涉及特权级变换，这时候就会停止翻译，并传递一些信号，准备好系统调用所需的环境。第一处中断是发起一个异常信号，此时可以看见，我们正在翻译8000a2语句，

![alt text](image/image-6.png)

第二处中断是真正开始处理中断了，准备好了中断的环境，然后跳出翻译过程，把控制权交给cpu,这里我们也可以查看一下当前特权级，可以发现是0，对应我们的用户态，与预期相符，此外，调用号与参数与之前一致，也合理。

![alt text](image/image-7.png)

继续执行，触发第三次中断，我们在这里真正执行了中断，并且完成了切换特权级，分析代码也不难看出我们通过此函数执行了特权级的切换，

![alt text](image/image-8.png)

不过不幸的是，我们无法在窗口二中更细节地查看内存中的特权级标志，因为会发现编译器把这个值给优化掉了，

![alt text](image/image-9.png)

不过虽然我们看不到，但明晃晃的函数摆在这，我们也知道他确实是执行了陷入，看不到具体值也无伤大雅。

接下来我们继续执行，这里看到ecall已经执行完毕了，开始进入到alltraps了，下一步我们要观察sret，看看是怎么从内核态再返回用户态的。这里依然是让ai帮我找出sret指令在哪里，直接在绝对地址上打上断点，继续执行，我们就成功执行到了sret指令之前。

![alt text](image/image-10.png)

随后再询问ai，qemu跟翻译sret指令有关的函数有哪些，这个比较少，只有一处，我们依然打上断点，这里我们也可以先看看ucore的寄存器现在都是什么状态，看查一下spp位我们可以看到是0，证明我们之后要返回用户态，合理。查看一下a0寄存器，发现变成了0，这也是合理的，因为这时系统调用已经执行完毕成功返回，而putc成功后就会返回0，并存入a0，所以a0这里是0，我们去我们的操作系统界面看一看也可以看到，终端界面孤零零的输出了一个‘H’，证明确实打印成功了。

![alt text](image/image-11.png)

![alt text](image/image-12.png)

在窗口打完断点后执行，跟先前一样，成功触发中断了，但编译器把变量优化掉了，但我们看代码发现确实是在这里把特权级换回去了，所以看不到也无伤大雅。

![alt text](image/image-13.png)

随后我们继续执行，sret指令也执行完毕了，本次调试完成了从用户态进入到内核态再返回用户态的过程，调试完毕。


---

## 五、测试与验证

<!-- 根据该实验的具体情况，提供完整的测试运行截图，应包含：
- 编译及运行成功的输出（make qemu），可能有多个
- 测试通过的结果（make grade），只有一个
-->

### 1. make qemu 运行截图

![alt text](image/image.png)

### 2. make grade 测试结果

![alt text](image/image-1.png)

---

## 六、实验总结与收获

### 对操作系统的理解

本次实验把“用户进程”这一抽象落实到了从 `ecall` 到 `sret` 的完整切换链路上。系统调用部分的关键不在于写出多少个 `sys_*` 包装，而在于理解用户库与内核之间真实的寄存器约定：系统调用号在 `a0`、参数在 `a1..a5`、返回值写回 `a0`，以及 `sepc` 必须由软件前移。任何一个约定理解错，用户程序都无法正确获得内核服务。

第一个用户进程的启动阐释了“内核态如何第一次进入用户态”：`kernel_execve` 必须在 `load_icode` 建立好 mm、页表和用户 trapframe 后，借 `__trapret → RESTORE_ALL → sret` 这条异常返回路径完成特权级切换。与此同时，`RESTORE_ALL` 在返回用户态时会把 `sscratch` 重设为内核栈顶，否则下一次陷入会使用错误的栈。

进程复制与退出的部分则把 PCB、内核栈、vma、页表、引用计数和进程树串成了完整生命周期：`do_fork` 负责“造出一个可调度的对象”，`copy_mm/dup_mmap/copy_range` 负责“给它一份独立的地址空间”，`do_exit` 负责“把自己能释放的释放、剩下的交给父进程”，`do_wait` 负责“最后收尾回收”。只有这些环节在临界区、状态位和引用计数上完全一致，才不会出现僵尸进程、孤儿进程或父进程永久睡眠。

### AI 协作开发的经验

本次实验再次说明，向 AI 描述底层内核任务时，“以工程真实代码为准、不要臆造结构布局和接口”是最重要的约束。提示词中出现的 `lcr3`、把 `dup_mmap`/`copy_range` 说成“修改已有函数”、以及只笼统说“设置 sstatus 特权级”，都需要在阅读真实代码后修正为 RISC-V 的 `satp` 写法、新增函数定义以及明确的 `SPP/SPIE/SIE` 位操作。

同时，AI 生成的代码必须人工核对关键细节：`load_icode` 拷贝目标要用 `page2kva` 而不是用户虚拟地址；`RESTORE_ALL` 要在用户返回时重设 `sscratch`；`do_exit` 释放 mm 前要先切回 boot 页表；`do_kill` 要唤醒睡眠目标；`copy_range` 失败时要释放新页。只有把这些与工程实际和实验要求逐条对照，才能得到可编译、可运行且语义一致的结果。
