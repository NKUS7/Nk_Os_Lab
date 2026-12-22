#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

#define BIG_STRIDE ((uint32_t)0x7fffffff)

//lab6 function3 2410796
// proc_stride_comp_f - 比较两个进程的 stride（按有符号差值处理溢出）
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

// stride_init - 初始化 Stride 调度器的运行队列
static void
stride_init(struct run_queue *rq)
{
    assert(rq != NULL);

    list_init(&(rq->run_list));
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

// stride_enqueue - 将进程插入 Stride 运行队列
static void
stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL && proc != NULL);
    assert(proc->rq == NULL);

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }
    if (proc->lab6_priority == 0)
    {
        proc->lab6_priority = 1;
    }

    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

// stride_dequeue - 将指定进程从 Stride 运行队列中移除
static void
stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL && proc != NULL);
    assert(proc->rq == rq);
    assert(rq->lab6_run_pool != NULL);
    assert(rq->proc_num > 0);

    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                         &(proc->lab6_run_pool),
                                         proc_stride_comp_f);
    skew_heap_init(&(proc->lab6_run_pool));
    proc->rq = NULL;
    rq->proc_num--;
}

// stride_pick_next - 选择 stride 最小的进程并推进其 stride
static struct proc_struct *
stride_pick_next(struct run_queue *rq)
{
    assert(rq != NULL);

    if (rq->lab6_run_pool == NULL)
    {
        return NULL;
    }

    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    uint32_t priority = proc->lab6_priority;

    if (priority == 0)
    {
        priority = 1;
    }

    proc->lab6_stride += BIG_STRIDE / priority;
    return proc;
}

// stride_proc_tick - 消耗一个时间片，并在耗尽时请求重新调度
static void
stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL);

    if (proc == NULL)
    {
        return;
    }
    if (proc->time_slice > 0)
    {
        proc->time_slice--;
    }
    if (proc->time_slice <= 0)
    {
        proc->need_resched = 1;
    }
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
};
