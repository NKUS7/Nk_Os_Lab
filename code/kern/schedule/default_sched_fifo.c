#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

// FIFO_init - 初始化先入先出运行队列
static void
FIFO_init(struct run_queue *rq)
{
    assert(rq != NULL);

    list_init(&(rq->run_list));
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

// FIFO_enqueue - 将进程追加到运行队列尾部
static void
FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL && proc != NULL);
    assert(proc->rq == NULL);
    assert(list_empty(&(proc->run_link)));

    list_add_before(&(rq->run_list), &(proc->run_link));
    proc->rq = rq;
    rq->proc_num++;
}

// FIFO_dequeue - 将指定进程从运行队列中移除
static void
FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(rq != NULL && proc != NULL);
    assert(proc->rq == rq);
    assert(!list_empty(&(proc->run_link)));
    assert(rq->proc_num > 0);

    list_del_init(&(proc->run_link));
    proc->rq = NULL;
    rq->proc_num--;
}

// FIFO_pick_next - 选择最先进入运行队列的进程
static struct proc_struct *
FIFO_pick_next(struct run_queue *rq)
{
    assert(rq != NULL);
    if (list_empty(&(rq->run_list)))
    {
        return NULL;
    }

    list_entry_t *le = list_next(&(rq->run_list));
    return le2proc(le, run_link);
}

// FIFO_proc_tick - 非抢占式 FIFO 不在时钟节拍到来时切换进程
static void
FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    (void)rq;
    (void)proc;
}

struct sched_class fifo_sched_class = {
    .name = "fifo_scheduler",
    .init = FIFO_init,
    .enqueue = FIFO_enqueue,
    .dequeue = FIFO_dequeue,
    .pick_next = FIFO_pick_next,
    .proc_tick = FIFO_proc_tick,
};
