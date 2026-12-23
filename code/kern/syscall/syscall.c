#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <trap.h>
#include <stdio.h>
#include <pmm.h>
#include <vmm.h>
#include <assert.h>
#include <clock.h>
#include <error.h>

//lab5 请补充你在lab5中的代码
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
static int sys_gettime(uint64_t arg[]);
static int sys_lab6_set_priority(uint64_t arg[]);
static int sys_getprocinfo(uint64_t arg[]);

static int sys_exit(uint64_t arg[])
{
    return do_exit((int)arg[0]);
}

static int sys_fork(uint64_t arg[])
{
    struct trapframe *tf = current->tf;
    uintptr_t stack = tf->gpr.sp;
    return do_fork(0, stack, tf);
}

static int sys_wait(uint64_t arg[])
{
    int pid = (int)arg[0];
    int *store = (int *)arg[1];

    // 用户指针不可直接信任：写状态码前先按当前地址空间校验可写性
    if (store != NULL &&
        !user_mem_check(current->mm, (uintptr_t)store, sizeof(int), 1))
    {
        return -E_INVAL;
    }
    return do_wait(pid, store);
}

static int sys_exec(uint64_t arg[])
{
    const char *name = (const char *)arg[0];
    size_t len = (size_t)arg[1];
    unsigned char *binary = (unsigned char *)arg[2];
    size_t size = (size_t)arg[3];

    // 程序名来自用户地址空间时必须先校验；binary 在本工程中由内核嵌入镜像提供
    if (!user_mem_check(current->mm, (uintptr_t)name, len, 0))
    {
        return -E_INVAL;
    }
    return do_execve(name, len, binary, size);
}

static int sys_yield(uint64_t arg[])
{
    return do_yield();
}

static int sys_kill(uint64_t arg[])
{
    return do_kill((int)arg[0]);
}

static int sys_getpid(uint64_t arg[])
{
    return current->pid;
}

static int sys_putc(uint64_t arg[])
{
    cputchar((int)arg[0]);
    return 0;
}

static int sys_pgdir(uint64_t arg[])
{
    print_pgdir();
    return 0;
}

static int sys_gettime(uint64_t arg[])
{
    return (int)ticks * 10;
}

static int sys_lab6_set_priority(uint64_t arg[])
{
    uint64_t priority = (uint64_t)arg[0];
    lab6_set_priority(priority);
    return 0;
}

static int sys_getprocinfo(uint64_t arg[])
{
    uint64_t type = arg[0];

    switch (type)
    {
    case PROCINFO_CPU_MS:
        return (int)(current->cpu_ticks * 10);
    case PROCINFO_RUNS:
        return current->runs;
    default:
        return -E_INVAL;
    }
}

static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit]              sys_exit,
    [SYS_fork]              sys_fork,
    [SYS_wait]              sys_wait,
    [SYS_exec]              sys_exec,
    [SYS_yield]             sys_yield,
    [SYS_kill]              sys_kill,
    [SYS_getpid]            sys_getpid,
    [SYS_putc]              sys_putc,
    [SYS_pgdir]             sys_pgdir,
    [SYS_gettime]           sys_gettime,
    [SYS_lab6_set_priority]  sys_lab6_set_priority,
    [SYS_getprocinfo]        sys_getprocinfo,
};

#define NUM_SYSCALLS        ((sizeof(syscalls)) / (sizeof(syscalls[0])))

// syscall - 系统调用分发入口（参数位于 a1..a5，返回值写回 a0）
void syscall(void)
{
    struct trapframe *tf = current->tf;
    uint64_t num = tf->gpr.a0;
    int ret = -E_INVAL;

    // 系统调用号由 a0 保存，参数由 a1..a5 连续存放。
    // 非法或未实现编号不参与分发，统一返回 -E_INVAL。
    if (num < NUM_SYSCALLS && syscalls[num] != NULL)
    {
        ret = syscalls[num]((uint64_t *)&tf->gpr.a1);
    }

    tf->gpr.a0 = ret;
}
