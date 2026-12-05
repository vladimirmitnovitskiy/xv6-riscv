#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "stat.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "fcntl.h"

void
print_pte_flags(pte_t pte)
{
  printk((pte & PTE_R) ? "R" : "_");
  printk((pte & PTE_W) ? "W" : "_");
  printk((pte & PTE_X) ? "X" : "_");
  printk((pte & PTE_U) ? "U" : "_");
  printk((pte & PTE_G) ? "G" : "_");
  printk((pte & PTE_A) ? "A" : "_");
  printk((pte & PTE_D) ? "D" : "_");
}

void
print_pgtbl_level(pagetable_t pagetable, int level)
{
  for (int i = 0; i < 512; i++) {
    pte_t pte = pagetable[i];
    if (pte & PTE_V) {
      uint64 child_pa = PTE2PA(pte);
      for (int j = 0; j < (2 - level); j++)
        printk(".........");
      printk("0x%x -> 0x%lx ", i, child_pa);
      print_pte_flags(pte);
      printk("\n");
      if (level > 0) {
        print_pgtbl_level((pagetable_t)child_pa, level - 1);
      }
    }
  }
}

uint64
sys_pages(void)
{
  struct proc *p = myproc();
  printk("PAGETABLE %p\n", p->pagetable);
  print_pgtbl_level(p->pagetable, 2);
  return 0;
}

#define ACCESS_FLAGS (PTE_A | PTE_D)

static int
pgrange(pagetable_t pagetable, int level, uint64 base, uint64 first,
        uint64 last, int mask, int clear)
{
  uint64 span = 1L << PXSHIFT(level);
  int lo = first > base ? PX(level, first) : 0;
  int hi = last < base + 512 * span ? PX(level, last) : 511;
  int found = 0;

  for (int i = lo; i <= hi; i++) {
    pte_t *pte = &pagetable[i];
    uint64 va = base + i * span;

    if ((*pte & PTE_V) == 0)
      continue;
    if (level > 0 && (*pte & (PTE_R | PTE_W | PTE_X)) == 0) {
      int r = pgrange((pagetable_t)PTE2PA(*pte), level - 1, va, first, last,
                      mask, clear);
      if (r < 0)
        return -1;
      found |= r;
    } else {
      if ((*pte & PTE_U) == 0)
        return -1;
      if (*pte & mask)
        found = 1;
      if (clear)
        *pte &= ~(pte_t)mask;
    }
    if (found && !clear)
      return 1;
  }
  return found;
}

static int
uvmflags(pagetable_t pagetable, uint64 sz, uint64 va, uint64 len, int mask,
         int clear)
{
  int r;

  if (mask == 0 || (mask & ~ACCESS_FLAGS) != 0)
    return -1;
  if (va + len < va || va + len > sz)
    return -1;
  if (len == 0)
    return 0;

  r = pgrange(pagetable, 2, 0, PGROUNDDOWN(va), PGROUNDDOWN(va + len - 1),
              mask, clear);
  if (clear)
    sfence_vma();
  return r;
}

static int
argflags(uint64 *addr, int *len, int *mask)
{
  argaddr(0, addr);
  argint(1, len);
  argint(2, mask);
  return *len < 0 ? -1 : 0;
}

uint64
sys_clearflags(void)
{
  struct proc *p = myproc();
  uint64 addr;
  int len, mask;

  if (argflags(&addr, &len, &mask) < 0)
    return -1;
  if (uvmflags(p->pagetable, p->sz, addr, len, mask, 1) < 0)
    return -1;
  return 0;
}

uint64
sys_checkflags(void)
{
  struct proc *p = myproc();
  uint64 addr;
  int len, mask;

  if (argflags(&addr, &len, &mask) < 0)
    return -1;
  return uvmflags(p->pagetable, p->sz, addr, len, mask, 0);
}
