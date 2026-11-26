#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "sysinfo.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return wait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int n;

  argint(0, &n);
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_trace(void)
{
  int mask;

  // Tham số nguyên thứ nhất nằm trong a0 của trapframe; argint đọc từ đó.
  argint(0, &mask);
  myproc()->trace_mask = mask;
  return 0;
}

uint64
sys_sysinfo(void)
{
  uint64 address;
  int result = -1;

  argaddr(0, &address);
  if(address == 0)
    return -1;
  struct sysinfo *snapshot = sysinfo_buf_get();
  if(collect_sysinfo(snapshot) == 0)
    // Chỉ giữ sleeplock buffer; copyout có thể lỗi sau khi đã chép một phần.
    result = copyout(myproc()->pagetable, address,
                     (char *)snapshot, sizeof(*snapshot));
  sysinfo_buf_put();
  return result;
}

uint64
sys_pgaccess(void)
{
  uint64 base, address;
  int count;
  uint mask = 0;
  pte_t *entries[32];
  struct proc *p = myproc();

  argaddr(0, &base);
  argint(1, &count);
  argaddr(2, &address);
  base = PGROUNDDOWN(base);
  if(count < 1 || count > 32 || base > MAXVA - (uint64)count * PGSIZE)
    return -1;

  // Validate the entire range before clearing any access bits.
  for(int i = 0; i < count; i++){
    pte_t *pte = walk(p->pagetable, base + (uint64)i * PGSIZE, 0);
    if(pte == 0 || (*pte & (PTE_V | PTE_U)) != (PTE_V | PTE_U) ||
       (*pte & (PTE_R | PTE_W | PTE_X)) == 0)
      return -1;
    entries[i] = pte;
    if(*pte & PTE_A)
      mask |= 1U << i;
  }
  if(copyout(p->pagetable, address, (char *)&mask, sizeof(mask)) < 0)
    return -1;
  for(int i = 0; i < count; i++)
    *entries[i] &= ~PTE_A;
  sfence_vma();
  return 0;
}
