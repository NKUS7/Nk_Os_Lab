#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

//lab6 function2 2412806
// RR_init - 初始化 Round Robin 运行队列
static void
RR_init(struct run_queue *rq)
{
    assert(rq != NULL);
    list_init(&(rq->run_list));
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

// RR_enqueue - 将进程加入运行队列尾部（FIFO）
static void
RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL && proc != NULL);
    assert(list_empty(&(proc->run_link)));
    assert(proc->rq == NULL);

    list_add_before(&(rq->run_list), &(proc->run_link));
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
    {
        proc->time_slice = rq->max_time_slice;
    }
    proc->rq = rq;
    rq->proc_num++;
}

// RR_dequeue - 将指定进程从运行队列中移除
static void
RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL && proc != NULL);
    assert(proc->rq == rq);
    assert(!list_empty(&(proc->run_link)));
    assert(rq->proc_num > 0);

    list_del_init(&(proc->run_link));
    proc->rq = NULL;
    rq->proc_num--;
}

// RR_pick_next - 选择运行队列队首的进程，不修改队列结构
static struct proc_struct *
RR_pick_next(struct run_queue *rq)
{
    assert(rq != NULL);
    if (list_empty(&(rq->run_list)))
    {
        return NULL;
    }
    list_entry_t *le = list_next(&(rq->run_list));
    return le2proc(le, run_link);
}

// RR_proc_tick - 处理一个时钟节拍，时间片耗尽时请求重新调度
static void
RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL);
    if (proc == NULL)
    {
        return;
    }
    if (proc == idleproc)
    {
        proc->need_resched = 1;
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

struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
