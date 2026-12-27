/* scx_lab.bpf.c: a global-FIFO scheduler with a tunable time slice.
 *
 * Every runnable task goes to the back of one shared queue. A CPU that runs
 * out of work takes the task at the front. Nothing is prioritised: nice
 * values are ignored, and a task keeps the CPU until its slice expires or
 * it blocks.
 */
#include <scx/common.bpf.h>

char _license[] SEC("license") = "GPL";

#define SHARED_DSQ 0
const volatile u64 slice_ns = 20000000;  /* set by the loader before load */
const volatile bool stall;               /* Lab 10 step 7: forget to dispatch */

UEI_DEFINE(uei);

struct usage {
	u64 runs;      /* times this thread group was put on a CPU */
	u64 ns;        /* slice time it consumed */
	char comm[16];
};

struct {
	__uint(type, BPF_MAP_TYPE_HASH);
	__uint(max_entries, 4096);
	__type(key, u32);              /* tgid */
	__type(value, struct usage);
} usage SEC(".maps");

s32 BPF_STRUCT_OPS(lab_select_cpu, struct task_struct *p, s32 prev_cpu, u64 wake_flags)
{
	bool idle = false;
	s32 cpu = scx_bpf_select_cpu_dfl(p, prev_cpu, wake_flags, &idle);

	if (idle)  /* an idle CPU is waiting: hand the task straight to it */
		scx_bpf_dsq_insert(p, SCX_DSQ_LOCAL, slice_ns, 0);
	return cpu;
}

void BPF_STRUCT_OPS(lab_enqueue, struct task_struct *p, u64 enq_flags)
{
	scx_bpf_dsq_insert(p, SHARED_DSQ, slice_ns, enq_flags);
}

void BPF_STRUCT_OPS(lab_dispatch, s32 cpu, struct task_struct *prev)
{
	if (!stall)
		scx_bpf_dsq_move_to_local(SHARED_DSQ);
}

void BPF_STRUCT_OPS(lab_running, struct task_struct *p)
{
	u32 tgid = p->tgid;
	struct usage *u = bpf_map_lookup_elem(&usage, &tgid);

	if (!u) {
		struct usage fresh = {};
		bpf_map_update_elem(&usage, &tgid, &fresh, BPF_NOEXIST);
		u = bpf_map_lookup_elem(&usage, &tgid);
		if (!u)
			return;
	}
	/* copy the name every time: a fork child keeps its parent's name until exec */
	bpf_probe_read_kernel_str(u->comm, sizeof(u->comm), p->group_leader->comm);
	__sync_fetch_and_add(&u->runs, 1);
}

void BPF_STRUCT_OPS(lab_stopping, struct task_struct *p, bool runnable)
{
	u32 tgid = p->tgid;
	struct usage *u = bpf_map_lookup_elem(&usage, &tgid);

	/* p->scx.slice counts down while the task runs */
	if (u && p->scx.slice <= slice_ns)
		__sync_fetch_and_add(&u->ns, slice_ns - p->scx.slice);
}

s32 BPF_STRUCT_OPS_SLEEPABLE(lab_init)
{
	return scx_bpf_create_dsq(SHARED_DSQ, -1);
}

void BPF_STRUCT_OPS(lab_exit, struct scx_exit_info *ei)
{
	UEI_RECORD(uei, ei);
}

SCX_OPS_DEFINE(lab_ops,
	       .select_cpu = (void *)lab_select_cpu,
	       .enqueue    = (void *)lab_enqueue,
	       .dispatch   = (void *)lab_dispatch,
	       .running    = (void *)lab_running,
	       .stopping   = (void *)lab_stopping,
	       .init       = (void *)lab_init,
	       .exit       = (void *)lab_exit,
	       .timeout_ms = 3000,      /* watchdog: kick us out after 3 s of starvation */
	       .name       = "lab");
