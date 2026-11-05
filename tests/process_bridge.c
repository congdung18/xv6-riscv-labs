#include "sleeplock.h"
#include "tests/process_probe.h"

static struct sleeplock probe_lock;
static struct process_probe probe_buffer;

void
process_probe_init(void)
{
  initsleeplock(&probe_lock, "process_probe");
  if(collect_proc_info(0, probe_buffer.slots, NPROC) != -1 ||
     collect_proc_info(probe_buffer.procs, 0, NPROC) != -1)
    panic("collector null buffers");
}

uint64
sys_procprobe(void)
{
  uint64 address;
  int capacity;
  int result = -1;

  argaddr(0, &address);
  argint(1, &capacity);
  acquiresleep(&probe_lock);
  for(int attempt = 0; attempt < 8; attempt++){
    memset(&probe_buffer, 0, sizeof(probe_buffer));
    acquire(&info_meta_lock);
    probe_buffer.epoch = info_epoch;
    release(&info_meta_lock);
    probe_buffer.nproc = collect_proc_info(probe_buffer.procs,
                                         probe_buffer.slots, capacity);
    if(probe_buffer.nproc < 0)
      break;
    acquire(&info_meta_lock);
    int unchanged = probe_buffer.epoch == info_epoch;
    release(&info_meta_lock);
    if(unchanged){
      result = copyout(myproc()->pagetable, address,
                       (char *)&probe_buffer, sizeof(probe_buffer));
      break;
    }
  }
  releasesleep(&probe_lock);
  return result;
}
