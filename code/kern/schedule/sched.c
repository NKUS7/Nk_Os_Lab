#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <assert.h>

void
wakeup_proc(struct proc_struct *proc) {
    assert(proc->state != PROC_ZOMBIE && proc->state != PROC_RUNNABLE);
    proc->state = PROC_RUNNABLE;
}

//LAB4 function3 YOUR CODE
//2410796 艾思奇
void
schedule(void) {
    bool intr_flag;
    list_entry_t *list = &proc_list;
    list_entry_t *start;
    list_entry_t *le;
    struct proc_struct *next = NULL;

    local_intr_save(intr_flag);
    {
        current->need_resched = 0;

        // Round-robin from the current process.  idleproc starts at the
        // list head so that the first scheduler pass considers every thread.
        start = (current == idleproc) ? list : &current->list_link;
        le = start;
        do {
            le = list_next(le);
            if (le != list) {
                struct proc_struct *proc = le2proc(le, list_link);
                if (proc != idleproc && proc->state == PROC_RUNNABLE) {
                    next = proc;
                    break;
                }
            }
        } while (le != start);

        if (next == NULL) {
            next = idleproc;
        }
        if (next != current) {
            proc_run(next);
        }
    }
    local_intr_restore(intr_flag);
}

