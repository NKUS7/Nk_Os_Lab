#include <ulib.h>
#include <stdio.h>

#define WORKERS 4
#define BATCH_UNITS 450000
#define SHARE_WINDOW_MS 3000
#define SHARE_CHUNK 90000

#define PACK16(high, low) \
    ((((uint32_t)(high)) << 16) | ((uint32_t)(low) & 0xffffU))

struct bench_result
{
    uint32_t avg_response_ms;
    uint32_t avg_turnaround_ms;
    uint32_t makespan_ms;
    uint32_t throughput_x100;
    uint32_t total_chunks;
    uint32_t high_low_chunks_x100;
    uint32_t high_low_cpu_x100;
};

static void
spin_unit(void)
{
    int i;
    volatile int value = 0;

    for (i = 0; i != 200; i++)
    {
        value = !value;
    }
}

static void
burn_units(uint32_t units)
{
    while (units-- != 0)
    {
        spin_unit();
    }
}

static void
run_batch_worker(int worker, uint32_t release_ms)
{
    uint32_t priority = (uint32_t)worker + 1;
    lab6_setpriority(priority);

    uint32_t cpu_start = get_cpu_time_msec();
    uint32_t first_ms = gettime_msec();
    burn_units(BATCH_UNITS);
    uint32_t finish_ms = gettime_msec();

    uint32_t response_ms = first_ms - release_ms;
    uint32_t turnaround_ms = finish_ms - release_ms;
    uint32_t cpu_ms = get_cpu_time_msec() - cpu_start;
    uint32_t waiting_ms = turnaround_ms > cpu_ms ? turnaround_ms - cpu_ms : 0;
    int runs = get_schedule_count();

    cprintf("[sched_bench] batch worker=%d priority=%u response_ms=%u "
            "turnaround_ms=%u cpu_ms=%u waiting_ms=%u runs=%d\n",
            worker, priority, response_ms, turnaround_ms,
            cpu_ms, waiting_ms, runs);
    exit((int)PACK16(response_ms, turnaround_ms));
}

static void
run_share_worker(int worker, uint32_t deadline_ms)
{
    uint32_t priority = (uint32_t)worker + 1;
    lab6_setpriority(priority);

    uint32_t cpu_start = get_cpu_time_msec();
    uint32_t chunks = 0;
    while (gettime_msec() < deadline_ms)
    {
        burn_units(SHARE_CHUNK);
        chunks++;
        if (gettime_msec() >= deadline_ms)
        {
            break;
        }
        yield();
    }

    uint32_t cpu_ms = get_cpu_time_msec() - cpu_start;
    int runs = get_schedule_count();

    cprintf("[sched_bench] share worker=%d priority=%u chunks=%u "
            "cpu_ms=%u runs=%d\n",
            worker, priority, chunks, cpu_ms, runs);
    exit((int)PACK16(cpu_ms, chunks));
}

static int
batch_phase(struct bench_result *result)
{
    int pids[WORKERS];
    int status[WORKERS];
    uint32_t release_ms = gettime_msec();

    for (int i = 0; i < WORKERS; i++)
    {
        pids[i] = fork();
        if (pids[i] < 0)
        {
            return -1;
        }
        if (pids[i] == 0)
        {
            run_batch_worker(i, release_ms);
        }
    }

    for (int i = 0; i < WORKERS; i++)
    {
        waitpid(pids[i], &status[i]);
    }

    uint32_t makespan_ms = gettime_msec() - release_ms;
    uint32_t response_sum = 0;
    uint32_t turnaround_sum = 0;
    for (int i = 0; i < WORKERS; i++)
    {
        uint32_t packed = (uint32_t)status[i];
        response_sum += packed >> 16;
        turnaround_sum += packed & 0xffffU;
    }

    uint32_t avg_response = (response_sum + WORKERS / 2) / WORKERS;
    uint32_t avg_turnaround = (turnaround_sum + WORKERS / 2) / WORKERS;
    uint32_t throughput_x100 =
        makespan_ms == 0 ? 0 : (WORKERS * 100000U) / makespan_ms;

    result->makespan_ms = makespan_ms;
    result->avg_response_ms = avg_response;
    result->avg_turnaround_ms = avg_turnaround;
    result->throughput_x100 = throughput_x100;

    cprintf("[sched_bench] batch_summary makespan_ms=%u "
            "avg_response_ms=%u avg_turnaround_ms=%u throughput_x100=%u\n",
            makespan_ms, avg_response, avg_turnaround,
            throughput_x100);
    return 0;
}

static int
share_phase(struct bench_result *result)
{
    int pids[WORKERS];
    int status[WORKERS];
    uint32_t start_ms = gettime_msec();
    uint32_t deadline_ms = start_ms + SHARE_WINDOW_MS;

    for (int i = 0; i < WORKERS; i++)
    {
        pids[i] = fork();
        if (pids[i] < 0)
        {
            return -1;
        }
        if (pids[i] == 0)
        {
            run_share_worker(i, deadline_ms);
        }
    }

    for (int i = 0; i < WORKERS; i++)
    {
        waitpid(pids[i], &status[i]);
    }

    uint32_t chunks[WORKERS];
    uint32_t cpu_ms[WORKERS];
    uint32_t total_chunks = 0;
    uint32_t total_cpu_ms = 0;

    for (int i = 0; i < WORKERS; i++)
    {
        uint32_t packed = (uint32_t)status[i];
        cpu_ms[i] = packed >> 16;
        chunks[i] = packed & 0xffffU;
        total_chunks += chunks[i];
        total_cpu_ms += cpu_ms[i];
    }

    uint32_t high_low_chunks_x100 =
        chunks[0] == 0 ? 0 : (chunks[WORKERS - 1] * 100U) / chunks[0];
    uint32_t high_low_cpu_x100 =
        cpu_ms[0] == 0 ? 0 : (cpu_ms[WORKERS - 1] * 100U) / cpu_ms[0];

    result->total_chunks = total_chunks;
    result->high_low_chunks_x100 = high_low_chunks_x100;
    result->high_low_cpu_x100 = high_low_cpu_x100;

    cprintf("[sched_bench] share_summary elapsed_ms=%u "
            "total_chunks=%u total_cpu_ms=%u high_low_chunks_x100=%u "
            "high_low_cpu_x100=%u\n",
            gettime_msec() - start_ms, total_chunks,
            total_cpu_ms, high_low_chunks_x100, high_low_cpu_x100);
    return 0;
}

int
main(void)
{
    struct bench_result result;

    cprintf("[sched_bench] workers=%d batch_units=%d "
            "share_window_ms=%d\n",
            WORKERS, BATCH_UNITS, SHARE_WINDOW_MS);

    if (batch_phase(&result) != 0)
    {
        panic("batch phase failed to fork\n");
    }
    if (share_phase(&result) != 0)
    {
        panic("share phase failed to fork\n");
    }

    cprintf("[sched_bench] efficiency avg_response_ms=%u "
            "avg_turnaround_ms=%u makespan_ms=%u throughput_x100=%u "
            "share_chunks=%u high_low_chunks_x100=%u "
            "high_low_cpu_x100=%u\n",
            result.avg_response_ms, result.avg_turnaround_ms,
            result.makespan_ms, result.throughput_x100,
            result.total_chunks, result.high_low_chunks_x100,
            result.high_low_cpu_x100);
    cprintf("[sched_bench] done\n");
    return 0;
}
