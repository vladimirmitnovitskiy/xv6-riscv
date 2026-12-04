#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "file.h"
#include "defs.h"


static struct spinlock rtc_lock;

static uint64
rtc_get_ns(void)
{
  uint32 low, high;

  acquire(&rtc_lock);

  low = *(volatile uint32 *)RTC_LOW;
  high = *(volatile uint32 *)RTC_HIGH;

  release(&rtc_lock);

  return ((uint64)high << 32) | low;
}

int
rtcread(int user_dst, uint64 dst, int n, int minor)
{
  uint64 t;

  if (minor != RTCDEV_RTC || n != sizeof(uint64))
    return -1;

  t = rtc_get_ns();

  if (either_copyout(user_dst, dst, &t, sizeof(t)) < 0)
    return -1;

  return sizeof(t);
}


int
rtcwrite(int user_src, uint64 src, int n, int minor)
{
  return -1;
}


void
rtcinit(void)
{
  initlock(&rtc_lock, "rtc");

  devsw[RTCDEV].read = rtcread;
  devsw[RTCDEV].write = rtcwrite;
}