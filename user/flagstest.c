#include "kernel/types.h"
#include "kernel/riscv.h"
#include "user/user.h"

#define HEAP_PAGES 3
#define HEAP_BYTES (HEAP_PAGES * PGSIZE)
#define PAGE_INTS  (PGSIZE / sizeof(int))
#define STACK_INTS 64

int gvar = 42;

struct obj {
  char *name;
  void *addr;
  int len;
};

static void
stage(char *title)
{
  printf("\n===== %s =====\n", title);
}

static void
where(char *name, void *addr, int len)
{
  uint64 a = (uint64)addr;
  printf("%s: 0x%lx..0x%lx, pages 0x%lx..0x%lx\n", name, a, a + len - 1,
         a / PGSIZE, (a + len - 1) / PGSIZE);
}

static void
report(struct obj *objs, int n)
{
  for (int i = 0; i < n; i++)
    printf("  %s: A=%d D=%d\n", objs[i].name,
           checkflags(objs[i].addr, objs[i].len, PTE_A),
           checkflags(objs[i].addr, objs[i].len, PTE_D));
}

static int
clearall(uint64 stack, uint64 sz)
{
  uint64 guard = stack - PGSIZE;

  if (clearflags(0, guard, PTE_A | PTE_D) < 0)
    return -1;
  return clearflags((void *)stack, sz - stack, PTE_A | PTE_D);
}

int
main(void)
{
  volatile int lvar = 7;
  volatile int sarr[STACK_INTS];
  volatile int sum = 0;
  uint64 stack = PGROUNDDOWN((uint64)&lvar);
  int *harr;
  int *marr;

  for (int i = 0; i < STACK_INTS; i++)
    sarr[i] = i;

  stage("address space");
  where("text (main)", (void *)main, 1);
  where("gvar (global)", &gvar, sizeof(gvar));
  where("guard page", (void *)(stack - PGSIZE), PGSIZE);
  where("lvar (stack)", (void *)&lvar, sizeof(lvar));
  where("sarr (stack)", (void *)sarr, sizeof(sarr));
  printf("sz = 0x%lx\n", (uint64)sbrk(0));
  printf("TRAPFRAME = 0x%lx, TRAMPOLINE = 0x%lx\n", (uint64)(MAXVA - 2 * PGSIZE),
         (uint64)(MAXVA - PGSIZE));

  stage("start");
  pages();

  marr = malloc(HEAP_BYTES);
  if (marr == 0) {
    printf("malloc failed\n");
    exit(1);
  }
  harr = (int *)sbrk(HEAP_BYTES);
  if ((char *)harr == SBRK_ERROR) {
    printf("sbrk failed\n");
    exit(1);
  }
  struct obj objs[] = {
    {"gvar         ", &gvar, sizeof(gvar)},
    {"lvar         ", (void *)&lvar, sizeof(lvar)},
    {"sarr         ", (void *)sarr, sizeof(sarr)},
    {"harr page 0  ", harr, PGSIZE},
    {"harr page 1  ", harr + PAGE_INTS, PGSIZE},
    {"harr page 2  ", harr + 2 * PAGE_INTS, PGSIZE},
    {"harr p0 tail+p1 head", (char *)harr + PGSIZE - 8, 16},
    {"harr whole   ", harr, HEAP_BYTES},
    {"marr page 0  ", marr, PGSIZE},
    {"marr page 1  ", marr + PAGE_INTS, PGSIZE},
    {"marr page 2  ", marr + 2 * PAGE_INTS, PGSIZE},
    {"marr whole   ", marr, HEAP_BYTES},
  };
  int nobjs = sizeof(objs) / sizeof(objs[0]);

  stage("after sbrk (heap allocated)");
  where("harr (heap)", harr, HEAP_BYTES);
  where("marr (malloc)", marr, HEAP_BYTES);
  pages();
  report(objs, nobjs);

  stage("clear A and D on all pages");
  uint64 sz = (uint64)sbrk(0);
  printf("clearflags(0, sz) = %d (includes guard page)\n",
         clearflags(0, sz, PTE_A | PTE_D));
  printf("clearflags(.., PTE_W) = %d (bad mask)\n",
         clearflags(harr, 1, PTE_W));
  printf("checkflags(sz - 1, 2) = %d (out of address space)\n",
         checkflags((void *)(sz - 1), 2, PTE_A));
  if (clearall(stack, sz) < 0) {
    printf("clearall failed\n");
    exit(1);
  }
  pages();
  report(objs, nobjs);

  stage("after read (gvar, lvar, sarr[5], harr page 1, marr page 1)");
  sum = gvar + lvar + sarr[5] + harr[PAGE_INTS + 3] + marr[PAGE_INTS + 3];
  pages();
  report(objs, nobjs);

  stage("after write (gvar, lvar, sarr[7], harr page 2, marr page 2)");
  gvar = sum;
  lvar = sum;
  sarr[7] = sum;
  harr[2 * PAGE_INTS + 1] = sum;
  marr[2 * PAGE_INTS + 1] = sum;
  pages();
  report(objs, nobjs);

  stage("after free (sbrk(-HEAP_BYTES))");
  sbrk(-HEAP_BYTES);
  pages();
  printf("checkflags(old harr) = %d\n", checkflags(harr, HEAP_BYTES, PTE_A));
  free(marr);
  printf("checkflags(old marr) = %d\n", checkflags(marr, HEAP_BYTES, PTE_A));
  exit(0);
}
