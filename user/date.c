#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define NS_PER_SEC   1000000000
#define SEC_PER_DAY  86400

static int
is_leap_year(int year)
{
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static void
put_char(char c)
{
  write(1, &c, 1);
}

static void
print_padded(int value, int width)
{
  char digits[10];
  for (int i = width - 1; i >= 0; i--) {
    digits[i] = '0' + value % 10;
    value /= 10;
  }
  write(1, digits, width);
}

int
main(void)
{
  int days_in_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

  uint64 ns;
  int rtc_fd = open("rtc", O_RDONLY);

  if (rtc_fd < 0) {
    fprintf(2, "date: cannot open rtc\n");
    exit(1);
  }
  if (read(rtc_fd, &ns, sizeof(ns)) != sizeof(ns)) {
    fprintf(2, "date: read error\n");
    exit(1);
  }
  close(rtc_fd);

  uint64 sec = ns / NS_PER_SEC;
  int nsec = ns % NS_PER_SEC;
  int days = sec / SEC_PER_DAY;
  int seconds_today = sec % SEC_PER_DAY;

  int year = 1970;
  while (days >= (is_leap_year(year) ? 366 : 365)) {
    days -= is_leap_year(year) ? 366 : 365;
    year++;
  }

  days_in_month[1] = is_leap_year(year) ? 29 : 28;

  int month_index = 0;
  while (days >= days_in_month[month_index]) {
    days -= days_in_month[month_index];
    month_index++;
  }

  print_padded(days + 1, 2);
  put_char('.');
  print_padded(month_index + 1, 2);
  put_char('.');
  print_padded(year, 4);
  put_char(' ');
  print_padded(seconds_today / 3600, 2);
  put_char(':');
  print_padded((seconds_today % 3600) / 60, 2);
  put_char(':');
  print_padded(seconds_today % 60, 2);
  put_char('.');
  print_padded(nsec, 9);
  put_char('\n');
  exit(0);
}